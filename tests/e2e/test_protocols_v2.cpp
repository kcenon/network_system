// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// ADR-028 Protocol Adoption E2E & Sans-I/O Test Suite
// Verifies HTTP/2 (RFC 9113 + HPACK + Rapid Reset / CONTINUATION flood),
// gRPC over HTTP/2 (5-byte framing + trailers + status codes),
// OpenSSL 3.5+/4.x native QUIC (RFC 9000/9002 + quic_session + messaging_quic_client),
// and HTTP/3 (RFC 9114 + QPACK over QUIC).

#include <kcenon/network/core/messaging_quic_client.h>
#include <kcenon/network/core/messaging_quic_server.h>
#include <kcenon/network/core/messaging_udp_client.h>
#include <kcenon/network/core/messaging_udp_server.h>
#include <kcenon/network/core/messaging_ws_client.h>
#include <kcenon/network/core/messaging_ws_server.h>
#include <kcenon/network/facade/dtls_facade.h>
#include <kcenon/network/facade/grpc_facade.h>
#include <kcenon/network/facade/http2_facade.h>
#include <kcenon/network/facade/http3_facade.h>
#include <kcenon/network/facade/quic_facade.h>
#include <kcenon/network/session/quic_session.h>

#include "http2/h2_connection.h"
#include "http2/hpack_huffman.h"

#if !defined(KCENON_NETWORK_NO_TLS)
    #include <openssl/evp.h>
    #include <openssl/pem.h>
    #include <openssl/x509.h>
    #include <openssl/x509v3.h>
#endif

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace kcenon::network;
using namespace std::chrono_literals;

namespace {

template <typename Pred>
bool wait_until(Pred&& pred, std::chrono::milliseconds timeout = 5000ms) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        if (pred())
            return true;
        std::this_thread::sleep_for(5ms);
    }
    return pred();
}

#if !defined(KCENON_NETWORK_NO_TLS)
struct temp_cert_files {
    std::string cert_path;
    std::string key_path;
    ~temp_cert_files() {
        if (!cert_path.empty())
            std::remove(cert_path.c_str());
        if (!key_path.empty())
            std::remove(key_path.c_str());
    }
};

temp_cert_files generate_localhost_cert() {
    EVP_PKEY* pkey = ::EVP_RSA_gen(2048);
    assert(pkey != nullptr);
    X509* x509 = ::X509_new();
    assert(x509 != nullptr);
    ::X509_set_version(x509, 2);
    ::ASN1_INTEGER_set(::X509_get_serialNumber(x509), 99);
    ::X509_gmtime_adj(::X509_get_notBefore(x509), -60);
    ::X509_gmtime_adj(::X509_get_notAfter(x509), 3600);
    ::X509_set_pubkey(x509, pkey);

    X509_NAME* name = ::X509_NAME_new();
    ::X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC,
                                 reinterpret_cast<const unsigned char*>("localhost"), -1, -1, 0);
    assert(::X509_set_subject_name(x509, name) == 1);
    assert(::X509_set_issuer_name(x509, name) == 1);
    ::X509_NAME_free(name);

    X509V3_CTX ctx{};
    X509V3_set_ctx_nodb(&ctx);
    ::X509V3_set_ctx(&ctx, x509, x509, nullptr, nullptr, 0);
    X509_EXTENSION* san =
        ::X509V3_EXT_conf_nid(nullptr, &ctx, NID_subject_alt_name, "DNS:localhost,IP:127.0.0.1");
    assert(san != nullptr);
    ::X509_add_ext(x509, san, -1);
    ::X509_EXTENSION_free(san);
    assert(::X509_sign(x509, pkey, ::EVP_sha256()) != 0);

    temp_cert_files f;
    const auto ts = std::chrono::steady_clock::now().time_since_epoch().count();
    f.cert_path = "/tmp/kcenon_v2_proto_cert_" + std::to_string(ts) + ".pem";
    f.key_path = "/tmp/kcenon_v2_proto_key_" + std::to_string(ts) + ".pem";
    FILE* cf = std::fopen(f.cert_path.c_str(), "wb");
    assert(cf != nullptr);
    assert(::PEM_write_X509(cf, x509) == 1);
    std::fclose(cf);
    FILE* kf = std::fopen(f.key_path.c_str(), "wb");
    assert(kf != nullptr);
    assert(::PEM_write_PrivateKey(kf, pkey, nullptr, nullptr, 0, nullptr, nullptr) == 1);
    std::fclose(kf);
    ::X509_free(x509);
    ::EVP_PKEY_free(pkey);
    return f;
}
#endif

