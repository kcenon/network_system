// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Runtime & Protocol Performance Benchmark Harness (ISS-099 / WBS-5.23 / REQ-PER-01)
// Measures core throughput and latency for the 0% regression gate (confirmed 2026-12-07).

#include <fcntl.h>
#include <kcenon/network/clock.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "backend/backend_factory.h"
#include "core/event_loop.h"
#include "core/slot_table.h"
#include "core/timer_heap.h"
#include "http/http1_parser.h"
#include "transport/stream_conn.h"
#include "ws/ws_frame.h"

using namespace kcenon::network;
using namespace kcenon::network::internal;
using namespace kcenon::network::http_internal;
using namespace kcenon::network::ws_internal;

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

    // 1. slot_table alloc/lookup/release throughput
    double slot_mops = 0.0;
    double slot_ns_per_op = 0.0;
    {
        constexpr int N = 200000;
        slot_table<int> tbl;
        auto val = std::make_shared<int>(42);
        auto t0 = hrc::now();
        for (int i = 0; i < N; ++i) {
            auto tok = tbl.insert(val);
            auto p = tbl.lookup(tok);
            bench_require(p != nullptr && *p == 42, "slot_table lookup");
            bench_require(tbl.remove(tok), "slot_table remove");
            (void)tbl.reclaim_deferred();
        }
        double sec = seconds_since(t0);
        slot_mops = (static_cast<double>(N) / sec) / 1e6;
        slot_ns_per_op = (sec * 1e9) / static_cast<double>(N);
    }

    // 2. timer_heap schedule + fire throughput
    double timer_mops = 0.0;
    double timer_ns_per_op = 0.0;
    {
        constexpr int N = 100000;
        timer_heap heap;
        std::size_t fired = 0;
        const auto base = clock_source::time_point{};
        auto t0 = hrc::now();
        for (int i = 0; i < N; ++i) {
            (void)heap.schedule(base + std::chrono::microseconds(i), [&]() { ++fired; });
        }
        (void)heap.fire_due(base + std::chrono::seconds(10));
        double sec = seconds_since(t0);
        bench_require(fired == N, "timer_heap fired == N");
        timer_mops = (static_cast<double>(N) / sec) / 1e6;
        timer_ns_per_op = (sec * 1e9) / static_cast<double>(N);
    }

    // 3. HTTP/1.1 response parser throughput (MB/s)
    double http_mbps = 0.0;
    double http_ns_per_op = 0.0;
    {
        const std::string body(1024, 'x');
        const std::string raw =
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: application/octet-stream\r\n"
            "Content-Length: 1024\r\n\r\n" +
            body;
        std::span<const std::uint8_t> sp(reinterpret_cast<const std::uint8_t*>(raw.data()),
                                         raw.size());
        constexpr int N = 20000;
        auto t0 = hrc::now();
        for (int i = 0; i < N; ++i) {
            http1_response_parser p;
            auto r = p.feed(sp);
            bench_require(r.is_ok() && r.value(), "http1_response_parser::feed");
        }
        double sec = seconds_since(t0);
        http_mbps =
            (static_cast<double>(N) * static_cast<double>(raw.size()) / (1024.0 * 1024.0)) / sec;
        http_ns_per_op = (sec * 1e9) / static_cast<double>(N);
    }

    // 4. WebSocket RFC 6455 masked encode + decode throughput (MB/s)
    double ws_mbps = 0.0;
    double ws_ns_per_op = 0.0;
    {
        ws_frame f{true, ws_opcode::binary, true, std::vector<std::uint8_t>(1024, 0x5A)};
        constexpr int N = 20000;
        auto t0 = hrc::now();
        for (int i = 0; i < N; ++i) {
            auto enc = encode_ws_frame(f, true);
            bench_require(enc.is_ok(), "encode_ws_frame");
            ws_frame_decoder dec(true);
            auto dec_r = dec.feed(enc.value());
            bench_require(dec_r.is_ok() && dec_r.value().size() == 1, "ws_frame_decoder::feed");
        }
        double sec = seconds_since(t0);
        ws_mbps = (static_cast<double>(N) * 1024.0 / (1024.0 * 1024.0)) / sec;
        ws_ns_per_op = (sec * 1e9) / static_cast<double>(N);
    }

    // 5. event_loop + OS backend (kqueue) ping-pong round-trip latency p50/p99 (us)
    double rtt_p50_us = 0.0;
    double rtt_p99_us = 0.0;
    {
        auto be = create_default_os_backend();
        steady_clock_source clk;
        event_loop loop(be.get(), &clk);

        int sv[2]{-1, -1};
        bench_require(::socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0, "socketpair");
        for (int fd : sv) {
            int fl = ::fcntl(fd, F_GETFL, 0);
            bench_require(fl >= 0 && ::fcntl(fd, F_SETFL, fl | O_NONBLOCK) == 0,
                          "fcntl O_NONBLOCK");
        }

        auto c1 = stream_conn::create(be.get(), &loop, sv[0], io_token{1, 1}).value();
        auto c2 = stream_conn::create(be.get(), &loop, sv[1], io_token{2, 1}).value();

        loop.set_completion_handler([&](const io_completion& c) {
            if (c.token == c1->token())
                c1->on_completion(c);
            else if (c.token == c2->token())
                c2->on_completion(c);
        });

        bool got = false;
        c2->set_recv_callback([&](const std::uint8_t*, std::size_t) { got = true; });
        bench_require(c2->start_read().is_ok(), "c2->start_read");

        constexpr int ITERS = 2000;
        std::vector<double> samples;
        samples.reserve(ITERS);
        for (int i = 0; i < ITERS; ++i) {
            got = false;
            auto t0 = hrc::now();
            bench_require(c1->send(std::vector<std::uint8_t>(64, 0x42)).is_ok(), "c1->send");
            while (!got) {
                loop.run_once(std::chrono::milliseconds(5));
            }
            samples.push_back(std::chrono::duration<double, std::micro>(hrc::now() - t0).count());
        }
        std::sort(samples.begin(), samples.end());
        rtt_p50_us = samples[ITERS / 2];
        rtt_p99_us = samples[static_cast<std::size_t>(ITERS * 0.99)];

        c1->close();
        c2->close();
        ::close(sv[0]);
        ::close(sv[1]);
    }

    if (json_mode) {
        std::cout << std::fixed << std::setprecision(3) << "{\n"
                  << "  \"context\": {\"backend\": \"" << default_os_backend_name() << "\"},\n"
                  << "  \"benchmarks\": [\n"
                  << "    {\"name\": \"BM_SlotTableAllocLookupRelease\", \"real_time\": "
                  << slot_ns_per_op << ", \"time_unit\": \"ns\", \"items_per_second\": "
                  << (slot_mops * 1e6) << "},\n"
                  << "    {\"name\": \"BM_TimerHeapScheduleFire\", \"real_time\": "
                  << timer_ns_per_op << ", \"time_unit\": \"ns\", \"items_per_second\": "
                  << (timer_mops * 1e6) << "},\n"
                  << "    {\"name\": \"BM_Http1Parse1KB\", \"real_time\": " << http_ns_per_op
                  << ", \"time_unit\": \"ns\", \"bytes_per_second\": "
                  << (http_mbps * 1024.0 * 1024.0) << "},\n"
                  << "    {\"name\": \"BM_WebSocketMaskedCodec1KB\", \"real_time\": "
                  << ws_ns_per_op << ", \"time_unit\": \"ns\", \"bytes_per_second\": "
                  << (ws_mbps * 1024.0 * 1024.0) << "},\n"
                  << "    {\"name\": \"BM_OsLoopOneWayP50\", \"real_time\": " << rtt_p50_us
                  << ", \"time_unit\": \"us\"},\n"
                  << "    {\"name\": \"BM_OsLoopOneWayP99\", \"real_time\": " << rtt_p99_us
                  << ", \"time_unit\": \"us\"}\n"
                  << "  ]\n"
                  << "}\n";
    } else {
        std::cout << std::fixed << std::setprecision(2) << "{\n"
                  << "  \"backend\": \"" << default_os_backend_name() << "\",\n"
                  << "  \"slot_table_mops\": " << slot_mops << ",\n"
                  << "  \"timer_heap_mops\": " << timer_mops << ",\n"
                  << "  \"http1_parse_mbps\": " << http_mbps << ",\n"
                  << "  \"ws_frame_mbps\": " << ws_mbps << ",\n"
                  << "  \"os_loop_oneway_p50_us\": " << rtt_p50_us << ",\n"
                  << "  \"os_loop_oneway_p99_us\": " << rtt_p99_us << "\n"
                  << "}\n";
    }
    return 0;
}
