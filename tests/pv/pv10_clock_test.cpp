// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// PV-10 (ISS-037 / WBS-0.33): Clock monotonicity, steady_clock resolution, and fake_clock
// determinism.
#include <kcenon/network/clock.h>

#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>

#include "fake_clock.h"

int main() {
    using namespace kcenon::network;
    using namespace std::chrono_literals;

    // 1. Verify steady_clock_source monotonicity over 10,000 samples
    steady_clock_source sys_clock;
    auto prev = sys_clock.now();
    std::size_t non_monotonic = 0;
    for (int i = 0; i < 10000; ++i) {
        auto cur = sys_clock.now();
        if (cur < prev) {
            ++non_monotonic;
        }
        prev = cur;
    }
    assert(non_monotonic == 0);

    // 2. Verify steady_clock advances on sleep
    auto t0 = sys_clock.now();
    std::this_thread::sleep_for(5ms);
    auto t1 = sys_clock.now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0);
    assert(elapsed.count() >= 4);

    // 3. Verify fake_clock determinism (REQ-RT-18, TST-SIM-05)
    test_support::fake_clock fclk(100ms);
    assert(fclk.now() == clock_source::time_point(100ms));
    fclk.advance(30s);
    assert(fclk.now() == clock_source::time_point(30100ms));

    std::cout << "PASS PV-10: steady_clock monotonic (10,000 samples, 5ms sleep -> "
              << elapsed.count() << "ms), fake_clock deterministic\n";
    return 0;
}