void test_http2_sans_io_and_dos_defenses() {
    // 1. HPACK encode/decode round-trip
    http2_internal::hpack_codec enc;
    http2_internal::hpack_codec dec;
    http2_internal::header_list_t hdrs = {
        {":method", "POST"},
        {":path", "/api/v2"},
        {":scheme", "https"},
        {"x-custom", "kcenon-h2"},
    };
    auto encoded = enc.encode(hdrs);
    auto decoded = dec.decode(encoded);
    assert(decoded.is_ok());
    assert(decoded.value() == hdrs);

    // 1b. RFC 7541 Appendix C.4 Huffman official test vectors + strict padding/EOS rejection
    {
        // "www.example.com" -> f1 e3 c2 e5 f2 3a 6b a0 ab 90 f4 ff
        const std::vector<std::uint8_t> vec_www = {0xf1, 0xe3, 0xc2, 0xe5, 0xf2, 0x3a,
                                                   0x6b, 0xa0, 0xab, 0x90, 0xf4, 0xff};
        std::string dec_str;
        assert(http2_internal::huffman_decode(vec_www, 256, dec_str));
        assert(dec_str == "www.example.com");
        assert(http2_internal::huffman_encode("www.example.com") == vec_www);

        // "no-cache" -> a8 eb 10 64 9c bf
        const std::vector<std::uint8_t> vec_nc = {0xa8, 0xeb, 0x10, 0x64, 0x9c, 0xbf};
        assert(http2_internal::huffman_decode(vec_nc, 256, dec_str));
        assert(dec_str == "no-cache");
        assert(http2_internal::huffman_encode("no-cache") == vec_nc);

        // Full HPACK header block with Huffman-encoded literal (RFC 7541 C.4.1: :authority =
        // www.example.com)
        const std::vector<std::uint8_t> hpack_huff_block = {0x82, 0x86, 0x84, 0x41, 0x8c, 0xf1,
                                                            0xe3, 0xc2, 0xe5, 0xf2, 0x3a, 0x6b,
                                                            0xa0, 0xab, 0x90, 0xf4, 0xff};
        http2_internal::hpack_codec huff_dec;
        auto hres = huff_dec.decode(hpack_huff_block);
        assert(hres.is_ok() && hres.value().size() == 4);
        assert(hres.value()[0].first == ":method" && hres.value()[0].second == "GET");
        assert(hres.value()[3].first == ":authority" &&
               hres.value()[3].second == "www.example.com");

        // Strict RFC 7541 section 5.2: >7 bits padding (0xff) must be rejected
        const std::vector<std::uint8_t> bad_pad_over7 = {0xf1, 0xe3, 0xc2, 0xe5, 0xf2, 0x3a, 0x6b,
                                                         0xa0, 0xab, 0x90, 0xf4, 0xff, 0xff};
        assert(!http2_internal::huffman_decode(bad_pad_over7, 256, dec_str));

        // Strict RFC 7541 section 5.2: non-1 padding bits must be rejected
        const std::vector<std::uint8_t> bad_pad_zero = {0xf1, 0xe3, 0xc2, 0xe5, 0xf2, 0x3a,
                                                        0x6b, 0xa0, 0xab, 0x90, 0xf4, 0xfe};
        assert(!http2_internal::huffman_decode(bad_pad_zero, 256, dec_str));

        // Strict RFC 7541 section 5.2: explicit EOS (30 ones) must be rejected
        const std::vector<std::uint8_t> bad_eos = {0xff, 0xff, 0xff, 0xff};
        assert(!http2_internal::huffman_decode(bad_eos, 256, dec_str));
    }

    // 2. Rapid Reset (CVE-2023-44487) defense
    http2::h2_limits lim{};
    lim.max_rst_stream_per_conn = 3;
    http2_internal::h2_connection srv(http2_internal::h2_role::server, lim);
    srv.start();
    const char preface[] = "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n";
    assert(
        srv.feed(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(preface), 24))
            .is_ok());

    auto make_rst = [](std::uint32_t sid) {
        std::vector<std::uint8_t> f = {0, 0, 4, 0x03, 0, 0, 0, 0, static_cast<std::uint8_t>(sid),
                                       0, 0, 0, 0x08};
        return f;
    };
    assert(srv.feed(make_rst(1)).is_ok());
    assert(srv.feed(make_rst(3)).is_ok());
    assert(srv.feed(make_rst(5)).is_ok());
    auto flood = srv.feed(make_rst(7));
    assert(flood.is_err());
    assert(srv.goaway_sent());

    // 2b. Coalesced multi-frame H2 transfer, flow-control flush, and WINDOW_UPDATE batching
    {
        http2_internal::h2_connection h2c(http2_internal::h2_role::client);
        http2_internal::h2_connection h2s(http2_internal::h2_role::server);
        std::vector<http2::h2_request> rx_reqs;
        h2s.set_request_callback([&](const http2::h2_request& r) { rx_reqs.push_back(r); });

        h2c.start();
        h2s.start();
        assert(h2s.feed(h2c.take_outbound()).is_ok());
        assert(h2c.feed(h2s.take_outbound()).is_ok());
        assert(h2s.feed(h2c.take_outbound()).is_ok());

        http::http_request r_small{};
        r_small.method = "POST";
        r_small.target = "/small";
        r_small.body.assign(4096, 0x5A);

        http::http_request r_large{};
        r_large.method = "POST";
        r_large.target = "/large";
        r_large.body.resize(80 * 1024);
        for (std::size_t i = 0; i < r_large.body.size(); ++i) {
            r_large.body[i] = static_cast<std::uint8_t>(i & 0xFFU);
        }

        auto s1 = h2c.submit_request(r_small, "example.internal");
        auto s3 = h2c.submit_request(r_large, "example.internal");
        assert(s1.is_ok() && s3.is_ok());

        for (int round = 0; round < 8 && rx_reqs.size() < 2; ++round) {
            auto c_out = h2c.take_outbound();
            if (!c_out.empty()) {
                assert(h2s.feed(c_out).is_ok());
            }
            auto s_out = h2s.take_outbound();
            if (!s_out.empty()) {
                assert(h2c.feed(s_out).is_ok());
            }
        }
        assert(rx_reqs.size() == 2);
        assert(rx_reqs[0].req.body == r_small.body);
        assert(rx_reqs[1].req.body == r_large.body);

        // Verify batched WINDOW_UPDATE threshold & END_STREAM suppression of stream WINDOW_UPDATE
        http2::h2_limits wide_lim{};
        wide_lim.max_frame_size = 65536;
        http2_internal::h2_connection wc(http2_internal::h2_role::client, wide_lim);
        http2_internal::h2_connection ws(http2_internal::h2_role::server, wide_lim);
        std::size_t ws_reqs = 0;
        ws.set_request_callback([&](const http2::h2_request&) { ++ws_reqs; });
        wc.start();
        ws.start();
        assert(ws.feed(wc.take_outbound()).is_ok());
        assert(wc.feed(ws.take_outbound()).is_ok());
        assert(ws.feed(wc.take_outbound()).is_ok());
        (void)ws.take_outbound();

        // Single tiny END_STREAM request stays below k_conn_wu_threshold -> 0 WINDOW_UPDATEs.
        http::http_request tiny{};
        tiny.method = "POST";
        tiny.target = "/tiny";
        tiny.body.assign(128, 0x11);
        assert(wc.submit_request(tiny, "example.internal").is_ok());
        assert(ws.feed(wc.take_outbound()).is_ok());
        auto tiny_out = ws.take_outbound();
        std::size_t wu_conn_tiny = 0;
        std::size_t wu_stream_tiny = 0;
        for (std::size_t off = 0; off + 9 <= tiny_out.size();) {
            const std::uint32_t flen = (static_cast<std::uint32_t>(tiny_out[off]) << 16) |
                                       (static_cast<std::uint32_t>(tiny_out[off + 1]) << 8) |
                                       static_cast<std::uint32_t>(tiny_out[off + 2]);
            const std::uint8_t ftype = tiny_out[off + 3];
            const std::uint32_t fsid = ((static_cast<std::uint32_t>(tiny_out[off + 5]) & 0x7FU)
                                        << 24) |
                                       (static_cast<std::uint32_t>(tiny_out[off + 6]) << 16) |
                                       (static_cast<std::uint32_t>(tiny_out[off + 7]) << 8) |
                                       static_cast<std::uint32_t>(tiny_out[off + 8]);
            if (ftype == 0x08) {
                if (fsid == 0) {
                    ++wu_conn_tiny;
                } else {
                    ++wu_stream_tiny;
                }
            }
            off += 9U + flen;
        }
        assert(ws_reqs == 1 && wu_conn_tiny == 0 && wu_stream_tiny == 0);

        // Single large 40KB END_STREAM DATA frame crosses k_conn_wu_threshold -> connection
        // WINDOW_UPDATE emitted, stream WINDOW_UPDATE suppressed because stream ended.
        http::http_request bulk{};
        bulk.method = "POST";
        bulk.target = "/bulk";
        bulk.body.assign(40960, 0x22);
        assert(wc.submit_request(bulk, "example.internal").is_ok());
        assert(ws.feed(wc.take_outbound()).is_ok());
        auto bulk_out = ws.take_outbound();
        std::size_t wu_conn_bulk = 0;
        std::size_t wu_stream_bulk = 0;
        for (std::size_t off = 0; off + 9 <= bulk_out.size();) {
            const std::uint32_t flen = (static_cast<std::uint32_t>(bulk_out[off]) << 16) |
                                       (static_cast<std::uint32_t>(bulk_out[off + 1]) << 8) |
                                       static_cast<std::uint32_t>(bulk_out[off + 2]);
            const std::uint8_t ftype = bulk_out[off + 3];
            const std::uint32_t fsid = ((static_cast<std::uint32_t>(bulk_out[off + 5]) & 0x7FU)
                                        << 24) |
                                       (static_cast<std::uint32_t>(bulk_out[off + 6]) << 16) |
                                       (static_cast<std::uint32_t>(bulk_out[off + 7]) << 8) |
                                       static_cast<std::uint32_t>(bulk_out[off + 8]);
            if (ftype == 0x08) {
                if (fsid == 0) {
                    ++wu_conn_bulk;
                } else {
                    ++wu_stream_bulk;
                }
            }
            off += 9U + flen;
        }
        assert(ws_reqs == 2 && wu_conn_bulk == 1 && wu_stream_bulk == 0);
    }

    // 3. HTTP/3 varint + QPACK sans-I/O round-trip
    std::vector<std::uint8_t> vb;
    http3::encode_varint(vb, 0);
    http3::encode_varint(vb, 15293);
    http3::encode_varint(vb, 494878333ULL);
    std::size_t pos = 0;
    std::uint64_t v1 = 0, v2 = 0, v3 = 0;
    assert(http3::decode_varint(vb, pos, v1) && v1 == 0);
    assert(http3::decode_varint(vb, pos, v2) && v2 == 15293);
    assert(http3::decode_varint(vb, pos, v3) && v3 == 494878333ULL);

    auto qenc = http3::encode_qpack_fields({{":status", "200"}, {"x-proto", "h3"}});
    auto qdec = http3::decode_qpack_fields(qenc);
    assert(qdec.is_ok() && qdec.value().size() == 2 && qdec.value()[1].second == "h3");

    // 3b. QPACK Dynamic Table (RFC 9204) encoder/decoder stream + HTTP/3 trailing HEADERS
    {
        http3::qpack_dynamic_table enc_tbl(4096);
        http3::qpack_dynamic_table dec_tbl(4096);
        std::vector<std::uint8_t> enc_stream;
        std::vector<std::pair<std::string, std::string>> hdrs{
            {":status", "200"},
            {"x-custom-tenant", "kcenon-alpha"},
            {"x-trace-id", "trace-9876543210"},
        };
        auto sec1 = enc_tbl.encode_field_section(hdrs, enc_stream);
        assert(!enc_stream.empty());
        assert(enc_tbl.insert_count() ==
               2);  // 2 custom headers inserted; :status 200 uses static table
        assert(dec_tbl.apply_encoder_stream(enc_stream).is_ok());
        assert(dec_tbl.insert_count() == 2);
        auto dec1 = dec_tbl.decode_field_section(sec1);
        assert(dec1.is_ok() && dec1.value() == hdrs);

        // Second encode reuses dynamic table entries with ZERO new encoder instructions
        std::vector<std::uint8_t> enc_stream2;
        auto sec2 = enc_tbl.encode_field_section(hdrs, enc_stream2);
        assert(enc_stream2.empty());
        assert(sec2.size() < qenc.size() + 10);  // Highly compressed dynamic index references
        auto dec2 = dec_tbl.decode_field_section(sec2);
        assert(dec2.is_ok() && dec2.value() == hdrs);

        // HTTP/3 message with initial HEADERS + DATA + trailing HEADERS
        http3::h3_message h3m{};
        h3m.headers = {{":status", "200"}, {"content-type", "application/octet-stream"}};
        h3m.body = {'h', '3', '-', 'd', 'a', 't', 'a'};
        h3m.trailers = {{"x-h3-checksum", "crc32-ok"}, {"grpc-status", "0"}};
        auto wire = http3::encode_h3_message(h3m);
        auto parsed = http3::decode_h3_message(wire);
        assert(parsed.is_ok());
        assert(parsed.value().headers == h3m.headers);
        assert(parsed.value().body == h3m.body);
        assert(parsed.value().trailers == h3m.trailers);
        // HTTP/3 QPACK Huffman string encoding/decoding (RFC 9204 §4.1.2)
        const std::string sample = "www.kcenon.internal/api/v2/telemetry/status";
        auto huff = http3::detail::qpack_huffman_encode(sample);
        assert(huff.size() < sample.size());
        std::string decoded_huff;
        assert(http3::detail::qpack_huffman_decode(huff, 256, decoded_huff));
        assert(decoded_huff == sample);
        // Invalid non-1 padding in Huffman must be rejected
        const std::vector<std::uint8_t> bad_pad = {0x00};  // 5-bit '0' + 3 zero padding bits
        assert(!http3::detail::qpack_huffman_decode(bad_pad, 256, decoded_huff));
    }

    // 4. gRPC 5-byte frame round-trip (identity + zero-dependency RFC 1952 gzip)
    const std::string gmsg = "grpc-sans-io-payload";
    auto gf = grpc::encode_grpc_frame(std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(gmsg.data()), gmsg.size()));
    assert(gf.is_ok() && gf.value().size() == 5 + gmsg.size());
    auto gd = grpc::decode_grpc_frame(gf.value());
    assert(gd.is_ok() && std::string(gd.value().begin(), gd.value().end()) == gmsg);

    {
        // Compressible payload: verify real gzip compression ratio + exact round-trip
        std::string big;
        for (int i = 0; i < 64; ++i) {
            big += "kcenon-grpc-gzip-telemetry-record-0123456789;";
        }
        const std::vector<std::uint8_t> raw(big.begin(), big.end());
        auto gz = grpc::gzip_compress(raw);
        assert(gz.size() < raw.size() / 4);  // >4x compression
        auto ungz = grpc::gzip_decompress(gz);
        assert(ungz.is_ok() && ungz.value() == raw);

        // Zip-bomb protection: decompressing with tighter max_output_bytes must fail
        auto bomb = grpc::gzip_decompress(gz, 128);
        assert(bomb.is_err() && bomb.error().code == error_code::message_too_large);

        // Corrupted CRC-32 trailer must fail
        auto bad_crc = gz;
        bad_crc[bad_crc.size() - 5] ^= 0xFF;
        assert(grpc::gzip_decompress(bad_crc).is_err());

        // gRPC compressed frame round-trip
        auto cframe = grpc::encode_grpc_frame(raw, 4 * 1024 * 1024, true);
        assert(cframe.is_ok() && cframe.value()[0] == 1);
        assert(grpc::decode_grpc_frame(cframe.value()).is_err());  // rejected without gzip encoding
        auto cdec =
            grpc::decode_grpc_frame(cframe.value(), 4 * 1024 * 1024, grpc::grpc_compression::gzip);
        assert(cdec.is_ok() && cdec.value() == raw);
    }

    // 5. Plaintext HTTP/2 is rejected by policy (ADR-028 / REQ-SEC-02)
    facade::http2_facade::client_config bad_h2{};
    bad_h2.host = "127.0.0.1";
    bad_h2.port = 80;
    bad_h2.security = transport_security::plaintext();
    auto bad_r = facade::http2_facade::send_request(bad_h2, http::http_request{});
    assert(bad_r.is_err() && bad_r.error().code == error_code::tls_policy_rejected);

    // 6. Legacy convenience wrappers (UDP + WS) smoke test
    {
        execution_env env(execution_env_options{1, 2, 32});
        core::messaging_udp_server usrv("legacy_udp_srv", &env);
        assert(usrv.start_server(0).is_ok() && usrv.bound_port() != 0);
        core::messaging_udp_client ucli("legacy_udp_cli", &env);
        assert(ucli.start_client("127.0.0.1", usrv.bound_port()).is_ok());
        assert(ucli.stop_client().is_ok());
        assert(usrv.stop_server().is_ok());

        core::messaging_ws_server wsrv("legacy_ws_srv", "/ws", transport_security::plaintext(),
                                       &env);
        assert(wsrv.start_server(0).is_ok() && wsrv.bound_port() != 0);
        core::messaging_ws_client wcli("legacy_ws_cli", "/ws", transport_security::plaintext(),
                                       &env);
        assert(wcli.start_client("127.0.0.1", wsrv.bound_port()).is_ok());
        assert(wcli.stop_client().is_ok());
        assert(wsrv.stop_server().is_ok());
    }
}

