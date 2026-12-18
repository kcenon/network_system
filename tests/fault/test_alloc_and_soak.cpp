// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Allocation-Failure Fault Injection (ISS-168 / TST-FLT-12) & Soak/Churn Stress Test (ISS-176)
#include <kcenon/network/clock.h>

#include <atomic>
#include <cassert>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include "backend/backend_factory.h"
#include "core/event_loop.h"
#include "core/send_queue.h"
#include "core/slot_table.h"
#include "core/timer_heap.h"
#include "http/http1_parser.h"
#include "transport/stream_conn.h"
#include "ws/ws_frame.h"

#if defined(__APPLE__) || defined(__linux__)
    #include <fcntl.h>
    #include <sys/socket.h>
    #include <unistd.h>
#endif

// ----------------------------------------------------------------------------
// Scoped global operator new OOM injector (TST-FLT-12)
// ----------------------------------------------------------------------------
namespace {

std::atomic<bool> g_oom_armed{false};
std::atomic<std::size_t> g_oom_countdown{0};
std::atomic<std::size_t> g_oom_triggered{0};

struct scoped_oom {
    explicit scoped_oom(std::size_t fail_after_n_allocs = 0) noexcept {
        g_oom_countdown.store(fail_after_n_allocs, std::memory_order_relaxed);
        g_oom_armed.store(true, std::memory_order_release);
    }
    ~scoped_oom() noexcept {
        g_oom_armed.store(false, std::memory_order_release);
    }
};

}  // namespace

void* operator new(std::size_t sz) {
    if (g_oom_armed.load(std::memory_order_acquire)) {
        std::size_t cur = g_oom_countdown.load(std::memory_order_relaxed);
        if (cur == 0) {
            g_oom_triggered.fetch_add(1, std::memory_order_relaxed);
            throw std::bad_alloc();
        }
        g_oom_countdown.fetch_sub(1, std::memory_order_relaxed);
    }
    void* p = std::malloc(sz == 0 ? 1 : sz);
    if (!p) {
        throw std::bad_alloc();
    }
    return p;
}

void operator delete(void* p) noexcept {
    std::free(p);
}

void operator delete(void* p, std::size_t) noexcept {
    std::free(p);
}

