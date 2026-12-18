// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public i_protocol_server interface (ADR-040, ADR-042, ADR-043, ADR-045, ADR-049, ADR-050)
#include <kcenon/network/export.h>
#include <kcenon/network/interfaces/i_network_component.h>
#include <kcenon/network/interfaces/i_session.h>
#include <kcenon/network/result.h>
#include <kcenon/network/transport_security.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace kcenon::network {
namespace interfaces {

class KCENON_NETWORK_API i_protocol_server : public i_network_component {
public:
    using connection_callback_t = std::function<void(std::shared_ptr<i_session>)>;
    using disconnection_callback_t = std::function<void(const std::string&)>;
    using receive_callback_t =
        std::function<void(const std::string&, const std::vector<std::uint8_t>&)>;
    using error_callback_t = std::function<void(const std::string&, const error_info&)>;
    using error_code_callback_t = std::function<void(std::string_view, std::error_code)>;

    ~i_protocol_server() override = default;

    [[nodiscard]] virtual void_result start(std::uint16_t port) = 0;
    [[nodiscard]] virtual void_result stop() = 0;

    // Hot-reload server TLS credentials without dropping active connections (Wave 1-C).
    // Returns operation_not_supported for plaintext or non-TLS servers.
    [[nodiscard]] virtual void_result reload_tls(const tls_policy_config& new_policy) {
        (void)new_policy;
        return void_result::err(error_code::operation_not_supported,
                                "TLS reload is not supported by this server");
    }

    [[nodiscard]] virtual std::size_t connection_count() const noexcept {
        return 0;
    }
    [[nodiscard]] virtual std::uint16_t bound_port() const noexcept {
        return 0;
    }
    [[nodiscard]] virtual result<endpoint_info> bound_endpoint() const {
        const auto p = bound_port();
        if (p == 0 && !is_running()) {
            return result<endpoint_info>::err(error_code::server_not_started,
                                              "server is not listening");
        }
        return result<endpoint_info>::ok(endpoint_info{"0.0.0.0", p});
    }

    virtual void set_connection_callback(connection_callback_t cb) = 0;
    virtual void set_disconnection_callback(disconnection_callback_t cb) = 0;
    virtual void set_receive_callback(receive_callback_t cb) = 0;
    virtual void set_error_callback(error_callback_t cb) = 0;

    // Legacy std::error_code callback overload (REQ-API-12, R2-C07)
    void set_error_callback(error_code_callback_t cb) {
        if (!cb) {
            set_error_callback(error_callback_t{});
            return;
        }
        set_error_callback(
            error_callback_t{[fn = std::move(cb)](const std::string& sid, const error_info& info) {
                fn(sid, to_std_error_code(info));
            }});
    }
    void set_error_callback(std::nullptr_t) {
        set_error_callback(error_callback_t{});
    }
};

}  // namespace interfaces
}  // namespace kcenon::network