#if defined(KCENON_NETWORK_NO_TLS)
void test_notls_rejections() {
    facade::quic_facade::server_config qscfg{};
    auto qs = facade::quic_facade::create_server(qscfg);
    assert(qs.is_err() && qs.error().code == error_code::operation_not_supported);

    facade::quic_facade::client_config qccfg{};
    auto qc = facade::quic_facade::create_client(qccfg);
    assert(qc.is_err() && qc.error().code == error_code::operation_not_supported);

    facade::dtls_facade::server_config dscfg{};
    auto ds = facade::dtls_facade::create_server(dscfg);
    assert(ds.is_err() && ds.error().code == error_code::operation_not_supported);
}
#else
void test_http2_grpc_quic_http3_e2e() {
    auto certs = generate_localhost_cert();
    execution_env env(execution_env_options{1, 2, 64});

    tls_policy_config srv_pol{};
    srv_pol.cert_chain_path = certs.cert_path;
    srv_pol.private_key_path = certs.key_path;
    srv_pol.profile = tls_profile::messaging_tls13;

    tls_policy_config cli_pol{};
    cli_pol.ca_bundle_path = certs.cert_path;
    cli_pol.server_name = "localhost";
    cli_pol.profile = tls_profile::messaging_tls13;

    // 1. HTTP/2 E2E over TLS 1.3 ALPN "h2"
    {
        core::http2_server::config scfg{};
        scfg.bind_address = "127.0.0.1";
        scfg.security = transport_security::tls_strict(srv_pol);
        core::http2_server srv(scfg, &env);
        srv.post("/h2/echo", [](const http2::h2_request& req) {
            http2::h2_response r{};
            r.resp = http::http_response::ok("h2:" + req.req.body_string(), "text/plain");
            r.resp.set_header("x-h2", "ok");
            r.trailers.emplace_back("x-trailer", "done");
            for (const auto& [k, v] : req.trailers) {
                if (k == "x-req-digest") {
                    r.trailers.emplace_back("x-echo-digest", v);
                }
            }
            return r;
        });
        assert(srv.start(0).is_ok());
        const std::uint16_t port = srv.bound_port();
        assert(port != 0);

        facade::http2_facade::client_config ccfg{};
        ccfg.host = "127.0.0.1";
        ccfg.port = port;
        ccfg.security = transport_security::tls_strict(cli_pol);
        ccfg.timeout = 5000ms;

        http::http_request req{};
        req.method = "POST";
        req.target = "/h2/echo";
        req.set_body("hello-http2");

        auto resp = facade::http2_facade::send_request(ccfg, req, &env);
        assert(resp.is_ok());
        assert(resp.value().resp.status_code == 200);
        assert(resp.value().resp.body_string() == "h2:hello-http2");
        assert(!resp.value().trailers.empty());
        assert(resp.value().trailers[0].first == "x-trailer");

        // 1b. Persistent multiplexed core::http2_client: 16 concurrent streams on 1 connection +
        // PING ACK
        core::http2_client mcli(ccfg, &env);
        assert(mcli.connect("127.0.0.1", port).is_ok());
        assert(mcli.is_connected());
        assert(mcli.ping(3000ms).is_ok());

        constexpr int k_streams = 16;
        std::vector<std::thread> workers;
        std::atomic<int> ok_count{0};
        for (int i = 0; i < k_streams; ++i) {
            workers.emplace_back([&, i]() {
                const std::string body = "stream-" + std::to_string(i);
                auto r = mcli.post("/h2/echo", std::vector<std::uint8_t>(body.begin(), body.end()));
                if (r.is_ok() && r.value().resp.status_code == 200 &&
                    r.value().resp.body_string() == "h2:" + body) {
                    ok_count.fetch_add(1, std::memory_order_relaxed);
                }
            });
        }
        for (auto& t : workers)
            t.join();
        assert(ok_count.load(std::memory_order_relaxed) == k_streams);
        assert(srv.connection_count() == 1);  // All 16 streams multiplexed over ONE TLS connection!
        // 1c. Flow-controlled large payload (>64KiB initial window) + request/response trailers
        {
            http::http_request big_req{};
            big_req.method = "POST";
            big_req.target = "/h2/echo";
            std::string big_body(160 * 1024, 'Z');
            big_req.set_body(big_body);
            std::vector<std::pair<std::string, std::string>> req_trailers{
                {"x-req-digest", "sha256-ok"}};
            auto big_r = mcli.send(big_req, req_trailers);
            assert(big_r.is_ok());
            assert(big_r.value().resp.status_code == 200);
            assert(big_r.value().resp.body_string() == "h2:" + big_body);
            assert(big_r.value().trailers.size() >= 2);
            assert(big_r.value().trailers[0].first == "x-trailer");
            assert(big_r.value().trailers[1].first == "x-echo-digest");
            assert(big_r.value().trailers[1].second == "sha256-ok");
        }
        assert(mcli.disconnect().is_ok());

        assert(srv.stop().is_ok());
        srv.wait_for_stop();
    }

    // 2. gRPC over HTTP/2 + TLS 1.3 E2E
    {
        core::grpc_server::config scfg{};
        scfg.bind_address = "127.0.0.1";
        scfg.security = transport_security::tls_strict(srv_pol);
        core::grpc_server srv(scfg, &env);
        srv.register_unary("/echo.EchoService/Echo", [](const grpc::grpc_request& req) {
            grpc::grpc_response r{};
            r.status.code = grpc::grpc_status_code::ok;
            std::string s(req.payload.begin(), req.payload.end());
            const std::string reply = "grpc-reply:" + s;
            r.payload.assign(reply.begin(), reply.end());
            return r;
        });
        assert(srv.start(0).is_ok());
        const std::uint16_t port = srv.bound_port();

        facade::grpc_facade::client_config ccfg{};
        ccfg.host = "127.0.0.1";
        ccfg.port = port;
        ccfg.security = transport_security::tls_strict(cli_pol);
        ccfg.timeout = 5000ms;

        const std::string p = "ping-grpc";
        auto ok_r = facade::grpc_facade::call_unary(ccfg, "/echo.EchoService/Echo",
                                                    std::vector<std::uint8_t>(p.begin(), p.end()),
                                                    {}, &env);
        assert(ok_r.is_ok());
        assert(ok_r.value().status.ok());
        assert(std::string(ok_r.value().payload.begin(), ok_r.value().payload.end()) ==
               "grpc-reply:ping-grpc");

        auto unimpl_r =
            facade::grpc_facade::call_unary(ccfg, "/echo.EchoService/Unknown", {}, {}, &env);
        assert(unimpl_r.is_ok());
        assert(unimpl_r.value().status.code == grpc::grpc_status_code::unimplemented);

        // 2b. Persistent multiplexed grpc_client + Server/Client/Bidi Streaming + Auth Interceptor
        srv.add_interceptor([](const std::string& method,
                               const std::vector<std::pair<std::string, std::string>>& md) {
            if (method == "/secure.Service/Secret") {
                for (const auto& [k, v] : md) {
                    if (http::iequals_ascii(k, "authorization") && v == "Bearer kcenon-ok") {
                        return grpc::grpc_status{grpc::grpc_status_code::ok, ""};
                    }
                }
                return grpc::grpc_status{grpc::grpc_status_code::unauthenticated, "missing token"};
            }
            return grpc::grpc_status{grpc::grpc_status_code::ok, ""};
        });
        srv.register_unary("/secure.Service/Secret", [](const grpc::grpc_request&) {
            grpc::grpc_response r{};
            const std::string ok = "secret-granted";
            r.payload.assign(ok.begin(), ok.end());
            r.trailers.emplace_back("x-grpc-audit", "passed");
            return r;
        });
        srv.enable_health_service();
        srv.enable_reflection_service();
        srv.set_service_health("echo.EchoService", grpc::grpc_health_status::serving);
        srv.set_service_health("draining.Service", grpc::grpc_health_status::serving);
        srv.set_service_health("draining.Service", grpc::grpc_health_status::not_serving);
        srv.register_server_streaming("/stream.Service/Range", [](const grpc::grpc_request&) {
            grpc::grpc_stream_response r{};
            for (int i = 0; i < 4; ++i) {
                const std::string s = "item-" + std::to_string(i);
                r.messages.emplace_back(s.begin(), s.end());
            }
            return r;
        });
        srv.register_client_streaming("/stream.Service/Sum",
                                      [](const grpc::grpc_stream_request& req) {
                                          grpc::grpc_response r{};
                                          std::string joined;
                                          for (const auto& m : req.messages) {
                                              if (!joined.empty())
                                                  joined += "+";
                                              joined.append(m.begin(), m.end());
                                          }
                                          r.payload.assign(joined.begin(), joined.end());
                                          return r;
                                      });
        srv.register_bidi_streaming("/stream.Service/Upper",
                                    [](const grpc::grpc_stream_request& req) {
                                        grpc::grpc_stream_response r{};
                                        for (const auto& m : req.messages) {
                                            std::string s(m.begin(), m.end());
                                            const std::string out = "echo:" + s;
                                            r.messages.emplace_back(out.begin(), out.end());
                                        }
                                        return r;
                                    });

        core::grpc_client gcli(ccfg, &env);
        assert(gcli.connect("127.0.0.1", port).is_ok());
        assert(gcli.is_connected());
        assert(gcli.ping(3000ms).is_ok());

        // Interceptor rejects without token, allows with valid token
        auto denied = gcli.call_unary("/secure.Service/Secret", {});
        assert(denied.is_ok() &&
               denied.value().status.code == grpc::grpc_status_code::unauthenticated);
        auto granted =
            gcli.call_unary("/secure.Service/Secret", {}, {{"authorization", "Bearer kcenon-ok"}});
        assert(granted.is_ok() && granted.value().status.ok());
        assert(std::string(granted.value().payload.begin(), granted.value().payload.end()) ==
               "secret-granted");

        // Server streaming (1 -> 4)
        auto ss = gcli.call_server_streaming("/stream.Service/Range", {});
        assert(ss.is_ok() && ss.value().status.ok() && ss.value().messages.size() == 4);
        assert(std::string(ss.value().messages[3].begin(), ss.value().messages[3].end()) ==
               "item-3");

        // Client streaming (3 -> 1)
        auto cs = gcli.call_client_streaming("/stream.Service/Sum", {{'a'}, {'b'}, {'c'}});
        assert(cs.is_ok() && cs.value().status.ok());
        assert(std::string(cs.value().payload.begin(), cs.value().payload.end()) == "a+b+c");

        // Bidi streaming (3 -> 3)
        auto bs = gcli.call_bidi_streaming("/stream.Service/Upper", {{'x'}, {'y'}, {'z'}});
        assert(bs.is_ok() && bs.value().status.ok() && bs.value().messages.size() == 3);
        assert(std::string(bs.value().messages[2].begin(), bs.value().messages[2].end()) ==
               "echo:z");

        // 2c. Custom gRPC trailers, grpc-timeout deadline enforcement, and grpc.health.v1
        // Health/Check
        assert(grpc::parse_grpc_timeout("500m").is_ok() &&
               grpc::parse_grpc_timeout("500m").value() == std::chrono::milliseconds(500));
        assert(grpc::parse_grpc_timeout("2S").is_ok() &&
               grpc::parse_grpc_timeout("2S").value() == std::chrono::seconds(2));
        assert(grpc::parse_grpc_timeout("bad").is_err());

        bool saw_audit_trailer = false;
        for (const auto& [k, v] : granted.value().trailers) {
            if (k == "x-grpc-audit" && v == "passed")
                saw_audit_trailer = true;
        }
        assert(saw_audit_trailer);

        auto expired = gcli.call_unary("/echo.EchoService/Echo", {}, {{"grpc-timeout", "0m"}});
        assert(expired.is_ok() &&
               expired.value().status.code == grpc::grpc_status_code::deadline_exceeded);

        auto h_all = gcli.check_health("");
        assert(h_all.is_ok() && h_all.value() == grpc::grpc_health_status::serving);
        auto h_echo = gcli.check_health("echo.EchoService");
        assert(h_echo.is_ok() && h_echo.value() == grpc::grpc_health_status::serving);
        auto h_drain = gcli.check_health("draining.Service");
        assert(h_drain.is_ok() && h_drain.value() == grpc::grpc_health_status::not_serving);
        auto h_unk = gcli.check_health("nonexistent.Service");
        assert(h_unk.is_ok() && h_unk.value() == grpc::grpc_health_status::service_unknown);

        // 2d. Health/Watch streaming history & ServerReflection list_services
        auto hw = gcli.watch_health("draining.Service");
        assert(hw.is_ok() && hw.value().size() == 2);
        assert(hw.value()[0] == grpc::grpc_health_status::serving);
        assert(hw.value()[1] == grpc::grpc_health_status::not_serving);

        auto svcs = gcli.list_services();
        assert(svcs.is_ok());
        auto has_svc = [&](const std::string& name) {
            return std::find(svcs.value().begin(), svcs.value().end(), name) != svcs.value().end();
        };
        assert(has_svc("echo.EchoService"));
        assert(has_svc("grpc.health.v1.Health"));
        assert(has_svc("grpc.reflection.v1.ServerReflection"));

        // 2e. Multi-endpoint round-robin load balancing & failover across 2 gRPC servers
        {
            core::grpc_server::config gscfg2{};
            gscfg2.bind_address = "127.0.0.1";
            gscfg2.security = transport_security::tls_strict(srv_pol);
            core::grpc_server srv2(gscfg2, &env);
            std::atomic<int> srv2_hits{0};
            srv2.register_unary("/echo.EchoService/Echo", [&](const grpc::grpc_request& req) {
                srv2_hits.fetch_add(1, std::memory_order_relaxed);
                grpc::grpc_response r{};
                r.payload = req.payload;
                r.status = {grpc::grpc_status_code::ok, ""};
                return r;
            });
            assert(srv2.start(0).is_ok());
            const std::uint16_t port2 = srv2.bound_port();
            assert(port2 != 0);

            core::grpc_client lb_cli(ccfg, &env);
            assert(lb_cli.connect_endpoints({{"127.0.0.1", port}, {"127.0.0.1", port2}}).is_ok());
            for (int i = 0; i < 4; ++i) {
                auto lr = lb_cli.call_unary("/echo.EchoService/Echo", {'o', 'k'});
                assert(lr.is_ok() && lr.value().status.ok());
            }
            assert(srv2_hits.load(std::memory_order_relaxed) == 2);

            // Failover: stop srv2 and verify lb_cli still succeeds via srv1
            assert(srv2.stop().is_ok());
            srv2.wait_for_stop();
            for (int i = 0; i < 2; ++i) {
                auto fr = lb_cli.call_unary("/echo.EchoService/Echo", {'f', 'o'});
                assert(fr.is_ok() && fr.value().status.ok());
            }
            assert(lb_cli.disconnect().is_ok());
        }

        // 2f. gRPC gzip compression negotiation E2E (Unary + Bidi streaming)
        {
            auto gz_cfg = ccfg;
            gz_cfg.compression = grpc::grpc_compression::gzip;
            core::grpc_client gz_cli(gz_cfg, &env);
            assert(gz_cli.connect("127.0.0.1", port).is_ok());

            std::string rep_payload;
            for (int i = 0; i < 32; ++i) {
                rep_payload += "compressed-grpc-payload-block;";
            }
            auto gz_u = gz_cli.call_unary(
                "/echo.EchoService/Echo",
                std::vector<std::uint8_t>(rep_payload.begin(), rep_payload.end()));
            assert(gz_u.is_ok() && gz_u.value().status.ok());
            assert(std::string(gz_u.value().payload.begin(), gz_u.value().payload.end()) ==
                   "grpc-reply:" + rep_payload);
            bool saw_gzip_hdr = false;
            for (const auto& [k, v] : gz_u.value().metadata) {
                if (http::iequals_ascii(k, "grpc-encoding") && v == "gzip") {
                    saw_gzip_hdr = true;
                }
            }
            assert(saw_gzip_hdr);

            auto gz_b = gz_cli.call_bidi_streaming(
                "/stream.Service/Upper",
                {std::vector<std::uint8_t>(rep_payload.begin(), rep_payload.end()),
                 std::vector<std::uint8_t>(rep_payload.begin(), rep_payload.end())});
            assert(gz_b.is_ok() && gz_b.value().status.ok() && gz_b.value().messages.size() == 2);
            assert(std::string(gz_b.value().messages[1].begin(), gz_b.value().messages[1].end()) ==
                   "echo:" + rep_payload);
            assert(gz_cli.disconnect().is_ok());
        }

        assert(gcli.disconnect().is_ok());
        assert(srv.stop().is_ok());
        srv.wait_for_stop();
    }

    // 3. OpenSSL 3.5+/4.x Native QUIC E2E (quic_facade + quic_session + messaging_quic_client)
    {
        facade::quic_facade::server_config qscfg{};
        qscfg.bind_address = "127.0.0.1";
        qscfg.security = transport_security::tls_strict(srv_pol);
        qscfg.max_early_data = 16384;
        std::mutex uni_mu;
        std::vector<std::string> uni_received;
        qscfg.on_unidirectional_data = [&](const std::string&, std::vector<std::uint8_t> data) {
            std::lock_guard<std::mutex> lk(uni_mu);
            uni_received.emplace_back(data.begin(), data.end());
        };
        auto qsrv = facade::quic_facade::create_server(qscfg, &env).value();
        std::atomic<bool> saw_quic_session{false};
        std::mutex qs_mu;
        std::shared_ptr<session::quic_session> first_qs;
        qsrv->set_connection_callback([&](std::shared_ptr<interfaces::i_session> sess) {
            auto qs = std::dynamic_pointer_cast<session::quic_session>(sess);
            if (qs != nullptr) {
                saw_quic_session.store(true, std::memory_order_release);
                std::lock_guard<std::mutex> lk(qs_mu);
                if (!first_qs) {
                    first_qs = qs;
                }
            }
            sess->set_receive_callback(
                [sess](const std::vector<std::uint8_t>& d) { (void)sess->send(d); });
        });
        assert(qsrv->start(0).is_ok());
        const std::uint16_t port = qsrv->bound_port();
        assert(port != 0);

        core::messaging_quic_client qcli("e2e_quic_cli", transport_security::tls_strict(cli_pol),
                                         &env);
        std::atomic<int> echo_hits{0};
        qcli.set_receive_callback([&](const std::vector<std::uint8_t>& d) {
            const std::string s(d.begin(), d.end());
            if (s == "openssl-native-quic-ok" || s == "post-key-update-ok") {
                echo_hits.fetch_add(1, std::memory_order_release);
            }
        });
        assert(qcli.start_client("127.0.0.1", port).is_ok());
        assert(wait_until([&]() { return qcli.is_connected(); }));
        const std::string qmsg = "openssl-native-quic-ok";
        assert(qcli.send_packet(std::vector<std::uint8_t>(qmsg.begin(), qmsg.end())).is_ok());
        assert(wait_until([&]() { return echo_hits.load(std::memory_order_acquire) >= 1; }));
        assert(saw_quic_session.load(std::memory_order_acquire));

        // 3a. RFC 9001 TLS 1.3 QUIC 1-RTT Key Phase Rotation + continued echo + RFC 9000
        // RESET_STREAM
        {
            std::shared_ptr<session::quic_session> qs_ref;
            {
                std::lock_guard<std::mutex> lk(qs_mu);
                qs_ref = first_qs;
            }
            assert(qs_ref != nullptr);
            assert(qs_ref->request_key_update().is_ok());
            assert(wait_until([&]() { return qs_ref->key_update_count() >= 1; }));
            const std::string qmsg2 = "post-key-update-ok";
            assert(qcli.send_packet(std::vector<std::uint8_t>(qmsg2.begin(), qmsg2.end())).is_ok());
            assert(wait_until([&]() { return echo_hits.load(std::memory_order_acquire) >= 2; }));
            assert(qs_ref->reset_stream(0x42).is_ok());
        }

        assert(qcli.stop_client().is_ok());

        // 3b. QUIC Multi-Stream (4 independent bidirectional streams over ONE QUIC connection)
        facade::quic_facade::client_config qmcfg{};
        qmcfg.host = "127.0.0.1";
        qmcfg.port = port;
        qmcfg.security = transport_security::tls_strict(cli_pol);
        qmcfg.timeout = 5000ms;
        std::vector<std::vector<std::uint8_t>> batch = {
            {'q', 's', '-', '0'},
            {'q', 's', '-', '1'},
            {'q', 's', '-', '2'},
            {'q', 's', '-', '3'},
        };
        auto mres = facade::quic_facade::exchange_multi_stream(qmcfg, batch, &env);
        assert(mres.is_ok() && mres.value() == batch);

        // 3c. QUIC Multi-Connection concurrent clients (3 simultaneous QUIC clients) + Session
        // Resumption
        {
            constexpr int k_qclients = 3;
            std::vector<std::shared_ptr<interfaces::i_protocol_client>> qclients;
            std::atomic<int> q_echoed{0};
            std::mutex ticket_mu;
            std::vector<std::uint8_t> saved_ticket;
            for (int i = 0; i < k_qclients; ++i) {
                facade::quic_facade::client_config c{};
                c.client_id = "q-multi-" + std::to_string(i);
                c.host = "127.0.0.1";
                c.port = port;
                c.security = transport_security::tls_strict(cli_pol);
                c.timeout = 5000ms;
                if (i == 0) {
                    c.on_session_ticket = [&](std::vector<std::uint8_t> der) {
                        std::lock_guard<std::mutex> lk(ticket_mu);
                        if (saved_ticket.empty())
                            saved_ticket = std::move(der);
                    };
                }
                auto cli = facade::quic_facade::create_client(c, &env).value();
                const std::string expected = "q-conn-" + std::to_string(i);
                cli->set_receive_callback([&, expected](const std::vector<std::uint8_t>& d) {
                    if (std::string(d.begin(), d.end()) == expected) {
                        q_echoed.fetch_add(1, std::memory_order_relaxed);
                    }
                });
                assert(cli->start("127.0.0.1", port).is_ok());
                qclients.push_back(std::move(cli));
            }
            assert(wait_until([&]() {
                for (const auto& c : qclients) {
                    if (!c->is_connected())
                        return false;
                }
                return qsrv->connection_count() >= k_qclients;
            }));
            for (int i = 0; i < k_qclients; ++i) {
                const std::string msg = "q-conn-" + std::to_string(i);
                assert(qclients[static_cast<std::size_t>(i)]
                           ->send(std::vector<std::uint8_t>(msg.begin(), msg.end()))
                           .is_ok());
            }
            assert(wait_until([&]() {
                if (q_echoed.load(std::memory_order_relaxed) != k_qclients)
                    return false;
                std::lock_guard<std::mutex> lk(ticket_mu);
                return !saved_ticket.empty();
            }));
            for (auto& c : qclients) {
                assert(c->stop().is_ok());
            }

            // Resume QUIC session using the captured TLS 1.3 NewSessionTicket + 0-RTT early data
            std::atomic<bool> resumed_ok{false};
            std::atomic<bool> early_status_called{false};
            std::atomic<bool> early_echo_ok{false};
            facade::quic_facade::client_config rcfg{};
            rcfg.client_id = "q-resume";
            rcfg.host = "127.0.0.1";
            rcfg.port = port;
            rcfg.security = transport_security::tls_strict(cli_pol);
            rcfg.timeout = 5000ms;
            {
                std::lock_guard<std::mutex> lk(ticket_mu);
                rcfg.resume_session_ticket = saved_ticket;
            }
            const std::string ed_msg = "quic-early-data-payload";
            rcfg.early_data.assign(ed_msg.begin(), ed_msg.end());
            rcfg.on_early_data_status = [&](bool) {
                early_status_called.store(true, std::memory_order_release);
            };
            rcfg.on_handshake_complete = [&](bool resumed) {
                resumed_ok.store(resumed, std::memory_order_release);
            };
            auto rcli = facade::quic_facade::create_client(rcfg, &env).value();
            rcli->set_receive_callback([&](const std::vector<std::uint8_t>& d) {
                if (std::string(d.begin(), d.end()) == ed_msg) {
                    early_echo_ok.store(true, std::memory_order_release);
                }
            });
            assert(rcli->start("127.0.0.1", port).is_ok());
            assert(wait_until([&]() {
                return rcli->is_connected() &&
                       early_status_called.load(std::memory_order_acquire) &&
                       early_echo_ok.load(std::memory_order_acquire);
            }));
            assert(resumed_ok.load(std::memory_order_acquire));
            assert(rcli->stop().is_ok());

            // 3d. QUIC Unidirectional Streams (RFC 9000 SSL_STREAM_FLAG_UNI)
            facade::quic_facade::client_config ucfg{};
            ucfg.client_id = "q-uni";
            ucfg.host = "127.0.0.1";
            ucfg.port = port;
            ucfg.security = transport_security::tls_strict(cli_pol);
            ucfg.timeout = 5000ms;
            std::vector<std::vector<std::uint8_t>> uni_msgs;
            for (int i = 0; i < 3; ++i) {
                const std::string m = "uni-msg-" + std::to_string(i);
                uni_msgs.emplace_back(m.begin(), m.end());
            }
            assert(facade::quic_facade::send_unidirectional(ucfg, uni_msgs, &env).is_ok());
            assert(wait_until([&]() {
                std::lock_guard<std::mutex> lk(uni_mu);
                return uni_received.size() >= 3;
            }));
        }

        assert(qsrv->stop().is_ok());
    }

    // 4. HTTP/3 over OpenSSL QUIC (ALPN "h3") E2E
    {
        core::http3_server::config h3scfg{};
        h3scfg.bind_address = "127.0.0.1";
        h3scfg.security = transport_security::tls_strict(srv_pol);
        core::http3_server h3srv(h3scfg, &env);
        h3srv.post("/h3/echo", [](const http::http_request& req) {
            auto r = http::http_response::ok("h3:" + req.body_string(), "text/plain");
            r.set_header("x-h3", "verified");
            if (auto tr = req.get_trailer("x-req-digest"); tr.has_value()) {
                r.set_trailer("x-resp-digest", "ack-" + *tr);
            }
            return r;
        });
        assert(h3srv.start(0).is_ok());
        const std::uint16_t port = h3srv.bound_port();
        assert(port != 0);

        facade::http3_facade::client_config h3ccfg{};
        h3ccfg.host = "127.0.0.1";
        h3ccfg.port = port;
        h3ccfg.security = transport_security::tls_strict(cli_pol);
        h3ccfg.timeout = 5000ms;

        http::http_request req{};
        req.method = "POST";
        req.target = "/h3/echo";
        req.set_body("hello-http3");

        auto resp = facade::http3_facade::send_request(h3ccfg, req, &env);
        assert(resp.is_ok());
        assert(resp.value().status_code == 200);
        assert(resp.value().body_string() == "h3:hello-http3");
        assert(resp.value().get_header("x-h3").value_or("") == "verified");

        // 4b. Persistent core::http3_client reusing a single QUIC connection + live QPACK
        // dynamic table compression + bidirectional HTTP/3 trailing HEADERS
        core::http3_client h3cli(h3ccfg, &env);
        assert(h3cli.connect("127.0.0.1", port).is_ok());
        assert(h3cli.is_connected());
        std::uint64_t tx_after_first = 0;
        std::uint64_t rx_after_first = 0;
        for (int i = 0; i < 4; ++i) {
            http::http_request treq{};
            treq.method = "POST";
            treq.target = "/h3/echo";
            treq.set_header("x-custom-h3-tenant", "alpha-corp");
            treq.set_body("persistent-h3-" + std::to_string(i));
            treq.set_trailer("x-req-digest", "sha256-fixed");
            auto r = h3cli.send(treq);
            assert(r.is_ok() && r.value().status_code == 200);
            assert(r.value().body_string() == "h3:persistent-h3-" + std::to_string(i));
            assert(r.value().get_header("x-h3").value_or("") == "verified");
            assert(r.value().get_trailer("x-resp-digest").value_or("") == "ack-sha256-fixed");
            if (i == 0) {
                tx_after_first = h3cli.qpack_tx_insert_count();
                rx_after_first = h3cli.qpack_rx_insert_count();
                assert(tx_after_first > 0);
                assert(rx_after_first > 0);
            }
        }
        // Subsequent identical custom headers/trailers reuse QPACK dynamic table without
        // re-inserting
        assert(h3cli.qpack_tx_insert_count() == tx_after_first);
        assert(h3cli.qpack_rx_insert_count() == rx_after_first);
        assert(h3srv.connection_count() == 1);
        assert(h3cli.disconnect().is_ok());

        assert(h3srv.stop().is_ok());
        h3srv.wait_for_stop();
    }

    // 5. DTLS 1.2+ with HMAC-SHA256 Cookie Exchange (ADR-025 J-4, REQ-TLS-37..38) E2E
    {
        facade::dtls_facade::server_config dscfg{};
        dscfg.bind_address = "127.0.0.1";
        dscfg.security = transport_security::tls_strict(srv_pol);
        dscfg.require_cookie_exchange = true;
        auto dsrv = facade::dtls_facade::create_server(dscfg, &env).value();
        dsrv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
            sess->set_receive_callback(
                [sess](const std::vector<std::uint8_t>& d) { (void)sess->send(d); });
        });
        assert(dsrv->start(0).is_ok());
        const std::uint16_t port = dsrv->bound_port();
        assert(port != 0);

        // 3 simultaneous DTLS clients verifying multi-peer concurrent demux + cookie exchange
        constexpr int k_dtls_clients = 3;
        std::vector<std::shared_ptr<interfaces::i_protocol_client>> dclients;
        std::atomic<int> echoed{0};
        for (int i = 0; i < k_dtls_clients; ++i) {
            facade::dtls_facade::client_config dccfg{};
            dccfg.client_id = "dtls-cli-" + std::to_string(i);
            dccfg.host = "127.0.0.1";
            dccfg.port = port;
            dccfg.security = transport_security::tls_strict(cli_pol);
            dccfg.timeout = 5000ms;
            auto dcli = facade::dtls_facade::create_client(dccfg, &env).value();
            const std::string expected = "dtls-peer-" + std::to_string(i);
            dcli->set_receive_callback([&, expected](const std::vector<std::uint8_t>& d) {
                if (std::string(d.begin(), d.end()) == expected) {
                    echoed.fetch_add(1, std::memory_order_relaxed);
                }
            });
            assert(dcli->start("127.0.0.1", port).is_ok());
            dclients.push_back(std::move(dcli));
        }
        assert(wait_until([&]() {
            for (const auto& c : dclients) {
                if (!c->is_connected())
                    return false;
            }
            return dsrv->connection_count() == k_dtls_clients;
        }));
        for (int i = 0; i < k_dtls_clients; ++i) {
            const std::string dmsg = "dtls-peer-" + std::to_string(i);
            assert(dclients[static_cast<std::size_t>(i)]
                       ->send(std::vector<std::uint8_t>(dmsg.begin(), dmsg.end()))
                       .is_ok());
        }
        assert(
            wait_until([&]() { return echoed.load(std::memory_order_relaxed) == k_dtls_clients; }));

        for (auto& c : dclients) {
            assert(c->stop().is_ok());
        }
        assert(dsrv->stop().is_ok());
    }

    // 7. HTTP/2 & HTTP/3 RFC 9110 gzip compression E2E
    {
        std::string large_payload;
        for (int i = 0; i < 100; ++i) {
            large_payload +=
                "kcenon-h2-h3-gzip-e2e-payload-record-" + std::to_string(i % 10) + "\n";
        }

        // 7a. HTTP/2 gzip
        {
            facade::http2_facade::server_config h2scfg{};
            h2scfg.bind_address = "127.0.0.1";
            h2scfg.security = transport_security::tls_strict(srv_pol);
            h2scfg.enable_gzip_compression = true;
            h2scfg.gzip_min_bytes = 64;
            core::http2_server h2srv(h2scfg, &env);
            h2srv.get("/gz", [large_payload](const http2::h2_request&) {
                http2::h2_response r{};
                r.resp = http::http_response::ok(large_payload, "text/plain");
                return r;
            });
            assert(h2srv.start(0).is_ok());
            const std::uint16_t port = h2srv.bound_port();

            facade::http2_facade::client_config h2ccfg{};
            h2ccfg.host = "127.0.0.1";
            h2ccfg.port = port;
            h2ccfg.security = transport_security::tls_strict(cli_pol);
            h2ccfg.enable_gzip = true;

            core::http2_client h2cli(h2ccfg, &env);
            assert(h2cli.connect("127.0.0.1", port).is_ok());
            auto resp = h2cli.get("/gz");
            assert(resp.is_ok());
            assert(resp.value().resp.status_code == 200);
            auto ce = resp.value().resp.get_header("content-encoding");
            assert(ce.has_value() && *ce == "gzip");
            assert(resp.value().resp.body_string() == large_payload);
            assert(h2cli.disconnect().is_ok());
            assert(h2srv.stop().is_ok());
        }

        // 7b. HTTP/3 gzip
        {
            facade::http3_facade::server_config h3scfg{};
            h3scfg.bind_address = "127.0.0.1";
            h3scfg.security = transport_security::tls_strict(srv_pol);
            h3scfg.enable_gzip_compression = true;
            h3scfg.gzip_min_bytes = 64;
            core::http3_server h3srv(h3scfg, &env);
            h3srv.get("/gz3", [large_payload](const http::http_request&) {
                return http::http_response::ok(large_payload, "text/plain");
            });
            assert(h3srv.start(0).is_ok());
            const std::uint16_t port = h3srv.bound_port();

            facade::http3_facade::client_config h3ccfg{};
            h3ccfg.host = "127.0.0.1";
            h3ccfg.port = port;
            h3ccfg.security = transport_security::tls_strict(cli_pol);
            h3ccfg.enable_gzip = true;

            core::http3_client h3cli(h3ccfg, &env);
            assert(h3cli.connect("127.0.0.1", port).is_ok());
            auto resp = h3cli.get("/gz3");
            assert(resp.is_ok());
            assert(resp.value().status_code == 200);
            auto ce = resp.value().get_header("content-encoding");
            assert(ce.has_value() && *ce == "gzip");
            assert(resp.value().body_string() == large_payload);
            assert(h3cli.disconnect().is_ok());
            assert(h3srv.stop().is_ok());
        }
        // 8a. gRPC reflection describe_service_methods + pick_first & health-aware LB
        {
            facade::grpc_facade::server_config gscfg{};
            gscfg.bind_address = "127.0.0.1";
            gscfg.security = transport_security::tls_strict(srv_pol);

            core::grpc_server srv_a(gscfg, &env);
            core::grpc_server srv_b(gscfg, &env);
            srv_a.register_unary("/demo.Calc/Add", [](const grpc::grpc_request&) {
                grpc::grpc_response r{};
                r.payload = {'A'};
                return r;
            });
            srv_a.register_unary("/demo.Calc/Mul", [](const grpc::grpc_request&) {
                grpc::grpc_response r{};
                r.payload = {'A'};
                return r;
            });
            srv_b.register_unary("/demo.Calc/Add", [](const grpc::grpc_request&) {
                grpc::grpc_response r{};
                r.payload = {'B'};
                return r;
            });
            srv_b.register_unary("/demo.Calc/Mul", [](const grpc::grpc_request&) {
                grpc::grpc_response r{};
                r.payload = {'B'};
                return r;
            });
            srv_a.enable_health_service();
            srv_b.enable_health_service();
            srv_a.set_service_health("", grpc::grpc_health_status::not_serving);
            srv_b.set_service_health("", grpc::grpc_health_status::serving);
            srv_a.enable_reflection_service();
            srv_b.enable_reflection_service();
            assert(srv_a.start(0).is_ok());
            assert(srv_b.start(0).is_ok());

            facade::grpc_facade::client_config gccfg{};
            gccfg.security = transport_security::tls_strict(cli_pol);
            gccfg.lb_policy = grpc::grpc_lb_policy::pick_first;
            core::grpc_client gcli(gccfg, &env);
            assert(gcli.connect_endpoints(
                           {{"127.0.0.1", srv_a.bound_port()}, {"127.0.0.1", srv_b.bound_port()}})
                       .is_ok());

            auto methods = gcli.describe_service_methods("demo.Calc");
            assert(methods.is_ok());
            assert(methods.value().size() == 2);
            assert(methods.value()[0] == "Add" && methods.value()[1] == "Mul");

            // Refresh health: srv_a is NOT_SERVING, srv_b is SERVING -> healthy_count == 1
            assert(gcli.refresh_endpoint_health("") == 1);
            for (int i = 0; i < 4; ++i) {
                auto r = gcli.call_unary("/demo.Calc/Add", {});
                assert(r.is_ok() && r.value().status.ok());
                assert(r.value().payload.size() == 1 && r.value().payload[0] == 'B');
            }
            assert(gcli.disconnect().is_ok());
            assert(srv_a.stop().is_ok());
            assert(srv_b.stop().is_ok());
        }

        // 8b. HTTP/3 Extended CONNECT (RFC 9220 connect-udp & webtransport) + RFC 9218 priority
        {
            facade::http3_facade::server_config h3scfg{};
            h3scfg.bind_address = "127.0.0.1";
            h3scfg.security = transport_security::tls_strict(srv_pol);
            core::http3_server h3srv(h3scfg, &env);
            h3srv.connect_protocol(
                "connect-udp", "/.well-known/masque/udp/192.0.2.6/443/",
                [](const http::http_request& req) {
                    assert(req.method == "CONNECT");
                    assert(req.protocol == "connect-udp");
                    auto r = http::http_response::ok("udp-tunnel:" + req.body_string());
                    r.set_header("capsule-protocol", "?1");
                    return r;
                });
            h3srv.connect_protocol("webtransport", "/wt", [](const http::http_request& req) {
                assert(req.method == "CONNECT");
                assert(req.protocol == "webtransport");
                return http::http_response::ok("wt-ok:" + req.body_string());
            });
            assert(h3srv.start(0).is_ok());
            const std::uint16_t port = h3srv.bound_port();

            facade::http3_facade::client_config h3ccfg{};
            h3ccfg.host = "127.0.0.1";
            h3ccfg.port = port;
            h3ccfg.security = transport_security::tls_strict(cli_pol);
            core::http3_client h3cli(h3ccfg, &env);
            assert(h3cli.connect("127.0.0.1", port).is_ok());

            std::vector<std::uint8_t> dgram{'p', 'i', 'n', 'g'};
            auto udp_resp = h3cli.extended_connect(
                "connect-udp", "/.well-known/masque/udp/192.0.2.6/443/", dgram,
                {{"priority", http::format_http_priority({0, true})}});
            assert(udp_resp.is_ok() && udp_resp.value().status_code == 200);
            assert(udp_resp.value().body_string() == "udp-tunnel:ping");
            assert(udp_resp.value().get_header("capsule-protocol").value_or("") == "?1");

            auto wt_resp = h3cli.extended_connect("webtransport", "/wt", {'h', 'i'});
            assert(wt_resp.is_ok() && wt_resp.value().status_code == 200);
            assert(wt_resp.value().body_string() == "wt-ok:hi");

            assert(h3cli.disconnect().is_ok());
            assert(h3srv.stop().is_ok());
        }
    }
}
#endif

