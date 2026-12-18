// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Test-only deterministic fake clock (NEVER installed — REQ-TST-09, ADR-046 section 4)
#include <kcenon/network/clock.h>

#include <atomic>

namespace kcenon::network::test_support {

class fake_clock final : public kcenon::network::clock_source {
public:
    explicit fake_clock(duration initial = duration::zero()) noexcept : ticks_(initial.count()) {}

    [[nodiscard]] time_point now() const noexcept override {
        return time_point(duration(ticks_.load(std::memory_order_acquire)));
    }

    void advance(duration delta) noexcept {
        ticks_.fetch_add(delta.count(), std::memory_order_acq_rel);
    }

    void set(time_point tp) noexcept {
        ticks_.store(tp.time_since_epoch().count(), std::memory_order_release);
    }

private:
    std::atomic<duration::rep> ticks_{0};
};

}  // namespace kcenon::network::test_support
