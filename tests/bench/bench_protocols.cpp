// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Modern Protocol Codec Benchmark Harness (HTTP/2 HPACK+Connection, HTTP/3 QPACK, gRPC Framing)

#include <kcenon/network/grpc/grpc_types.h>
#include <kcenon/network/http3/http3_types.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include "http2/h2_connection.h"
#include "http2/hpack.h"

using namespace kcenon::network;
using hrc = std::chrono::steady_clock;

static double seconds_since(hrc::time_point t0) {
    return std::chrono::duration<double>(hrc::now() - t0).count();
}

static inline void bench_require(bool ok, const char* expr) {
    if (!ok) [[unlikely]] {
        std::fprintf(stderr, "benchmark check failed: %s\n", expr);
        std::abort();
    }
}

int main(int argc, char** argv) {
    bool json_mode = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--json") {
            json_mode = true;
        }
    }

    // 1. HTTP/2 HPACK encode + decode throughput (K header-blocks/s)
    double hpack_kops = 0.0;
    double hpack_ns = 0.0;
    {
        http2_internal::hpack_codec enc;
        http2_internal::hpack_codec dec;
        const std::vector<std::pair<std::string, std::string>> headers = {
            {":method", "POST"},
            {":scheme", "https"},
            {":path", "/api/v2/telemetry/ingest"},
            {":authority", "ingest.kcenon.internal:8443"},
            {"content-type", "application/grpc"},
            {"x-tenant-id", "alpha-corp-001"},
            {"x-trace-id", "4bf92f3577b34da6a3ce929d0e0e4736"},
        };
        constexpr int N = 50000;
        auto t0 = hrc::now();
        for (int i = 0; i < N; ++i) {
            auto block = enc.encode(headers);
            auto decoded = dec.decode(block);
            bench_require(decoded.is_ok() && decoded.value().size() == headers.size(),
                          "hpack decode");
        }
        const double sec = seconds_since(t0);
        hpack_kops = (static_cast<double>(N) / sec) / 1e3;
        hpack_ns = (sec * 1e9) / static_cast<double>(N);
    }

    // 2. HTTP/2 sans-I/O client->server 4KB request+response round-trip throughput (MB/s)
    double h2_conn_mbps = 0.0;
    double h2_conn_ns = 0.0;
    {
        http2_internal::h2_connection cli(http2_internal::h2_role::client);
        http2_internal::h2_connection srv(http2_internal::h2_role::server);
        std::size_t resp_count = 0;
        srv.set_request_callback([&](const http2::h2_request& req) {
            http2::h2_response r{};
            r.resp = http::http_response::ok(req.req.body_string(), "application/octet-stream");
            bench_require(srv.submit_response(req.stream_id, r).is_ok(), "h2 submit_response");
        });
        cli.set_response_callback([&](const http2::h2_response&) { ++resp_count; });
        cli.start();
        srv.start();
        bench_require(srv.feed(cli.take_outbound()).is_ok(), "h2 handshake srv.feed 1");
        bench_require(cli.feed(srv.take_outbound()).is_ok(), "h2 handshake cli.feed 1");
        bench_require(srv.feed(cli.take_outbound()).is_ok(), "h2 handshake srv.feed 2");
        bench_require(cli.feed(srv.take_outbound()).is_ok(), "h2 handshake cli.feed 2");

        http::http_request req{};
        req.method = "POST";
        req.target = "/bench";
        req.set_body(std::string(4096, 'A'));

        constexpr int N = 5000;
        auto t0 = hrc::now();
        for (int i = 0; i < N; ++i) {
            bench_require(cli.submit_request(req, "localhost").is_ok(), "h2 submit_request");
            bench_require(srv.feed(cli.take_outbound()).is_ok(), "h2 srv.feed");
            bench_require(cli.feed(srv.take_outbound()).is_ok(), "h2 cli.feed");
        }
        const double sec = seconds_since(t0);
        bench_require(resp_count == N, "h2 resp_count == N");
        h2_conn_mbps = (static_cast<double>(N) * 4096.0 * 2.0 / (1024.0 * 1024.0)) / sec;
        h2_conn_ns = (sec * 1e9) / static_cast<double>(N);
    }

    // 3. HTTP/3 QPACK dynamic table encode + decode throughput (K header-blocks/s)
    double qpack_kops = 0.0;
    double qpack_ns = 0.0;
    {
        http3::qpack_dynamic_table enc(4096);
        http3::qpack_dynamic_table dec(4096);
        const std::vector<std::pair<std::string, std::string>> headers = {
            {":method", "POST"},
            {":scheme", "https"},
            {":path", "/h3/echo"},
            {":authority", "localhost"},
            {"content-type", "application/json"},
            {"x-custom-tenant", "alpha-corp"},
        };
        constexpr int N = 50000;
        auto t0 = hrc::now();
        for (int i = 0; i < N; ++i) {
            std::vector<std::uint8_t> enc_stream;
            auto field_section = enc.encode_field_section(headers, enc_stream);
            if (!enc_stream.empty()) {
                bench_require(dec.apply_encoder_stream(enc_stream).is_ok(),
                              "qpack apply_encoder_stream");
            }
            auto decoded = dec.decode_field_section(field_section);
            bench_require(decoded.is_ok() && decoded.value().size() == headers.size(),
                          "qpack decode_field_section");
        }
        const double sec = seconds_since(t0);
        qpack_kops = (static_cast<double>(N) / sec) / 1e3;
        qpack_ns = (sec * 1e9) / static_cast<double>(N);
    }

    // 4. gRPC 5-byte length-prefixed frame encode + decode throughput (MB/s)
    double grpc_mbps = 0.0;
    double grpc_ns = 0.0;
    {
        const std::vector<std::uint8_t> payload(4096, 0x33);
        constexpr int N = 50000;
        auto t0 = hrc::now();
        for (int i = 0; i < N; ++i) {
            auto wire = grpc::encode_grpc_frame(payload);
            bench_require(wire.is_ok(), "encode_grpc_frame");
            auto decoded = grpc::decode_grpc_frame(wire.value());
            bench_require(decoded.is_ok() && decoded.value().size() == payload.size(),
                          "decode_grpc_frame");
        }
        const double sec = seconds_since(t0);
        grpc_mbps = (static_cast<double>(N) * 4096.0 / (1024.0 * 1024.0)) / sec;
        grpc_ns = (sec * 1e9) / static_cast<double>(N);
    }

    // 5. gRPC RFC 1952 gzip compressed 4KB frame encode + decode throughput (MB/s)
    double grpc_gzip_mbps = 0.0;
    double grpc_gzip_ns = 0.0;
    {
        std::string text;
        text.reserve(4096);
        while (text.size() < 4096) {
            text += "{\"service\":\"telemetry\",\"status\":\"ok\",\"region\":\"ap-northeast-2\"},";
        }
        text.resize(4096);
        const std::vector<std::uint8_t> payload(text.begin(), text.end());
        constexpr int N = 2000;
        auto t0 = hrc::now();
        for (int i = 0; i < N; ++i) {
            auto wire = grpc::encode_grpc_frame(payload, 4 * 1024 * 1024, true);
            bench_require(wire.is_ok() && wire.value().size() < payload.size() / 4,
                          "encode_grpc_frame gzip");
            auto decoded = grpc::decode_grpc_frame(wire.value(), 4 * 1024 * 1024,
                                                   grpc::grpc_compression::gzip);
            bench_require(decoded.is_ok() && decoded.value().size() == payload.size(),
                          "decode_grpc_frame gzip");
        }
        const double sec = seconds_since(t0);
        grpc_gzip_mbps = (static_cast<double>(N) * 4096.0 / (1024.0 * 1024.0)) / sec;
        grpc_gzip_ns = (sec * 1e9) / static_cast<double>(N);
    }

    // 6. RFC 1951 raw DEFLATE / INFLATE 4KB round-trip (used by WebSocket permessage-deflate)
    double raw_deflate_mbps = 0.0;
    double raw_deflate_ns = 0.0;
    {
        std::string text;
        text.reserve(4096);
        while (text.size() < 4096) {
            text += "{\"event\":\"tick\",\"symbol\":\"KCENON\",\"bid\":100.25,\"ask\":100.30},";
        }
        text.resize(4096);
        const std::vector<std::uint8_t> payload(text.begin(), text.end());
        constexpr int N = 2000;
        auto t0 = hrc::now();
        for (int i = 0; i < N; ++i) {
            auto comp = grpc::deflate_raw(payload);
            bench_require(comp.size() < payload.size() / 4, "deflate_raw");
            auto dec = grpc::inflate_raw(comp, 4 * 1024 * 1024, true);
            bench_require(dec.is_ok() && dec.value().size() == payload.size(), "inflate_raw");
        }
        const double sec = seconds_since(t0);
        raw_deflate_mbps = (static_cast<double>(N) * 4096.0 / (1024.0 * 1024.0)) / sec;
        raw_deflate_ns = (sec * 1e9) / static_cast<double>(N);
    }

    if (json_mode) {
        std::cout << std::fixed << std::setprecision(3) << "{\n"
                  << "  \"benchmarks\": [\n"
                  << "    {\"name\": \"BM_H2HpackRoundtrip\", \"real_time\": " << hpack_ns
                  << ", \"time_unit\": \"ns\", \"items_per_second\": " << (hpack_kops * 1e3)
                  << "},\n"
                  << "    {\"name\": \"BM_H2Conn4KDuplex\", \"real_time\": " << h2_conn_ns
                  << ", \"time_unit\": \"ns\", \"bytes_per_second\": "
                  << (h2_conn_mbps * 1024.0 * 1024.0) << "},\n"
                  << "    {\"name\": \"BM_H3QpackRoundtrip\", \"real_time\": " << qpack_ns
                  << ", \"time_unit\": \"ns\", \"items_per_second\": " << (qpack_kops * 1e3)
                  << "},\n"
                  << "    {\"name\": \"BM_GrpcFrame4KCodec\", \"real_time\": " << grpc_ns
                  << ", \"time_unit\": \"ns\", \"bytes_per_second\": "
                  << (grpc_mbps * 1024.0 * 1024.0) << "},\n"
                  << "    {\"name\": \"BM_GrpcGzip4KCodec\", \"real_time\": " << grpc_gzip_ns
                  << ", \"time_unit\": \"ns\", \"bytes_per_second\": "
                  << (grpc_gzip_mbps * 1024.0 * 1024.0) << "},\n"
                  << "    {\"name\": \"BM_WsDeflate4KCodec\", \"real_time\": " << raw_deflate_ns
                  << ", \"time_unit\": \"ns\", \"bytes_per_second\": "
                  << (raw_deflate_mbps * 1024.0 * 1024.0) << "}\n"
                  << "  ]\n"
                  << "}\n";
    } else {
        std::cout << std::fixed << std::setprecision(2);
        std::cout << "[BENCH] h2_hpack_roundtrip  : " << hpack_kops << " K header-blocks/s\n";
        std::cout << "[BENCH] h2_conn_4k_duplex   : " << h2_conn_mbps << " MB/s\n";
        std::cout << "[BENCH] h3_qpack_roundtrip  : " << qpack_kops << " K header-blocks/s\n";
        std::cout << "[BENCH] grpc_frame_4k_codec : " << grpc_mbps << " MB/s\n";
        std::cout << "[BENCH] grpc_gzip_4k_codec  : " << grpc_gzip_mbps << " MB/s\n";
        std::cout << "[BENCH] ws_deflate_4k_codec : " << raw_deflate_mbps << " MB/s\n";
    }
    return 0;
}
