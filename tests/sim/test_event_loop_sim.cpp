// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Simulation & Lifecycle tests for event_loop, resolver, and execution_env
// Covers: TST-SIM-06, TST-SIM-10, TST-SIM-13, TST-SIM-14, TST-SIM-18, TST-LIFE-01..04

#include <kcenon/network/execution_env.h>
#include <kcenon/network/resolver.h>

#include <atomic>
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "core/event_loop.h"
#include "fake_clock.h"
#include "sim_backend.h"

using namespace kcenon::network;
using namespace kcenon::network::internal;
using namespace std::chrono_literals;

static void test_event_loop_five_phases_and_exception_boundary() {
    test_support::fake_clock clk(0ms);
    test_support::sim_backend sim(777);
    event_loop loop(&sim, &clk);

    std::vector<std::string> trace;
    bool caught_exception = false;
    loop.set_exception_handler([&](std::exception_ptr ep) {
        try {
            if (ep)
                std::rethrow_exception(ep);
        } catch (const std::runtime_error&) {
            caught_exception = true;
        }
    });

    (void)loop.schedule_timer(10ms, [&]() { trace.push_back("timer"); });
    loop.post([&]() {
        trace.push_back("posted");
        loop.defer([&]() { trace.push_back("deferred"); });
    });

    auto [a, b] = sim.create_connected_pair();
    assert(sim.attach(a, io_token{1, 1}).is_ok());
    const char msg[] = "hi";
    io_op tx{io_token{1, 1}, io_op_kind::send, a, const_cast<char*>(msg), 2};
    assert(sim.submit(&tx).is_ok());

    loop.set_completion_handler([&](const io_completion&) {
        assert(loop.is_on_loop_thread());
        assert(event_loop::in_callback());
        trace.push_back("completion");
        throw std::runtime_error("user callback boom");  // REQ-API-32 boundary
    });

    clk.advance(10ms);
    assert(loop.run_once(0ms));

    assert(caught_exception);
    assert((trace == std::vector<std::string>{"timer", "posted", "completion", "deferred"}));
}

static void test_nonblocking_stop_inside_callback() {
    test_support::fake_clock clk(0ms);
    test_support::sim_backend sim(888);
    event_loop loop(&sim, &clk);

    int after_stop_callbacks = 0;
    loop.post([&]() {
        loop.dispatch_callback([&]() {
            assert(event_loop::in_callback());
            // Calling request_stop() inside callback MUST NOT deadlock (ADR-003, TST-SIM-13)
            loop.request_stop();
        });
        // Subsequent callback after gate closes must not execute (REQ-RT-10, TST-SIM-14)
        if (loop.dispatch_callback([&]() { ++after_stop_callbacks; })) {
            ++after_stop_callbacks;
        }
    });

    assert(loop.run_once(0ms));
    assert(loop.stop_requested());
    assert(after_stop_callbacks == 0);
}

struct mock_resolver final : resolver {
    std::vector<resolve_callback_t> pending;
    void_result resolve(std::string, std::uint16_t, resolve_callback_t cb) override {
        pending.push_back(std::move(cb));
        return kcenon::network::ok();
    }
    void complete_one() {
        auto cb = std::move(pending.back());
        pending.pop_back();
        cb(result<std::vector<resolved_endpoint>>::ok(
            {resolved_endpoint{"127.0.0.1", 8080, false}}));
    }
};

static void test_bounded_resolver() {
    mock_resolver mock;
    bounded_resolver br(&mock, 2);

    int completed = 0;
    assert(br.resolve("a.local", 80, [&](auto r) {
                 assert(r.is_ok());
                 ++completed;
             }).is_ok());
    assert(br.resolve("b.local", 80, [&](auto r) {
                 assert(r.is_ok());
                 ++completed;
             }).is_ok());
    assert(br.in_flight() == 2);

    // 3rd concurrent request rejected immediately (ADR-006 section 6, TST-SIM-18)
    auto r3 = br.resolve("c.local", 80, [&](auto) {});
    assert(r3.is_err() && r3.error().code == error_code::resource_exhausted);

    mock.complete_one();
    assert(br.in_flight() == 1);
    assert(completed == 1);
    assert(br.resolve("c.local", 80, [&](auto r) {
                 assert(r.is_ok());
                 ++completed;
             }).is_ok());
    mock.complete_one();
    mock.complete_one();
    assert(br.in_flight() == 0 && completed == 3);
}

static void test_execution_env_lifecycle() {
    env_handle dangling_handle;
    std::atomic<int> work_done{0};

    {
        execution_env env;
        dangling_handle = env.handle();
        assert(dangling_handle.is_open());

        auto st = dangling_handle.spawn_loop_worker(
            [&]() { work_done.fetch_add(1, std::memory_order_release); });
        assert(st.is_ok());
        assert(env.spawned_thread_count() == 1);
    }  // env destructor joins all worker threads cleanly (TST-LIFE-01)

    assert(work_done.load(std::memory_order_acquire) == 1);
    assert(!dangling_handle.is_open());

    // Post-destroy handle returns env_shutting_down without UAF (ADR-009 3-4, TST-LIFE-02)
    auto late = dangling_handle.spawn_loop_worker([]() {});
    assert(late.is_err() && late.error().code == error_code::env_shutting_down);
}

