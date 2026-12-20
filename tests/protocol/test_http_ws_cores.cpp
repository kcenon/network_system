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

static void test_http1_cursor_and_cap_regression() {
    // 1. Partial headers -> buffered path -> fixed body across feeds -> reset for next request
    http_limits lim{};
    lim.max_header_bytes = 64;
    lim.max_body_bytes = 128;

    http1_request_parser req_p(lim);
    const std::string part1 = "POST /submit HTTP/1.1\r\nHost: a\r\n";
    auto r1 = req_p.feed(std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(part1.data()), part1.size()));
    assert(r1.is_ok() && !r1.value());

    const std::string part2 = "Content-Length: 10\r\n\r\nhello";
    auto r2 = req_p.feed(std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(part2.data()), part2.size()));
    assert(r2.is_ok() && !r2.value());

    const std::string part3 = "world";
    auto r3 = req_p.feed(std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(part3.data()), part3.size()));
    assert(r3.is_ok() && r3.value());
    assert(req_p.request().method == "POST");
    assert(std::string(req_p.request().body.begin(), req_p.request().body.end()) == "helloworld");

    // Verify reset() + single-shot zero-copy feed succeeds
    req_p.reset();
    const std::string chunked_req =
        "POST /chunk HTTP/1.1\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n0\r\n\r\n";
    auto rc = req_p.feed(std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(chunked_req.data()), chunked_req.size()));
    assert(rc.is_ok() && rc.value());
    assert(std::string(req_p.request().body.begin(), req_p.request().body.end()) == "hello");

    // 2. Zero-copy response path with multi-chunk body coalesced in one buffer
    http1_response_parser resp_p(lim);
    const std::string resp_raw =
        "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n2\r\nhi\r\n4\r\npong\r\n0\r\n\r\n";
    auto rr = resp_p.feed(std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(resp_raw.data()), resp_raw.size()));
    assert(rr.is_ok() && rr.value());
    assert(std::string(resp_p.response().body.begin(), resp_p.response().body.end()) == "hipong");

    // 3. Unread header cap enforcement
    http1_request_parser cap_p(lim);
    const std::string partial_hdr = "GET /ok HTTP/1.1\r\nHost: localhost\r\n";
    assert(cap_p
               .feed(std::span<const std::uint8_t>(
                   reinterpret_cast<const std::uint8_t*>(partial_hdr.data()), partial_hdr.size()))
               .is_ok());
    const std::string overflow_hdr(40, 'X');
    auto cap_err = cap_p.feed(std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(overflow_hdr.data()), overflow_hdr.size()));
    assert(cap_err.is_err() && cap_err.error().code == error_code::protocol_violation);
}

static void test_ws_masking_alignments_and_coalesced_frames() {
    std::vector<std::size_t> lengths;
    for (std::size_t n = 0; n <= 23; ++n) {
        lengths.push_back(n);
    }
    lengths.push_back(125);
    lengths.push_back(126);
    lengths.push_back(127);
    lengths.push_back(1029);

    // Coalesce masked frames starting at unaligned wire offset (index 1)
    std::vector<std::uint8_t> coalesced(1, 0x00);
    std::vector<std::vector<std::uint8_t>> expected_payloads;
    for (std::size_t len : lengths) {
        std::vector<std::uint8_t> payload(len);
        for (std::size_t i = 0; i < len; ++i) {
            payload[i] = static_cast<std::uint8_t>((len + i * 7U) & 0xFFU);
        }
        auto wire =
            encode_ws_frame_view(true, ws_opcode::binary, false, payload, /*mask=*/true);
        assert(wire.is_ok());
        coalesced.insert(coalesced.end(), wire.value().begin(), wire.value().end());
        expected_payloads.push_back(std::move(payload));
    }

    // Decode all coalesced frames via unaligned single-span feed (zero-copy fast path)
    ws_frame_decoder fast_dec(/*expect_masked=*/true);
    auto fast_res = fast_dec.feed(std::span<const std::uint8_t>(coalesced.data() + 1,
                                                                coalesced.size() - 1));
    assert(fast_res.is_ok() && fast_res.value().size() == lengths.size());
    for (std::size_t i = 0; i < lengths.size(); ++i) {
        assert(fast_res.value()[i].payload == expected_payloads[i]);
    }

    // Decode split chunks (including odd splits mid-mask-key and mid-payload)
    ws_frame_decoder split_dec(/*expect_masked=*/true);
    std::vector<ws_frame> split_out;
    std::size_t offset = 1;
    std::size_t step = 3;
    while (offset < coalesced.size()) {
        const std::size_t n = std::min(step, coalesced.size() - offset);
        auto r = split_dec.feed(std::span<const std::uint8_t>(coalesced.data() + offset, n));
        assert(r.is_ok());
        for (auto& f : r.value()) {
            split_out.push_back(std::move(f));
        }
        offset += n;
        step = (step % 19U) + 1U;
    }
    assert(split_out.size() == lengths.size());
    for (std::size_t i = 0; i < lengths.size(); ++i) {
        assert(split_out[i].payload == expected_payloads[i]);
    }

    // Unread frame cap enforcement after prior valid frames were consumed via cursor
    ws_limits cap_lim{};
    cap_lim.max_frame_payload = 128;
    ws_frame_decoder capped_dec(/*expect_masked=*/false, cap_lim);
    std::vector<std::uint8_t> small_payload(100, 0x41);
    auto small_wire =
        encode_ws_frame_view(true, ws_opcode::binary, false, small_payload, /*mask=*/false);
    assert(small_wire.is_ok());
    assert(capped_dec.feed(small_wire.value()).is_ok());
    assert(capped_dec.feed(small_wire.value()).is_ok());  // >128 cumulative, <=128 per frame

    std::vector<std::uint8_t> big_payload(200, 0x42);
    auto big_wire =
        encode_ws_frame_view(true, ws_opcode::binary, false, big_payload, /*mask=*/false);
    assert(big_wire.is_ok());
    auto cap_res = capped_dec.feed(big_wire.value());
    assert(cap_res.is_err() && cap_res.error().code == error_code::protocol_violation);
}

int main() {
    test_http1_serializer_and_crlf_guard();
    test_http1_parser_fixed_chunked_and_smuggling();
    test_websocket_rfc6455_core();
    test_http1_cursor_and_cap_regression();
    test_ws_masking_alignments_and_coalesced_frames();
    std::cout << "PASS test_http_ws_cores: HTTP/1.1 (fixed, chunked, CRLF/smuggling defense) & "
                 "WebSocket RFC 6455 (SHA-1 accept, masking, UTF-8, close/RSV rules)\n";
    return 0;
}
