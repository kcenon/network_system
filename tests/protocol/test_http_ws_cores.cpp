// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Stage 3 Protocol Core unit & security tests (ISS-136..147)
// Covers: TST-UNIT-04..21, TST-SEC-01, TST-SEC-02, TST-SEC-05, TST-SEC-06, RFC 6455, RFC 9112
// Zero OpenSSL dependency!

#include <cassert>
#include <iostream>
#include <span>
#include <string>
#include <vector>

#include "http/http1_parser.h"
#include "ws/ws_frame.h"

using namespace kcenon::network;
using namespace kcenon::network::http_internal;
using namespace kcenon::network::ws_internal;

static void test_http1_serializer_and_crlf_guard() {
    http_request req{};
    req.method = "POST";
    req.target = "/api/v1/echo";
    req.headers = {{"Host", "example.com"}, {"Content-Type", "text/plain"}};
    req.body = {'h', 'i'};

    auto wire = serialize_http1_request(req);
    assert(wire.is_ok());
    std::string s(wire.value().begin(), wire.value().end());
    assert(s.find("POST /api/v1/echo HTTP/1.1\r\n") == 0);
    assert(s.find("Content-Length: 2\r\n") != std::string::npos);
    assert(s.ends_with("\r\n\r\nhi"));

    // CRLF injection in header value must be rejected (REQ-PRT-06)
    http_request bad = req;
    bad.headers.emplace_back("X-Inject", "ok\r\nEvil: 1");
    auto r = serialize_http1_request(bad);
    assert(r.is_err() && r.error().code == error_code::protocol_violation);
}

static void test_http1_parser_fixed_chunked_and_smuggling() {
    // 1. Fixed Content-Length fed 1 byte at a time
    const std::string raw1 =
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: text/plain\r\n"
        "Content-Length: 5\r\n"
        "\r\n"
        "hello";
    http1_response_parser p1;
    for (std::size_t i = 0; i < raw1.size(); ++i) {
        std::uint8_t b = static_cast<std::uint8_t>(raw1[i]);
        auto r = p1.feed(std::span<const std::uint8_t>(&b, 1));
        assert(r.is_ok());
        assert(r.value() == (i + 1 == raw1.size()));
    }
    assert(p1.response().status_code == 200);
    assert(std::string(p1.response().body.begin(), p1.response().body.end()) == "hello");

    // 2. Chunked transfer-encoding fed 1 byte at a time
    const std::string raw2 =
        "HTTP/1.1 200 OK\r\n"
        "Transfer-Encoding: chunked\r\n"
        "\r\n"
        "5\r\nhello\r\n"
        "6;ext=1\r\n world\r\n"
        "0\r\n\r\n";
    http1_response_parser p2;
    for (std::size_t i = 0; i < raw2.size(); ++i) {
        std::uint8_t b = static_cast<std::uint8_t>(raw2[i]);
        auto r = p2.feed(std::span<const std::uint8_t>(&b, 1));
        assert(r.is_ok());
    }
    assert(p2.is_complete());
    assert(std::string(p2.response().body.begin(), p2.response().body.end()) == "hello world");

    // 3. Smuggling defense (SC-30, REQ-PRT-05): both Transfer-Encoding & Content-Length rejected
    const std::string smuggle =
        "HTTP/1.1 200 OK\r\n"
        "Transfer-Encoding: chunked\r\n"
        "Content-Length: 5\r\n"
        "\r\n"
        "0\r\n\r\n";
    http1_response_parser p3;
    auto r3 = p3.feed(std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(smuggle.data()), smuggle.size()));
    assert(r3.is_err() && r3.error().code == error_code::protocol_violation);

    // 4. Conflicting duplicate Content-Length rejected
    const std::string dup_cl =
        "HTTP/1.1 200 OK\r\n"
        "Content-Length: 5\r\n"
        "Content-Length: 6\r\n"
        "\r\n"
        "hello";
    http1_response_parser p4;
    auto r4 = p4.feed(std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(dup_cl.data()), dup_cl.size()));
    assert(r4.is_err() && r4.error().code == error_code::protocol_violation);

    // 5. RFC 9110 §9.3.2: HEAD response completes immediately even with non-zero Content-Length
    const std::string head_resp =
        "HTTP/1.1 200 OK\r\n"
        "Content-Length: 104857600\r\n"
        "ETag: \"blob-etag\"\r\n"
        "\r\n";
    http_limits small_lim{};
    small_lim.max_body_bytes = 1024;
    http1_response_parser p5(small_lim);
    p5.set_expect_no_body(true);
    auto r5 = p5.feed(std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(head_resp.data()), head_resp.size()));
    assert(r5.is_ok() && r5.value() && p5.is_complete());
    assert(p5.response().status_code == 200);
    assert(p5.response().body.empty());

    // 6. RFC 9110 §6.4.1: 204 / 304 responses have no body even if Content-Length is present
    for (const std::string& raw : {
             std::string("HTTP/1.1 204 No Content\r\nContent-Length: 10\r\n\r\n"),
             std::string("HTTP/1.1 304 Not Modified\r\nContent-Length: 42\r\n\r\n"),
         }) {
        http1_response_parser p_bodyless;
        auto rb = p_bodyless.feed(std::span<const std::uint8_t>(
            reinterpret_cast<const std::uint8_t*>(raw.data()), raw.size()));
        assert(rb.is_ok() && rb.value() && p_bodyless.is_complete());
        assert(p_bodyless.response().body.empty());
    }
}

