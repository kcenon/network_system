// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public i_network_component base interface (REQ-API-01, REQ-API-03, ADR-049)
#include <kcenon/network/export.h>
#include <kcenon/network/result.h>

#include <chrono>

namespace kcenon::network {
inline namespace abi {
namespace interfaces {

class KCENON_NETWORK_API i_network_component {
public:
    virtual ~i_network_component() = default;

    [[nodiscard]] virtual bool is_running() const noexcept = 0;
    virtual void wait_for_stop() = 0;

    // ADR-049 section 2: non-blocking / context-safe stop check.
    [[nodiscard]] virtual void_result try_wait_for_stop() {
        wait_for_stop();
        return kcenon::network::ok();
    }

    [[nodiscard]] virtual bool try_wait_for_stop(std::chrono::milliseconds) {
        return !is_running();
    }
};

}  // namespace interfaces
}  // namespace abi
}  // namespace kcenon::network
