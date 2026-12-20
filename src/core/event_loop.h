// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// 5-phase Event Loop, Callback Gate & Thread-Local Context (ISS-109, ISS-115 / ADR-002, ADR-003)
// Phase 1: fire due timers (via injected clock_source)
// Phase 2: backend wait
// Phase 3: drain cross-thread posted tasks
// Phase 4: dispatch completions & ready work via callback_gate
// Phase 5: run deferred notifications & reclaim slots

#include <kcenon/network/clock.h>
#include <kcenon/network/result.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <mutex>
#include <thread>
#include <type_traits>
#include <vector>

#include "core/io_backend.h"
#include "core/slot_table.h"
#include "core/timer_heap.h"

namespace kcenon::network::internal {

enum class component_state : std::uint8_t {
    idle = 0,
    running = 1,
    stopping = 2,
    stopped = 3,
};

// Thread-local execution context (ADR-003 section 1 & runtime-architecture.md section 3.3)
struct loop_thread_context {
    static inline thread_local const void* current_loop{nullptr};
    static inline thread_local std::uint32_t callback_depth{0};
};

class callback_gate {
public:
    [[nodiscard]] bool try_enter() noexcept {
        std::uint64_t cur = state_.load(std::memory_order_acquire);
        while (true) {
            if ((cur & closed_bit) != 0)
                return false;
            if (state_.compare_exchange_weak(cur, cur + 1, std::memory_order_acq_rel,
                                             std::memory_order_acquire)) {
                return true;
            }
        }
    }

    void leave() noexcept {
        std::uint64_t prev = state_.fetch_sub(1, std::memory_order_acq_rel);
        if ((prev & ~closed_bit) == 1 && (prev & closed_bit) != 0) {
            std::lock_guard<std::mutex> lk(mu_);
            cv_.notify_all();
        }
    }

    void close_nonblocking() noexcept {
        state_.fetch_or(closed_bit, std::memory_order_acq_rel);
    }

    void close_and_wait() {
        std::uint64_t prev = state_.fetch_or(closed_bit, std::memory_order_acq_rel);
        if ((prev & ~closed_bit) == 0)
            return;
        std::unique_lock<std::mutex> lk(mu_);
        cv_.wait(lk,
                 [this]() { return (state_.load(std::memory_order_acquire) & ~closed_bit) == 0; });
    }

    [[nodiscard]] bool is_closed() const noexcept {
        return (state_.load(std::memory_order_acquire) & closed_bit) != 0;
    }

private:
    static constexpr std::uint64_t closed_bit = (1ULL << 63);
    std::atomic<std::uint64_t> state_{0};
    std::mutex mu_;
    std::condition_variable cv_;
};

class event_loop {
public:
    using task_t = std::function<void()>;
    using completion_handler_t = std::function<void(const io_completion&)>;
    using exception_handler_t = std::function<void(std::exception_ptr)>;

    event_loop(io_backend* backend, const clock_source* clock) noexcept
        : backend_(backend), clock_(clock) {}

    [[nodiscard]] const clock_source* clock() const noexcept {
        return clock_;
    }

    [[nodiscard]] bool is_on_loop_thread() const noexcept {
        return loop_thread_context::current_loop == this;
    }

    [[nodiscard]] static bool in_callback() noexcept {
        return loop_thread_context::callback_depth > 0;
    }

    void set_completion_handler(completion_handler_t h) {
        completion_handler_ = std::move(h);
    }

    void set_exception_handler(exception_handler_t h) {
        exception_handler_ = std::move(h);
    }

    // Thread-safe post from any thread; coalesces wakeups via sleeping handshake.
    void post(task_t fn) {
        {
            std::lock_guard<std::mutex> lk(post_mu_);
            posted_.push_back(std::move(fn));
            post_pending_.store(true, std::memory_order_seq_cst);
        }
        if (backend_ && !is_on_loop_thread()) {
            wait_state expected = wait_state::sleeping;
            if (wait_state_.compare_exchange_strong(expected, wait_state::woken,
                                                    std::memory_order_seq_cst,
                                                    std::memory_order_seq_cst)) {
                backend_->wake();
            }
        }
    }

    // Defer notification until current callback completes (REQ-RT-06)
    void defer(task_t fn) {
        deferred_.push_back(std::move(fn));
    }

    // Schedule timer (loop thread)
    [[nodiscard]] timer_id schedule_timer(clock_source::duration after, task_t cb) {
        return timers_.schedule(clock_->now() + after, std::move(cb));
    }

    [[nodiscard]] bool cancel_timer(timer_id tid) noexcept {
        return timers_.cancel(tid);
    }

