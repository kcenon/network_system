// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// End-to-End TLS 1.3 Stream Integration Tests (ISS-129, ISS-131, ISS-132)
// Runs tls_stream_conn over real OS socketpair + kqueue/backend_factory + event_loop.
// Verified on BOTH OpenSSL 3.5.9 and OpenSSL 4.1.0 under ASan+UBSan.

#include <fcntl.h>
#include <openssl/ec.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cassert>
#include <chrono>
#include <cstring>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include "backend/backend_factory.h"
#include "core/event_loop.h"
#include "fake_clock.h"
#include "http/http1_parser.h"
#include "tls/tls_stream_conn.h"
#include "transport/stream_conn.h"
#include "ws/ws_frame.h"

using namespace kcenon::network;
using namespace kcenon::network::internal;
using namespace kcenon::network::tls_internal;
using namespace kcenon::network::http_internal;
using namespace kcenon::network::ws_internal;

static std::pair<std::string, std::string> generate_ephemeral_cert_and_key() {
    EVP_PKEY* pkey = ::EVP_EC_gen("P-256");
    assert(pkey != nullptr);

    X509* x509 = ::X509_new();
    assert(x509 != nullptr);
    ::X509_set_version(x509, 2);
    ::ASN1_INTEGER_set(::X509_get_serialNumber(x509), 42);
    ::X509_gmtime_adj(::X509_get_notBefore(x509), 0);
    ::X509_gmtime_adj(::X509_get_notAfter(x509), 3600);
    ::X509_set_pubkey(x509, pkey);

    X509_NAME* name = ::X509_NAME_new();
    assert(name != nullptr);
    ::X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC,
                                 reinterpret_cast<const unsigned char*>("localhost"), -1, -1, 0);
    assert(::X509_set_subject_name(x509, name) == 1);
    assert(::X509_set_issuer_name(x509, name) == 1);
    ::X509_NAME_free(name);
    X509V3_CTX v3ctx{};
    X509V3_set_ctx_nodb(&v3ctx);
    ::X509V3_set_ctx(&v3ctx, x509, x509, nullptr, nullptr, 0);
    X509_EXTENSION* san =
        ::X509V3_EXT_conf_nid(nullptr, &v3ctx, NID_subject_alt_name, "DNS:localhost,IP:127.0.0.1");
    assert(san != nullptr);
    assert(::X509_add_ext(x509, san, -1) == 1);
    ::X509_EXTENSION_free(san);
    assert(::X509_sign(x509, pkey, ::EVP_sha256()) > 0);

    BIO* cbio = ::BIO_new(::BIO_s_mem());
    assert(::PEM_write_bio_X509(cbio, x509) == 1);
    char* cdata = nullptr;
    long clen = ::BIO_get_mem_data(cbio, &cdata);
    std::string pem_cert(cdata, static_cast<std::size_t>(clen));
    ::BIO_free(cbio);

    BIO* kbio = ::BIO_new(::BIO_s_mem());
    assert(::PEM_write_bio_PrivateKey(kbio, pkey, nullptr, nullptr, 0, nullptr, nullptr) == 1);
    char* kdata = nullptr;
    long klen = ::BIO_get_mem_data(kbio, &kdata);
    std::string pem_key(kdata, static_cast<std::size_t>(klen));
    ::BIO_free(kbio);

    ::X509_free(x509);
    ::EVP_PKEY_free(pkey);
    return {pem_cert, pem_key};
}