static void test_rfc9218_priority_and_extended_connect_sans_io() {
    // 1. RFC 9218 Priority Structured Field parser & formatter
    {
        auto p0 = http::parse_http_priority("u=0, i");
        assert(p0.urgency == 0 && p0.incremental);
        assert(http::format_http_priority(p0) == "u=0, i");

        auto p1 = http::parse_http_priority("u=7, i=?0, unknown=42");
        assert(p1.urgency == 7 && !p1.incremental);
        assert(http::format_http_priority(p1) == "u=7");

        auto pdef = http::parse_http_priority("");
        assert(pdef.urgency == 3 && !pdef.incremental);
    }

    // 2. HTTP/2 SETTINGS (0x08/0x09), PRIORITY_UPDATE, RFC 9218 scheduling, & Extended CONNECT
    {
        http2::h2_limits lim{};
        lim.initial_window_size = 131072;
        http2_internal::h2_connection cli(http2_internal::h2_role::client, lim);
        http2_internal::h2_connection srv(http2_internal::h2_role::server, lim);

        std::vector<http2::h2_request> rx_reqs;
        std::vector<std::uint32_t> rx_resp_order;
        srv.set_request_callback([&](const http2::h2_request& r) { rx_reqs.push_back(r); });
        cli.set_response_callback(
            [&](const http2::h2_response& r) { rx_resp_order.push_back(r.stream_id); });

        cli.start();
        srv.start();
        assert(srv.feed(cli.take_outbound()).is_ok());
        assert(cli.feed(srv.take_outbound()).is_ok());
        assert(srv.feed(cli.take_outbound()).is_ok());
        assert(cli.peer_connect_protocol_enabled());
        assert(srv.peer_connect_protocol_enabled());
        assert(cli.peer_no_rfc7540_priorities());

        // Extended CONNECT (:protocol = websocket)
        http::http_request ext_req{};
        ext_req.method = "CONNECT";
        ext_req.protocol = "websocket";
        ext_req.target = "/chat";
        auto ext_sid = cli.submit_request(ext_req, "localhost");
        assert(ext_sid.is_ok());
        assert(srv.feed(cli.take_outbound()).is_ok());
        assert(rx_reqs.size() == 1);
        assert(rx_reqs[0].req.method == "CONNECT");
        assert(rx_reqs[0].req.protocol == "websocket");
        assert(rx_reqs[0].req.target == "/chat");

        // RFC 9218 Priority scheduling: stream low_sid (u=7) vs high_sid (u=0)
        http::http_request r_low{};
        r_low.method = "GET";
        r_low.target = "/low";
        r_low.set_header("priority", "u=7");
        auto low_sid = cli.submit_request(r_low, "localhost");
        assert(low_sid.is_ok());

        http::http_request r_high{};
        r_high.method = "GET";
        r_high.target = "/high";
        auto high_sid = cli.submit_request(r_high, "localhost");
        assert(high_sid.is_ok());
        // Reprioritize high_sid via PRIORITY_UPDATE frame to u=0
        cli.submit_priority_update(high_sid.value(), http::http_priority{0, false});

        assert(srv.feed(cli.take_outbound()).is_ok());
        assert(srv.stream_priority(low_sid.value()).urgency == 7);
        assert(srv.stream_priority(high_sid.value()).urgency == 0);

        // Exhaust connection window (65535) with low_sid (70KB), then queue high_sid (16KB).
        // When connection WINDOW_UPDATE arrives, both streams have open stream windows, so the
        // RFC 9218 scheduler MUST transmit high_sid (u=0) to completion before low_sid (u=7).
        http2::h2_response resp_low{};
        resp_low.resp = http::http_response::ok(std::string(70000, 'L'));
        http2::h2_response resp_high{};
        resp_high.resp = http::http_response::ok(std::string(16000, 'H'));
        assert(srv.submit_response(low_sid.value(), resp_low).is_ok());
        assert(srv.submit_response(high_sid.value(), resp_high).is_ok());
        assert(srv.conn_send_window() == 0);

        // Pump frames back and forth until both complete
        for (int i = 0; i < 6; ++i) {
            auto s2c = srv.take_outbound();
            if (!s2c.empty())
                assert(cli.feed(s2c).is_ok());
            auto c2s = cli.take_outbound();
            if (!c2s.empty())
                assert(srv.feed(c2s).is_ok());
        }
        assert(rx_resp_order.size() == 2);
        assert(rx_resp_order[0] == high_sid.value());
        assert(rx_resp_order[1] == low_sid.value());
    }

    // 3. HTTP/3 PRIORITY_UPDATE frame codec
    {
        auto frame = http3::encode_h3_priority_update(4, http::http_priority{1, true});
        std::size_t pos = 0;
        std::uint64_t ftype = 0;
        std::uint64_t flen = 0;
        assert(http3::decode_varint(frame, pos, ftype));
        assert(http3::decode_varint(frame, pos, flen));
        assert(ftype == static_cast<std::uint64_t>(http3::h3_frame_type::priority_update));
        std::uint64_t sid = 0;
        http::http_priority prio{};
        assert(http3::decode_h3_priority_update(
            std::span<const std::uint8_t>(frame.data() + pos, static_cast<std::size_t>(flen)), sid,
            prio));
        assert(sid == 4 && prio.urgency == 1 && prio.incremental);
    }
}