struct blocking_wake_backend final : io_backend {
    std::mutex mu;
    std::condition_variable wake_cv;
    std::condition_variable entered_cv;
    bool woken{false};
    std::size_t wait_entries{0};
    std::atomic<std::size_t> wake_calls{0};

    void_result attach(native_socket_t, io_token) override {
        return kcenon::network::ok();
    }
    void detach(native_socket_t, io_token) noexcept override {}
    void_result submit(io_op*) override {
        return kcenon::network::ok();
    }
    void cancel(io_op*) noexcept override {}

    std::size_t wait(std::chrono::milliseconds timeout, std::vector<io_completion>&) override {
        std::unique_lock<std::mutex> lk(mu);
        ++wait_entries;
        entered_cv.notify_all();
        wake_cv.wait_for(lk, timeout, [&]() { return woken; });
        woken = false;
        return 0;
    }

    void wake() noexcept override {
        wake_calls.fetch_add(1, std::memory_order_relaxed);
        {
            std::lock_guard<std::mutex> lk(mu);
            woken = true;
        }
        wake_cv.notify_one();
    }

    void wait_until_sleeping(std::size_t target_entries) {
        std::unique_lock<std::mutex> lk(mu);
        entered_cv.wait(lk, [&]() { return wait_entries >= target_entries; });
    }
};

static void test_event_loop_coalesced_wakeup() {
    // 1. Posting on-thread or inside callbacks avoids redundant backend wakes.
    {
        test_support::fake_clock clk(0ms);
        test_support::sim_backend sim(321);
        event_loop loop(&sim, &clk);
        int ran = 0;
        (void)loop.schedule_timer(0ms, [&]() {
            loop.post([&]() {
                ++ran;
                loop.defer([&]() { ++ran; });
            });
        });
        loop.post([&]() { ++ran; });
        assert(loop.run_once(0ms));
        assert(ran == 3);
        assert(sim.wake_count() == 0);
    }

    // 2. Concurrent posts while sleeping coalesce wakes without lost wakeups.
    {
        test_support::fake_clock clk(0ms);
        blocking_wake_backend be;
        event_loop loop(&be, &clk);

        std::mutex task_mu;
        std::condition_variable task_cv;
        bool task0_started = false;
        bool release_task0 = false;
        std::atomic<int> count{0};

        std::thread loop_thread([&]() {
            while (!loop.stop_requested()) {
                (void)loop.run_once(50ms);
            }
        });
        be.wait_until_sleeping(1);

        loop.post([&]() {
            {
                std::lock_guard<std::mutex> lk(task_mu);
                task0_started = true;
                task_cv.notify_all();
            }
            std::unique_lock<std::mutex> lk(task_mu);
            task_cv.wait(lk, [&]() { return release_task0; });
            count.fetch_add(1, std::memory_order_release);
        });

        {
            std::unique_lock<std::mutex> lk(task_mu);
            task_cv.wait(lk, [&]() { return task0_started; });
        }
        assert(be.wake_calls.load(std::memory_order_relaxed) == 1);

        for (int i = 1; i < 64; ++i) {
            loop.post([&]() { count.fetch_add(1, std::memory_order_release); });
        }
        {
            std::lock_guard<std::mutex> lk(task_mu);
            release_task0 = true;
            task_cv.notify_all();
        }

        // Wait for all 64 tasks under stress without destroying loop state prematurely.
        for (int iter = 0; iter < 5000 && count.load(std::memory_order_acquire) < 64; ++iter) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        assert(count.load(std::memory_order_acquire) == 64);
        assert(be.wake_calls.load(std::memory_order_relaxed) <= 2);

        // Multi-producer stress while loop cycles through wait/wake transitions.
        constexpr int kPerThread = 250;
        std::atomic<int> stress_count{0};
        std::thread p1([&]() {
            for (int i = 0; i < kPerThread; ++i) {
                loop.post([&]() { stress_count.fetch_add(1, std::memory_order_release); });
            }
        });
        std::thread p2([&]() {
            for (int i = 0; i < kPerThread; ++i) {
                loop.post([&]() { stress_count.fetch_add(1, std::memory_order_release); });
            }
        });
        p1.join();
        p2.join();

        for (int iter = 0; iter < 5000 && stress_count.load(std::memory_order_acquire) < 500;
             ++iter) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        assert(stress_count.load(std::memory_order_acquire) == 500);

        loop.request_stop();
        loop_thread.join();
    }
}

int main() {
    test_event_loop_five_phases_and_exception_boundary();
    test_nonblocking_stop_inside_callback();
    test_bounded_resolver();
    test_execution_env_lifecycle();
    test_event_loop_coalesced_wakeup();
    std::cout << "PASS test_event_loop_sim: 5-phase loop, exception boundary, in-callback stop, "
                 "bounded_resolver, execution_env lifecycle\n";
    return 0;
}