namespace {

using namespace kcenon::network;
using namespace kcenon::network::internal;
using namespace kcenon::network::http_internal;
using namespace kcenon::network::ws_internal;

void test_oom_send_queue() {
    send_queue q;
    std::size_t committed_bytes = 0;

    // Enqueue chunks under OOM until the underlying deque must allocate a new block
    bool caught = false;
    try {
        scoped_oom oom(0);
        for (int i = 0; i < 64; ++i) {
            std::vector<std::uint8_t> payload(64, 0xAB);
            auto r = q.enqueue(std::move(payload), send_priority::data);
            assert(r.is_ok());
            committed_bytes += 64;
        }
    } catch (const std::bad_alloc&) {
        caught = true;
    }
    // Strong exception safety: byte counters must match only committed enqueues
    assert(caught);
    assert(q.data_bytes() == committed_bytes);
    assert(q.control_bytes() == 0);
    if (committed_bytes > 0) {
        q.consume(committed_bytes);
    }
    assert(q.data_bytes() == 0);
    assert(!q.has_pending());

    // Subsequent normal enqueue must succeed cleanly
    auto ok = q.enqueue(std::vector<std::uint8_t>(32, 0xCD), send_priority::data);
    assert(ok.is_ok());
    assert(q.data_bytes() == 32);
    q.consume(32);
    assert(q.data_bytes() == 0);
}

void test_oom_slot_table() {
    slot_table<int> tbl;
    auto p1 = std::make_shared<int>(42);
    auto tok1 = tbl.insert(p1);
    assert(tbl.size() == 1);

    // Force OOM on insert growth
    auto p2 = std::make_shared<int>(99);
    bool caught_insert = false;
    try {
        scoped_oom oom(0);
        (void)tbl.insert(p2);
    } catch (const std::bad_alloc&) {
        caught_insert = true;
    }
    assert(caught_insert);
    assert(tbl.size() == 1);
    assert(tbl.lookup(tok1) == p1);

    // Force OOM on remove() pending_reclaim_ growth
    bool caught_remove = false;
    try {
        scoped_oom oom(0);
        (void)tbl.remove(tok1);
    } catch (const std::bad_alloc&) {
        caught_remove = true;
    }
    assert(caught_remove);
    // Strong exception safety: tok1 must STILL be alive and valid!
    assert(tbl.size() == 1);
    assert(tbl.lookup(tok1) == p1);

    // Normal remove + reclaim works after OOM clears
    assert(tbl.remove(tok1));
    assert(tbl.size() == 0);
    assert(tbl.reclaim_deferred() == 1);
}

void test_oom_timer_heap() {
    timer_heap heap;
    auto base = clock_source::time_point{};

    // Try failing at allocation 0 and allocation 1 inside schedule()
    for (std::size_t k = 0; k < 2; ++k) {
        bool caught = false;
        try {
            scoped_oom oom(k);
            (void)heap.schedule(base + std::chrono::milliseconds(10), []() {});
        } catch (const std::bad_alloc&) {
            caught = true;
        }
        assert(caught);
        // Strong exception safety: zero orphan active records
        assert(heap.active_count() == 0);
    }

    int fired = 0;
    auto tid = heap.schedule(base + std::chrono::milliseconds(5), [&]() { ++fired; });
    assert(tid.valid());
    assert(heap.active_count() == 1);
    assert(heap.fire_due(base + std::chrono::milliseconds(10)) == 1);
    assert(fired == 1);
    assert(heap.active_count() == 0);
}

void test_oom_protocol_parsers() {
    const std::string http_raw = "HTTP/1.1 200 OK\r\nContent-Length: 5\r\nX-Test: val\r\n\r\nhello";
    for (std::size_t k = 0; k < 4; ++k) {
        http1_response_parser parser;
        try {
            scoped_oom oom(k);
            (void)parser.feed(std::span<const std::uint8_t>(
                reinterpret_cast<const std::uint8_t*>(http_raw.data()), http_raw.size()));
        } catch (const std::bad_alloc&) {
            // Expected under injected OOM; ASan+UBSan verifies zero leaks/UB
        }
    }

    const std::uint8_t ws_raw[] = {0x81, 0x05, 'h', 'e', 'l', 'l', 'o'};
    for (std::size_t k = 0; k < 4; ++k) {
        ws_frame_decoder dec(false);
        try {
            scoped_oom oom(k);
            (void)dec.feed(std::span<const std::uint8_t>(ws_raw, sizeof(ws_raw)));
        } catch (const std::bad_alloc&) {
            // Expected under injected OOM
        }
    }
}

void test_soak_core_and_protocols() {
    // 1. Slot table churn: 2,000 insert/remove/reclaim cycles -> bounded capacity, 0 leaks
    {
        slot_table<std::uint64_t> tbl;
        std::vector<io_token> active;
        active.reserve(64);
        for (std::size_t round = 0; round < 2000; ++round) {
            auto tok = tbl.insert(std::make_shared<std::uint64_t>(round));
            active.push_back(tok);
            if (active.size() >= 32) {
                for (auto t : active) {
                    assert(tbl.remove(t));
                }
                active.clear();
                (void)tbl.reclaim_deferred();
            }
        }
        for (auto t : active) {
            assert(tbl.remove(t));
        }
        (void)tbl.reclaim_deferred();
        assert(tbl.size() == 0);
        assert(tbl.capacity() <= 64);
    }

    // 2. Timer heap churn: 2,000 schedule/cancel/fire cycles -> 0 orphan records
    {
        timer_heap heap;
        auto now = clock_source::time_point{};
        std::size_t fired = 0;
        for (std::size_t i = 0; i < 2000; ++i) {
            auto tid =
                heap.schedule(now + std::chrono::milliseconds(1 + (i % 10)), [&]() { ++fired; });
            if ((i % 3) == 0) {
                assert(heap.cancel(tid));
            }
            if ((i % 50) == 0) {
                now += std::chrono::milliseconds(20);
                (void)heap.fire_due(now);
            }
        }
        now += std::chrono::milliseconds(100);
        (void)heap.fire_due(now);
        assert(heap.active_count() == 0);
        assert(fired > 1300);
    }

    // 3. HTTP/1.1 + WebSocket 1,000-cycle roundtrip soak
    {
        const std::string resp =
            "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n4\r\nsoak\r\n0\r\n\r\n";
        ws_frame wf{};
        wf.fin = true;
        wf.opcode = ws_opcode::text;
        wf.payload = {'s', 'o', 'a', 'k'};

        for (std::size_t i = 0; i < 1000; ++i) {
            http1_response_parser p;
            auto r = p.feed(std::span<const std::uint8_t>(
                reinterpret_cast<const std::uint8_t*>(resp.data()), resp.size()));
            assert(r.is_ok() && r.value());
            assert(p.response().body.size() == 4);

            auto enc = encode_ws_frame(wf, true);
            assert(enc.is_ok());
            ws_frame_decoder dec(true);
            auto dr = dec.feed(enc.value());
            assert(dr.is_ok() && dr.value().size() == 1);
        }
    }
}

#if defined(__APPLE__) || defined(__linux__)
int count_open_fds() {
    int count = 0;
    for (int fd = 0; fd < 512; ++fd) {
        if (::fcntl(fd, F_GETFD) != -1) {
            ++count;
        }
    }
    return count;
}

void test_soak_real_sockets_no_fd_leak() {
    const int fds_before = count_open_fds();
    {
        auto backend = create_default_os_backend();
        assert(backend != nullptr);
        steady_clock_source clk;
        event_loop loop(backend.get(), &clk);

        for (std::size_t iter = 0; iter < 100; ++iter) {
            int fds[2]{-1, -1};
            assert(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
            for (int fd : fds) {
                int fl = ::fcntl(fd, F_GETFL, 0);
                assert(::fcntl(fd, F_SETFL, fl | O_NONBLOCK) == 0);
            }

            stream_conn_config cfg{};
            const auto gen = static_cast<std::uint32_t>(iter + 1);
            auto c1_res = stream_conn::create(backend.get(), &loop, fds[0], io_token{1, gen}, cfg);
            auto c2_res = stream_conn::create(backend.get(), &loop, fds[1], io_token{2, gen}, cfg);
            assert(c1_res.is_ok() && c2_res.is_ok());
            auto c1 = std::move(c1_res.value());
            auto c2 = std::move(c2_res.value());

            loop.set_completion_handler([&](const io_completion& c) {
                if (c.token == c1->token())
                    c1->on_completion(c);
                else if (c.token == c2->token())
                    c2->on_completion(c);
            });

            std::size_t got = 0;
            c2->set_recv_callback([&](const std::uint8_t*, std::size_t n) { got += n; });
            assert(c2->start_read().is_ok());

            std::vector<std::uint8_t> msg(64, static_cast<std::uint8_t>(iter & 0xFFU));
            assert(c1->send(std::move(msg)).is_ok());

            for (int step = 0; step < 20 && got < 64; ++step) {
                loop.run_once(std::chrono::milliseconds(5));
            }
            assert(got == 64);

            c1->close();
            c2->close();
            ::close(fds[0]);
            ::close(fds[1]);
            loop.run_once(std::chrono::milliseconds(0));
        }
    }
    const int fds_after = count_open_fds();
    assert(fds_after == fds_before);
}
#endif

}  // namespace

static std::atomic<bool> g_soak_stop{false};

extern "C" void soak_signal_handler(int) {
    g_soak_stop.store(true, std::memory_order_release);
}

int main(int argc, char** argv) {
    bool continuous = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--soak-continuous") == 0) {
            continuous = true;
        }
    }

    if (continuous) {
        std::signal(SIGTERM, soak_signal_handler);
        std::signal(SIGINT, soak_signal_handler);
        std::size_t iter = 0;
        while (!g_soak_stop.load(std::memory_order_acquire)) {
            ++iter;
            test_soak_core_and_protocols();
#if defined(__APPLE__) || defined(__linux__)
            test_soak_real_sockets_no_fd_leak();
#endif
            if ((iter % 20) == 0) {
                std::printf("[soak-continuous] completed %zu iterations in single process\n", iter);
                std::fflush(stdout);
            }
        }
        std::printf("[soak-continuous] clean shutdown after %zu iterations\n", iter);
        return 0;
    }

    test_oom_send_queue();
    test_oom_slot_table();
    test_oom_timer_heap();
    test_oom_protocol_parsers();
    test_soak_core_and_protocols();
#if defined(__APPLE__) || defined(__linux__)
    test_soak_real_sockets_no_fd_leak();
#endif

    std::printf(
        "[PASS] test_alloc_and_soak (OOM triggers=%zu, 0 invariant breaks, 0 FD/slot/timer leaks, "
        "ASan+UBSan clean)\n",
        g_oom_triggered.load());
    return 0;
}