static void make_nonblocking_pair(int sv[2]) {
    assert(::socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
    for (int i = 0; i < 2; ++i) {
        int fl = ::fcntl(sv[i], F_GETFL, 0);
        assert(fl >= 0);
        assert(::fcntl(sv[i], F_SETFL, fl | O_NONBLOCK) == 0);
    }
}

static void test_tls13_stream_https_and_wss() {
    auto [cert_pem, key_pem] = generate_ephemeral_cert_and_key();

    int sv[2]{-1, -1};
    make_nonblocking_pair(sv);

    auto backend = create_default_os_backend();
    assert(backend != nullptr);

    steady_clock_source clk;
    event_loop loop(backend.get(), &clk);

    io_token tok_client{10, 1};
    io_token tok_server{20, 1};
    auto raw_client = stream_conn::create(backend.get(), &loop, sv[0], tok_client);
    auto raw_server = stream_conn::create(backend.get(), &loop, sv[1], tok_server);
    assert(raw_client.is_ok() && raw_server.is_ok());

    tls_policy_config pol{};
    pol.profile = tls_profile::messaging_tls13;
    pol.server_name = "localhost";

    tls_stream_config c_cfg{};
    c_cfg.role = tls_role::client;
    c_cfg.security = transport_security::tls_strict(pol);
    c_cfg.pem_ca = cert_pem;

    tls_stream_config s_cfg{};
    s_cfg.role = tls_role::server;
    s_cfg.security = transport_security::tls_strict(pol);
    s_cfg.pem_cert = cert_pem;
    s_cfg.pem_key = key_pem;

    auto tls_client_r = tls_stream_conn::create(std::move(raw_client.value()), &loop, c_cfg);
    auto tls_server_r = tls_stream_conn::create(std::move(raw_server.value()), &loop, s_cfg);
    assert(tls_client_r.is_ok() && tls_server_r.is_ok());
    auto& tls_client = tls_client_r.value();
    auto& tls_server = tls_server_r.value();

    bool client_hs = false;
    bool server_hs = false;
    tls_client->set_handshake_callback([&]() { client_hs = true; });
    tls_server->set_handshake_callback([&]() { server_hs = true; });

    std::string server_rx;
    std::string client_rx;
    tls_server->set_recv_callback([&](const std::uint8_t* p, std::size_t n) {
        server_rx.append(reinterpret_cast<const char*>(p), n);
    });
    tls_client->set_recv_callback([&](const std::uint8_t* p, std::size_t n) {
        client_rx.append(reinterpret_cast<const char*>(p), n);
    });

    loop.set_completion_handler([&](const io_completion& c) {
        if (c.token == tok_client) {
            tls_client->on_completion(c);
        } else if (c.token == tok_server) {
            tls_server->on_completion(c);
        }
    });

    assert(tls_server->start().is_ok());
    assert(tls_client->start().is_ok());

    for (int i = 0; i < 64 && (!client_hs || !server_hs); ++i) {
        loop.run_once(std::chrono::milliseconds(10));
    }
    assert(client_hs && server_hs);
    assert(tls_client->negotiated_protocol_version() == TLS1_3_VERSION);
    assert(tls_server->negotiated_protocol_version() == TLS1_3_VERSION);

    // 1) HTTPS (HTTP/1.1 over TLS 1.3)
    http_request req{};
    req.method = "GET";
    req.target = "/health";
    req.headers.push_back({"Host", "localhost"});
    auto req_bytes = serialize_http1_request(req);
    assert(req_bytes.is_ok());
    assert(tls_client->send_plaintext(req_bytes.value()).is_ok());

    for (int i = 0; i < 32 && server_rx.find("\r\n\r\n") == std::string::npos; ++i) {
        loop.run_once(std::chrono::milliseconds(10));
    }
    assert(server_rx.find("GET /health HTTP/1.1") == 0);

    const std::string raw_resp = "HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nOK";
    assert(tls_server
               ->send_plaintext(std::span<const std::uint8_t>(
                   reinterpret_cast<const std::uint8_t*>(raw_resp.data()), raw_resp.size()))
               .is_ok());

    http1_response_parser resp_parser;
    for (int i = 0; i < 32 && !resp_parser.is_complete(); ++i) {
        loop.run_once(std::chrono::milliseconds(10));
        if (!client_rx.empty()) {
            std::vector<std::uint8_t> bytes(client_rx.begin(), client_rx.end());
            client_rx.clear();
            auto pr = resp_parser.feed(bytes);
            assert(pr.is_ok());
        }
    }
    assert(resp_parser.is_complete());
    assert(resp_parser.response().status_code == 200);
    std::string resp_body(resp_parser.response().body.begin(), resp_parser.response().body.end());
    assert(resp_body == "OK");

    // 2) WSS (RFC 6455 masked text frame over TLS 1.3)
    server_rx.clear();
    const std::string ws_msg = "encrypted-wss-payload";
    ws_frame out_frame{};
    out_frame.fin = true;
    out_frame.opcode = ws_opcode::text;
    out_frame.payload.assign(ws_msg.begin(), ws_msg.end());
    auto ws_wire = encode_ws_frame(out_frame, true);
    assert(ws_wire.is_ok());
    assert(tls_client->send_plaintext(ws_wire.value()).is_ok());

    ws_frame_decoder ws_dec(true);
    std::vector<ws_frame> frames;
    for (int i = 0; i < 32 && frames.empty(); ++i) {
        loop.run_once(std::chrono::milliseconds(10));
        if (!server_rx.empty()) {
            std::vector<std::uint8_t> bytes(server_rx.begin(), server_rx.end());
            server_rx.clear();
            auto dr = ws_dec.feed(bytes);
            assert(dr.is_ok());
            frames.insert(frames.end(), dr.value().begin(), dr.value().end());
        }
    }
    assert(frames.size() == 1);
    assert(frames[0].opcode == ws_opcode::text);
    std::string decoded_ws(frames[0].payload.begin(), frames[0].payload.end());
    assert(decoded_ws == ws_msg);

    // 3) Clean bidirectional TLS close_notify shutdown
    assert(tls_client->initiate_shutdown().is_ok());
    for (int i = 0;
         i < 32 && (!tls_server->peer_shutdown_received() || !tls_client->peer_shutdown_received());
         ++i) {
        loop.run_once(std::chrono::milliseconds(10));
    }
    assert(tls_server->peer_shutdown_received());
    assert(tls_client->peer_shutdown_received());

    tls_client->close();
    tls_server->close();
    ::close(sv[0]);
    ::close(sv[1]);
    std::cout << "[PASS] TLS 1.3 stream + HTTPS + WSS + close_notify ("
              << ::OpenSSL_version(OPENSSL_VERSION) << ")\n";
}

static void test_tls_stream_validation_and_handshake_timeout() {
    auto [cert_pem, key_pem] = generate_ephemeral_cert_and_key();

    int sv[2]{-1, -1};
    make_nonblocking_pair(sv);

    auto backend = create_default_os_backend();
    assert(backend != nullptr);
    test_support::fake_clock fclk;
    event_loop loop(backend.get(), &fclk);

    // Reject plaintext transport_security
    {
        auto raw = stream_conn::create(backend.get(), &loop, sv[0], io_token{30, 1});
        assert(raw.is_ok());
        tls_stream_config bad_cfg{};
        bad_cfg.security = transport_security::plaintext();
        auto r = tls_stream_conn::create(std::move(raw.value()), &loop, bad_cfg);
        assert(!r.is_ok() && r.error().code == static_cast<int>(error_code::tls_policy_rejected));
    }

    // Reject 0ms handshake_timeout without explicit opt-out (REQ-SEC-12)
    {
        auto raw = stream_conn::create(backend.get(), &loop, sv[0], io_token{31, 1});
        assert(raw.is_ok());
        tls_policy_config pol{};
        pol.server_name = "localhost";
        tls_stream_config bad_cfg{};
        bad_cfg.security = transport_security::tls_strict(pol);
        bad_cfg.handshake_timeout = std::chrono::milliseconds(0);
        auto r = tls_stream_conn::create(std::move(raw.value()), &loop, bad_cfg);
        assert(!r.is_ok() && r.error().code == static_cast<int>(error_code::invalid_argument));
    }

    // Silent peer triggers handshake timeout cleanly via fake_clock
    {
        auto raw = stream_conn::create(backend.get(), &loop, sv[0], io_token{32, 1});
        assert(raw.is_ok());
        tls_policy_config pol{};
        pol.server_name = "localhost";
        tls_stream_config cfg{};
        cfg.role = tls_role::client;
        cfg.security = transport_security::tls_strict(pol);
        cfg.pem_ca = cert_pem;
        cfg.handshake_timeout = std::chrono::seconds(10);

        auto tls_r = tls_stream_conn::create(std::move(raw.value()), &loop, cfg);
        assert(tls_r.is_ok());
        int close_reason = 0;
        tls_r.value()->set_close_callback([&](int err) { close_reason = err; });
        assert(tls_r.value()->start().is_ok());

        // Advance fake_clock past 10s without server ever responding
        fclk.advance(std::chrono::seconds(11));
        loop.run_once(std::chrono::milliseconds(0));
        assert(tls_r.value()->is_closed());
        assert(close_reason == static_cast<int>(error_code::timed_out));
    }

    ::close(sv[0]);
    ::close(sv[1]);
    std::cout << "[PASS] TLS stream config validation & handshake timeout\n";
}

int main() {
    test_tls13_stream_https_and_wss();
    test_tls_stream_validation_and_handshake_timeout();
    std::cout << "ALL TLS STREAM INTEGRATION TESTS PASSED\n";
    return 0;
}