static void test_websocket_rfc6455_core() {
    // 1. Official RFC 6455 section 1.3 test vector for Sec-WebSocket-Accept
    assert(compute_ws_accept_key("dGhlIHNhbXBsZSBub25jZQ==") == "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=");

    // 2. Masked client -> server text frame (including UTF-8 Korean) fed 1 byte at a time
    const std::string text = "Hello, WebSocket! 안녕하세요";
    ws_frame tx{};
    tx.fin = true;
    tx.opcode = ws_opcode::text;
    tx.payload.assign(text.begin(), text.end());
    auto encoded = encode_ws_frame(tx, /*mask=*/true);
    assert(encoded.is_ok());

    ws_frame_decoder srv_dec(/*expect_masked=*/true);
    std::vector<ws_frame> decoded;
    for (std::uint8_t b : encoded.value()) {
        auto r = srv_dec.feed(std::span<const std::uint8_t>(&b, 1));
        assert(r.is_ok());
        for (auto& f : r.value())
            decoded.push_back(std::move(f));
    }
    assert(decoded.size() == 1);
    assert(decoded[0].opcode == ws_opcode::text && decoded[0].fin && decoded[0].masked);
    assert(std::string(decoded[0].payload.begin(), decoded[0].payload.end()) == text);

    // 3. Unmasked client frame rejected by server decoder
    auto unmasked = encode_ws_frame(tx, /*mask=*/false);
    assert(unmasked.is_ok());
    ws_frame_decoder strict_srv(/*expect_masked=*/true);
    auto bad_mask = strict_srv.feed(unmasked.value());
    assert(bad_mask.is_err() && bad_mask.error().code == error_code::protocol_violation);

    // 4. Invalid UTF-8 in text frame rejected (RFC 6455 §8.1)
    ws_frame bad_utf8{};
    bad_utf8.fin = true;
    bad_utf8.opcode = ws_opcode::text;
    bad_utf8.payload = {0xFF, 0xFE};
    auto bad_utf8_wire = encode_ws_frame(bad_utf8, false);
    assert(bad_utf8_wire.is_ok());
    ws_frame_decoder cli_dec(/*expect_masked=*/false);
    auto r_utf8 = cli_dec.feed(bad_utf8_wire.value());
    assert(r_utf8.is_err() && r_utf8.error().code == error_code::protocol_violation);

    // 5. Forbidden close code 1005 on wire rejected
    ws_frame bad_close{};
    bad_close.fin = true;
    bad_close.opcode = ws_opcode::close;
    bad_close.payload = {0x03, 0xED};  // 1005
    auto bad_close_wire = encode_ws_frame(bad_close, false);
    assert(bad_close_wire.is_ok());
    ws_frame_decoder cli_dec2(/*expect_masked=*/false);
    auto r_close = cli_dec2.feed(bad_close_wire.value());
    assert(r_close.is_err() && r_close.error().code == error_code::protocol_violation);

    // 6. Non-zero RSV bit rejected
    std::vector<std::uint8_t> rsv_frame = {0xC1, 0x00};  // FIN=1, RSV1=1, text, len=0
    ws_frame_decoder cli_dec3(/*expect_masked=*/false);
    auto r_rsv = cli_dec3.feed(rsv_frame);
    assert(r_rsv.is_err() && r_rsv.error().code == error_code::protocol_violation);
}

int main() {
    test_http1_serializer_and_crlf_guard();
    test_http1_parser_fixed_chunked_and_smuggling();
    test_websocket_rfc6455_core();
    std::cout << "PASS test_http_ws_cores: HTTP/1.1 (fixed, chunked, CRLF/smuggling defense) & "
                 "WebSocket RFC 6455 (SHA-1 accept, masking, UTF-8, close/RSV rules)\n";
    return 0;
}
