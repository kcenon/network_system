// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// PV-02 (ISS-029 / WBS-0.25) & PV-03 (ISS-030 / WBS-0.26):
// Thread model (single-loop serialization) + callback_gate (ADR-003 section 4-2: no new callbacks
// after gate closes).
#include <atomic>
#include <cassert>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <thread>

namespace {

class callback_gate {
public:
    bool try_enter() noexcept {
        std::uint64_t cur = state_.load(std::memory_order_acquire);
        while (true) {
            if ((cur & closed_bit) != 0) {
                return false;
            }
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

    // Close gate and optionally block (only allowed from non-loop thread, ADR-003)
    void close_and_wait() {
        std::uint64_t prev = state_.fetch_or(closed_bit, std::memory_order_acq_rel);
        if ((prev & ~closed_bit) == 0) {
            return;
        }
        std::unique_lock<std::mutex> lk(mu_);
        cv_.wait(lk,
                 [this]() { return (state_.load(std::memory_order_acquire) & ~closed_bit) == 0; });
    }

private:
    static constexpr std::uint64_t closed_bit = (1ULL << 63);
    std::atomic<std::uint64_t> state_{0};
    std::mutex mu_;
    std::condition_variable cv_;
};

}  // namespace

int main() {
    callback_gate gate;
    std::atomic<bool> in_callback{false};
    std::atomic<bool> callback_finished{false};
    std::atomic<int> post_close_entered{0};

    // Simulate loop thread entering a callback
    std::thread loop_thread([&]() {
        assert(gate.try_enter());
        in_callback.store(true, std::memory_order_release);
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
        callback_finished.store(true, std::memory_order_release);
        gate.leave();

        // After gate is closed, no new callback may start (REQ-RT-10)
        for (int i = 0; i < 100; ++i) {
            if (gate.try_enter()) {
                post_close_entered.fetch_add(1, std::memory_order_relaxed);
                gate.leave();
            }
        }
    });

    while (!in_callback.load(std::memory_order_acquire)) {
        std::this_thread::yield();
    }

    // External thread calls stop -> must wait for active callback to finish
    gate.close_and_wait();
    assert(callback_finished.load(std::memory_order_acquire));

    loop_thread.join();
    assert(post_close_entered.load(std::memory_order_acquire) == 0);

    std::cout << "PASS PV-02/PV-03: callback_gate blocks external stop until active callback "
                 "completes, 0 callbacks after close\n";
    return 0;
}
