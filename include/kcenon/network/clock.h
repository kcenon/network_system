// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public clock_source interface (ADR-007, ADR-011 section 5, ADR-046 section 4, REQ-RT-18)
#include <kcenon/network/export.h>
#include <kcenon/network/version.h>

#include <chrono>

namespace kcenon::network {
inline namespace abi {

class KCENON_NETWORK_API clock_source {
public:
    using clock_type = std::chrono::steady_clock;
    using time_point = clock_type::time_point;
    using duration = clock_type::duration;

    virtual ~clock_source() = default;
    [[nodiscard]] virtual time_point now() const noexcept = 0;
};

class KCENON_NETWORK_API steady_clock_source final : public clock_source {
public:
    [[nodiscard]] time_point now() const noexcept override {
        return clock_type::now();
    }
};

}  // namespace abi
}  // namespace kcenon::network