    // Dispatch user callback guarded by callback_gate + exception boundary (REQ-API-32, REQ-RT-10)
    template <typename Fn>
    bool dispatch_callback(Fn&& cb) noexcept {
        if constexpr (std::is_same_v<std::decay_t<Fn>, task_t> ||
                      std::is_pointer_v<std::decay_t<Fn>> ||
                      std::is_same_v<std::decay_t<Fn>, std::nullptr_t>) {
            if (!cb) {
                return false;
            }
        }
        if (!gate_.try_enter()) {
            return false;
        }
        ++loop_thread_context::callback_depth;
        try {
            cb();
        } catch (...) {
            if (exception_handler_) {
                exception_handler_(std::current_exception());
            }
        }
        --loop_thread_context::callback_depth;
        gate_.leave();
        return true;
    }

    // Request stop (ADR-003):
    // - Never blocks if called on loop thread or inside callback!
    // - Blocks until active callbacks finish if called from external thread.
    void request_stop() {
        stop_requested_.store(true, std::memory_order_seq_cst);
        if (backend_) {
            backend_->wake();
        }
        if (is_on_loop_thread() || in_callback()) {
            gate_.close_nonblocking();
        } else {
            gate_.close_and_wait();
        }
    }

    [[nodiscard]] bool stop_requested() const noexcept {
        return stop_requested_.load(std::memory_order_acquire);
    }

    // Single 5-phase iteration (caller-driven or thread-driven).
    // Returns false if another thread already holds drive ownership (runtime-architecture.md 3.2).
    bool run_once(std::chrono::milliseconds max_wait = std::chrono::milliseconds(10)) {
        bool expected = false;
        if (!driving_.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
            return false;
        }

        const void* prev_loop = loop_thread_context::current_loop;
        loop_thread_context::current_loop = this;

        // Phase 1: due timers
        if (clock_) {
            (void)timers_.fire_due(clock_->now());
        }

        // Phase 2: backend wait
        completions_scratch_.clear();
        if (backend_) {
            auto wait_ms = max_wait;
            if (clock_) {
                if (auto next = timers_.next_timeout(clock_->now())) {
                    if (*next < wait_ms)
                        wait_ms = *next;
                }
            }
            if (has_posted() || !deferred_.empty() || stop_requested()) {
                wait_ms = std::chrono::milliseconds(0);
            } else if (wait_ms.count() > 0) {
                wait_state_.store(wait_state::sleeping, std::memory_order_seq_cst);
                if (has_posted() || !deferred_.empty() || stop_requested()) {
                    wait_state_.store(wait_state::awake, std::memory_order_relaxed);
                    wait_ms = std::chrono::milliseconds(0);
                }
            }
            backend_->wait(wait_ms, completions_scratch_);
            wait_state_.store(wait_state::awake, std::memory_order_release);
        }

        // Phase 3: drain posted tasks
        posted_scratch_.clear();
        if (post_pending_.load(std::memory_order_acquire)) {
            std::lock_guard<std::mutex> lk(post_mu_);
            posted_scratch_.swap(posted_);
            post_pending_.store(false, std::memory_order_release);
        }
        for (auto& t : posted_scratch_) {
            if (t)
                t();
        }
        posted_scratch_.clear();

        // Phase 4: dispatch completions
        if (completion_handler_) {
            for (const auto& c : completions_scratch_) {
                if (gate_.is_closed()) {
                    break;
                }
                dispatch_callback([&]() { completion_handler_(c); });
            }
        }

        // Phase 5: deferred notifications (REQ-RT-06)
        if (!deferred_.empty()) {
            deferred_scratch_.clear();
            deferred_scratch_.swap(deferred_);
            for (auto& d : deferred_scratch_) {
                if (d && !gate_.is_closed()) {
                    dispatch_callback(d);
                }
            }
            deferred_scratch_.clear();
        }

        loop_thread_context::current_loop = prev_loop;
        driving_.store(false, std::memory_order_release);
        return true;
    }

private:
    enum class wait_state : std::uint8_t {
        awake = 0,
        sleeping = 1,
        woken = 2,
    };

    [[nodiscard]] bool has_posted() const noexcept {
        return post_pending_.load(std::memory_order_seq_cst);
    }

    io_backend* backend_;
    const clock_source* clock_;
    timer_heap timers_;
    callback_gate gate_;
    completion_handler_t completion_handler_{};
    exception_handler_t exception_handler_{};

    mutable std::mutex post_mu_;
    std::vector<task_t> posted_;
    std::vector<task_t> posted_scratch_;
    std::vector<task_t> deferred_;
    std::vector<task_t> deferred_scratch_;
    std::vector<io_completion> completions_scratch_;

    std::atomic<wait_state> wait_state_{wait_state::awake};
    std::atomic<bool> post_pending_{false};
    std::atomic<bool> driving_{false};
    std::atomic<bool> stop_requested_{false};
};

}  // namespace kcenon::network::internal