static std::vector<std::uint8_t> make_h2_frame(std::uint8_t type, std::uint8_t flags,
                                               std::uint32_t sid,
                                               std::vector<std::uint8_t> payload) {
    const std::uint32_t len = static_cast<std::uint32_t>(payload.size());
    std::vector<std::uint8_t> out(9 + payload.size());
    out[0] = static_cast<std::uint8_t>((len >> 16) & 0xFFU);
    out[1] = static_cast<std::uint8_t>((len >> 8) & 0xFFU);
    out[2] = static_cast<std::uint8_t>(len & 0xFFU);
    out[3] = type;
    out[4] = flags;
    out[5] = static_cast<std::uint8_t>((sid >> 24) & 0x7FU);
    out[6] = static_cast<std::uint8_t>((sid >> 16) & 0xFFU);
    out[7] = static_cast<std::uint8_t>((sid >> 8) & 0xFFU);
    out[8] = static_cast<std::uint8_t>(sid & 0xFFU);
    if (!payload.empty()) {
        std::memcpy(out.data() + 9, payload.data(), payload.size());
    }
    return out;
}

static void test_h2_and_protocol_error_paths() {
    // 1. h2_connection role & GOAWAY guards + PING ACK + stream priority + CONTINUATION fragmentation
    {
        http2_internal::h2_connection srv(http2_internal::h2_role::server);
        assert(srv.submit_request(http::http_request{}, "localhost").error().code ==
               static_cast<int>(error_code::invalid_state));

        http2_internal::h2_connection cli(http2_internal::h2_role::client);
        assert(cli.submit_response(1, http2::h2_response{}).error().code ==
               static_cast<int>(error_code::invalid_state));

        cli.start();
        srv.start();
        assert(srv.feed(cli.take_outbound()).is_ok());
        assert(cli.feed(srv.take_outbound()).is_ok());
        assert(srv.feed(cli.take_outbound()).is_ok());
        (void)cli.take_outbound();
        (void)srv.take_outbound();

        // PING -> PING ACK roundtrip
        std::uint64_t got_pong = 0;
        cli.set_ping_ack_callback([&](std::uint64_t v) { got_pong = v; });
        cli.send_ping(0x1122334455667788ULL);
        assert(srv.feed(cli.take_outbound()).is_ok());
        assert(cli.feed(srv.take_outbound()).is_ok());
        assert(got_pong == 0x1122334455667788ULL);

        // Priority update on unknown/stream-0 + lookup
        cli.submit_priority_update(0, http::http_priority{1, true});
        cli.submit_priority_update(99, http::http_priority{2, true});
        assert(cli.stream_priority(99).urgency == 2);
        assert(cli.stream_priority(999).urgency == 3);

        // Oversized headers (>16KiB) exercise HEADERS + CONTINUATION encode & decode
        std::vector<http2::h2_request> rx_big;
        srv.set_request_callback([&](const http2::h2_request& r) { rx_big.push_back(r); });
        http::http_request big_hdr_req{};
        big_hdr_req.method = "GET";
        big_hdr_req.target = "/big-hdrs";
        for (int i = 0; i < 60; ++i) {
            big_hdr_req.headers.emplace_back("x-pad-" + std::to_string(i), std::string(320, 'v'));
        }
        assert(cli.submit_request(big_hdr_req, "localhost").is_ok());
        assert(srv.feed(cli.take_outbound()).is_ok());
        assert(rx_big.size() == 1 && rx_big[0].req.target == "/big-hdrs");

        // RFC 9218 incremental streams round-robin scheduler
        http::http_request inc_a{};
        inc_a.method = "GET";
        inc_a.target = "/inc-a";
        inc_a.set_header("priority", "u=1, i");
        http::http_request inc_b{};
        inc_b.method = "GET";
        inc_b.target = "/inc-b";
        inc_b.set_header("priority", "u=1, i");
        auto sa = cli.submit_request(inc_a, "localhost");
        auto sb = cli.submit_request(inc_b, "localhost");
        assert(sa.is_ok() && sb.is_ok());
        assert(srv.feed(cli.take_outbound()).is_ok());

        http2::h2_response r_inc{};
        r_inc.resp = http::http_response::ok(std::string(40000, 'A'));
        assert(srv.submit_response(sa.value(), r_inc).is_ok());
        assert(srv.submit_response(sb.value(), r_inc).is_ok());
        for (int i = 0; i < 4; ++i) {
            auto s2c = srv.take_outbound();
            if (!s2c.empty())
                assert(cli.feed(s2c).is_ok());
            auto c2s = cli.take_outbound();
            if (!c2s.empty())
                assert(srv.feed(c2s).is_ok());
        }

        // GOAWAY stops further submit_request
        cli.send_goaway(http2::h2_error_code::no_error);
        cli.send_goaway(http2::h2_error_code::no_error);  // idempotent
        assert(cli.submit_request(http::http_request{}, "localhost").error().code ==
               static_cast<int>(error_code::connection_closed));
    }

    // 2. h2_connection wire protocol violation branches
    auto make_started_srv = []() {
        auto s = std::make_unique<http2_internal::h2_connection>(http2_internal::h2_role::server);
        s->start();
        const char preface[] = "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n";
        assert(s->feed(std::span<const std::uint8_t>(
                           reinterpret_cast<const std::uint8_t*>(preface), 24))
                   .is_ok());
        (void)s->take_outbound();
        return s;
    };
    {
        http2_internal::h2_connection s(http2_internal::h2_role::server);
        const char bad_preface[] = "GET / HTTP/1.1\r\nHost: x\r\n\r\n";
        assert(s.feed(std::span<const std::uint8_t>(
                          reinterpret_cast<const std::uint8_t*>(bad_preface), 24))
                   .is_err());
    }
    {
        auto s = make_started_srv();
        assert(s->feed(make_h2_frame(0x04, 0x00, 1, {})).is_err());        // SETTINGS sid != 0
        assert(make_started_srv()->feed(make_h2_frame(0x04, 0x01, 0, {1})).is_err());  // ACK len!=0
        assert(make_started_srv()->feed(make_h2_frame(0x04, 0x00, 0, {1, 2, 3})).is_err());
        assert(make_started_srv()
                   ->feed(make_h2_frame(0x04, 0x00, 0, {0, 4, 0x80, 0, 0, 0}))
                   .is_err());  // INITIAL_WINDOW_SIZE overflow
        assert(make_started_srv()
                   ->feed(make_h2_frame(0x04, 0x00, 0, {0, 5, 0, 0, 0, 1}))
                   .is_err());  // MAX_FRAME_SIZE < 16384
        assert(make_started_srv()
                   ->feed(make_h2_frame(0x04, 0x00, 0, {0, 8, 0, 0, 0, 2}))
                   .is_err());  // CONNECT_PROTOCOL > 1
        assert(make_started_srv()
                   ->feed(make_h2_frame(0x04, 0x00, 0, {0, 9, 0, 0, 0, 2}))
                   .is_err());  // NO_RFC7540_PRIORITIES > 1
        assert(make_started_srv()
                   ->feed(make_h2_frame(0x06, 0x00, 1, {0, 0, 0, 0, 0, 0, 0, 0}))
                   .is_err());  // PING sid != 0
        assert(make_started_srv()->feed(make_h2_frame(0x08, 0x00, 0, {1, 2})).is_err());
        assert(make_started_srv()
                   ->feed(make_h2_frame(0x08, 0x00, 0, {0, 0, 0, 0}))
                   .is_err());  // zero WINDOW_UPDATE
        assert(make_started_srv()
                   ->feed(make_h2_frame(0x08, 0x00, 0, {0x7F, 0xFF, 0xFF, 0xFF}))
                   .is_err());  // conn WINDOW_UPDATE overflow
        assert(make_started_srv()->feed(make_h2_frame(0x03, 0x00, 1, {0, 0})).is_err());
        assert(make_started_srv()->feed(make_h2_frame(0x01, 0x04, 0, {})).is_err());  // HEADERS s0
        assert(make_started_srv()->feed(make_h2_frame(0x00, 0x00, 0, {})).is_err());  // DATA s0
        assert(make_started_srv()->feed(make_h2_frame(0x09, 0x04, 1, {})).is_err());  // unexp CONT
        assert(make_started_srv()
                   ->feed(make_h2_frame(0x10, 0x00, 0, {0, 0, 0, 0}))
                   .is_err());  // PRIORITY_UPDATE s0

        // Unterminated HEADERS followed by non-CONTINUATION fails
        auto s_cont = make_started_srv();
        assert(s_cont->feed(make_h2_frame(0x01, 0x00, 1, {0x82})).is_ok());
        assert(s_cont->feed(make_h2_frame(0x06, 0x00, 0, {0, 0, 0, 0, 0, 0, 0, 0})).is_err());

        // Oversized frame header fails
        std::vector<std::uint8_t> huge_hdr = {0x01, 0x00, 0x00, 0x00, 0x00, 0, 0, 0, 1};
        assert(make_started_srv()->feed(huge_hdr).is_err());
    }

    // 3. Public HTTP/2, gRPC, HTTP/3 validation contracts (both TLS and No-TLS builds)
    {
        facade::http2_facade::client_config bad_h2{};
        assert(facade::http2_facade::send_request(bad_h2, http::http_request{}).error().code ==
               static_cast<int>(error_code::invalid_argument));

        core::http2_server::config h2s_bad{};
        h2s_bad.security = transport_security::plaintext();
        core::http2_server h2s(h2s_bad);
        assert(h2s.start(0).error().code == static_cast<int>(error_code::tls_policy_rejected));
        assert(!h2s.is_running() && h2s.bound_port() == 0 && h2s.connection_count() == 0);
        assert(h2s.stop().is_ok());
        h2s.wait_for_stop();
        assert(h2s.try_wait_for_stop(1ms));

        core::http2_client h2c(bad_h2);
        assert(h2c.connect("", 443).error().code == static_cast<int>(error_code::invalid_argument));
        assert(h2c.get("/x").error().code == static_cast<int>(error_code::not_connected));
        assert(h2c.ping(10ms).error().code == static_cast<int>(error_code::not_connected));

        facade::grpc_facade::client_config g_empty{};
        assert(facade::grpc_facade::call_unary(g_empty, "/s/m", {}).error().code ==
               static_cast<int>(error_code::invalid_argument));
        g_empty.host = "127.0.0.1";
        g_empty.port = 443;
        g_empty.security = transport_security::plaintext();
        assert(facade::grpc_facade::call_unary(g_empty, "/s/m", {}).error().code ==
               static_cast<int>(error_code::tls_policy_rejected));

        core::grpc_server::config gs_bad{};
        gs_bad.security = transport_security::plaintext();
        core::grpc_server gs(gs_bad);
        assert(gs.start(0).error().code == static_cast<int>(error_code::tls_policy_rejected));

        facade::http3_facade::client_config h3_bad{};
        assert(facade::http3_facade::send_request(h3_bad, http::http_request{}).error().code ==
               static_cast<int>(error_code::invalid_argument));
        h3_bad.host = "127.0.0.1";
        h3_bad.port = 443;
        h3_bad.security = transport_security::plaintext();
        assert(facade::http3_facade::send_request(h3_bad, http::http_request{}).is_err());

        core::http3_client h3c(h3_bad);
        assert(h3c.get("/x").error().code == static_cast<int>(error_code::not_connected));
    }
}

#if !defined(KCENON_NETWORK_NO_TLS)
static void test_tls_protocol_error_paths() {
    auto certs = generate_localhost_cert();
    execution_env env(execution_env_options{1, 2, 64});

    tls_policy_config srv_pol{};
    srv_pol.cert_chain_path = certs.cert_path;
    srv_pol.private_key_path = certs.key_path;
    srv_pol.profile = tls_profile::messaging_tls13;

    // 1. DTLS validation & handshake failure paths
    {
        facade::dtls_facade::server_config p_s{};
        p_s.security = transport_security::plaintext();
        assert(facade::dtls_facade::create_server(p_s).error().code ==
               static_cast<int>(error_code::tls_policy_rejected));

        facade::dtls_facade::client_config p_c{};
        p_c.security = transport_security::plaintext();
        assert(facade::dtls_facade::create_client(p_c).error().code ==
               static_cast<int>(error_code::tls_policy_rejected));

        // Missing server certs
        facade::dtls_facade::server_config no_cert{};
        no_cert.security = transport_security::tls_strict();
        auto ds = facade::dtls_facade::create_server(no_cert, &env).value();
        assert(ds->bound_endpoint().error().code == static_cast<int>(error_code::server_not_started));
        assert(ds->start(0).error().code == static_cast<int>(error_code::tls_policy_rejected));

        // DTLS client invalid args & missing CA bundle
        facade::dtls_facade::client_config dcfg{};
        dcfg.security = transport_security::tls_strict();
        auto dc = facade::dtls_facade::create_client(dcfg, &env).value();
        assert(dc->start("", 4433).error().code == static_cast<int>(error_code::invalid_argument));
        assert(dc->send({'x'}).error().code == static_cast<int>(error_code::connection_closed));

        tls_policy_config bad_ca{};
        bad_ca.ca_bundle_path = "/nonexistent/kcenon_dtls_ca.pem";
        facade::dtls_facade::client_config bad_ca_cfg{};
        bad_ca_cfg.security = transport_security::tls_strict(bad_ca);
        auto dc_bad = facade::dtls_facade::create_client(bad_ca_cfg, &env).value();
        assert(dc_bad->start("127.0.0.1", 4433).error().code ==
               static_cast<int>(error_code::tls_policy_rejected));

        // DTLS handshake failure against strict client without server's CA
        facade::dtls_facade::server_config good_s{};
        good_s.bind_address = "127.0.0.1";
        good_s.security = transport_security::tls_strict(srv_pol);
        auto live_srv = facade::dtls_facade::create_server(good_s, &env).value();
        assert(live_srv->start(0).is_ok());
        assert(live_srv->bound_endpoint().is_ok());

        facade::dtls_facade::client_config strict_no_ca{};
        strict_no_ca.host = "127.0.0.1";
        strict_no_ca.port = live_srv->bound_port();
        strict_no_ca.security = transport_security::tls_strict();
        strict_no_ca.timeout = 1000ms;
        auto bad_cli = facade::dtls_facade::create_client(strict_no_ca, &env).value();
        std::atomic<bool> saw_err{false};
        bad_cli->set_error_callback([&](const error_info&) {
            saw_err.store(true, std::memory_order_release);
        });
        assert(bad_cli->start("127.0.0.1", live_srv->bound_port()).is_ok());
        assert(wait_until([&]() { return saw_err.load(std::memory_order_acquire); }, 3000ms));
        assert(!bad_cli->is_connected());
        assert(bad_cli->stop().is_ok());
        assert(live_srv->stop().is_ok());
    }

    // 2. QUIC validation, SSLKEYLOGFILE, SNI/ALPN mismatch & untrusted cert paths
    {
        facade::quic_facade::server_config qp{};
        qp.security = transport_security::plaintext();
        assert(facade::quic_facade::create_server(qp).error().code ==
               static_cast<int>(error_code::tls_policy_rejected));

        facade::quic_facade::client_config qcp{};
        qcp.host = "127.0.0.1";
        qcp.port = 443;
        qcp.security = transport_security::plaintext();
        assert(facade::quic_facade::create_client(qcp).error().code ==
               static_cast<int>(error_code::tls_policy_rejected));
        assert(facade::quic_facade::exchange_multi_stream(qcp, {{'x'}}).error().code ==
               static_cast<int>(error_code::tls_policy_rejected));
        assert(facade::quic_facade::send_unidirectional(qcp, {}).is_ok());
        qcp.host.clear();
        assert(facade::quic_facade::exchange_multi_stream(qcp, {}).error().code ==
               static_cast<int>(error_code::invalid_argument));
        assert(facade::quic_facade::send_unidirectional(qcp, {{'x'}}).error().code ==
               static_cast<int>(error_code::invalid_argument));

        // Missing QUIC certs
        facade::quic_facade::server_config qno{};
        qno.security = transport_security::tls_strict();
        auto qs_bad = facade::quic_facade::create_server(qno, &env).value();
        assert(qs_bad->bound_endpoint().error().code == static_cast<int>(error_code::server_not_started));
        assert(qs_bad->start(0).error().code == static_cast<int>(error_code::tls_policy_rejected));

    #if !defined(_WIN32)
        ::setenv("SSLKEYLOGFILE", "/tmp/kcenon_quic_keylog.txt", 1);
        assert(qs_bad->start(0).error().code == static_cast<int>(error_code::tls_policy_rejected));
        ::unsetenv("SSLKEYLOGFILE");
    #endif

        // Live QUIC server with custom ALPN; client rejects untrusted CA / SNI mismatch
        tls_policy_config alpn_srv = srv_pol;
        alpn_srv.alpn_protocols = {"kcenon-quic-v1"};
        facade::quic_facade::server_config qs_cfg{};
        qs_cfg.bind_address = "127.0.0.1";
        qs_cfg.security = transport_security::tls_strict(alpn_srv);
        auto qsrv = facade::quic_facade::create_server(qs_cfg, &env).value();
        assert(qsrv->start(0).is_ok());
        const auto qport = qsrv->bound_port();
        assert(qsrv->bound_endpoint().is_ok());

        // Client empty host / port 0 / disconnected send
        facade::quic_facade::client_config qempty{};
        qempty.security = transport_security::tls_strict();
        auto qc = facade::quic_facade::create_client(qempty, &env).value();
        assert(qc->start("", qport).error().code == static_cast<int>(error_code::invalid_argument));
        assert(qc->send({'x'}).error().code == static_cast<int>(error_code::connection_closed));

        // Wrong SNI fails verification
        tls_policy_config wrong_sni{};
        wrong_sni.ca_bundle_path = certs.cert_path;
        wrong_sni.server_name = "wrong.invalid.local";
        wrong_sni.alpn_protocols = {"kcenon-quic-v1"};
        wrong_sni.profile = tls_profile::messaging_tls13;
        facade::quic_facade::client_config qbad_c{};
        qbad_c.host = "127.0.0.1";
        qbad_c.port = qport;
        qbad_c.security = transport_security::tls_strict(wrong_sni);
        qbad_c.timeout = 1000ms;
        auto qcli = facade::quic_facade::create_client(qbad_c, &env).value();
        std::atomic<bool> q_err{false};
        qcli->set_error_callback([&](const error_info&) { q_err.store(true, std::memory_order_release); });
        assert(qcli->start("127.0.0.1", qport).is_ok());
        assert(wait_until([&]() { return q_err.load(std::memory_order_acquire); }, 3000ms));
        assert(qcli->stop().is_ok());
        assert(qsrv->stop().is_ok());
    }

    // 3. HTTP/3 server missing cert & 404 route coverage
    {
        core::http3_server::config h3_missing{};
        h3_missing.security = transport_security::tls_strict();
        core::http3_server s_missing(h3_missing, &env);
        assert(s_missing.start(0).error().code == static_cast<int>(error_code::tls_policy_rejected));

        core::http3_server::config h3_ok{};
        h3_ok.bind_address = "127.0.0.1";
        h3_ok.security = transport_security::tls_strict(srv_pol);
        core::http3_server h3s(h3_ok, &env);
        assert(h3s.start(0).is_ok());
        const auto p3 = h3s.bound_port();

        tls_policy_config cp{};
        cp.ca_bundle_path = certs.cert_path;
        cp.server_name = "localhost";
        facade::http3_facade::client_config ccfg{};
        ccfg.host = "127.0.0.1";
        ccfg.port = p3;
        ccfg.security = transport_security::tls_strict(cp);
        ccfg.timeout = 3000ms;
        http::http_request nf{};
        nf.method = "GET";
        nf.target = "/not-found";
        auto r404 = facade::http3_facade::send_request(ccfg, nf, &env);
        assert(r404.is_ok() && r404.value().status_code == 404);
        assert(h3s.stop().is_ok());
        h3s.wait_for_stop();
    }
}
#endif

}  // namespace

int main() {
    test_http2_sans_io_and_dos_defenses();
    test_rfc9218_priority_and_extended_connect_sans_io();
    test_h2_and_protocol_error_paths();
#if defined(KCENON_NETWORK_NO_TLS)
    test_notls_rejections();
    std::cout << "[PASS] test_protocols_v2 (No-TLS): HTTP/2+gRPC+HTTP/3 sans-I/O & No-TLS QUIC "
                 "guard passed\n";
#else
    test_http2_grpc_quic_http3_e2e();
    test_tls_protocol_error_paths();
    std::cout << "[PASS] test_protocols_v2 (TLS 1.3): HTTP/2, gRPC, OpenSSL QUIC, and HTTP/3 E2E "
                 "passed\n";
#endif
    return 0;
}
