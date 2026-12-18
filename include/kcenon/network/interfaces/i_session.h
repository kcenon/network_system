// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public i_session interface (ADR-040, ADR-043, ADR-044, ADR-045, REQ-API-03, REQ-API-07)
#include <kcenon/network/export.h>
#include <kcenon/network/result.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <system_error>
#include <vector>

namespace kcenon::network {
namespace interfaces {

class KCENON_NETWORK_API i_session {
public:
    using receive_callback_t = std::function<void(const std::vector<std::uint8_t>&)>;
    using disconnect_callback_t = std::function<void()>;
    using disconnection_callback_t = disconnect_callback_t;
    using error_callback_t = std::function<void(const error_info&)>;
    using error_code_callback_t = std::function<void(std::error_code)>;
    using writability_callback_t = std::function<void()>;

    virtual ~i_session() = default;

    [[nodiscard]] virtual std::string id() const = 0;
    [[nodiscard]] virtual bool is_connected() const noexcept = 0;
    [[nodiscard]] virtual void_result send(std::vector<std::uint8_t> data) = 0;
    virtual void close() = 0;

    // Non-pure virtuals with default implementations (REQ-API-03, API-Compat section 4.1)
    // so consumer-derived session classes (e.g. pacs_system tls_session) remain source-compatible.
    virtual void set_receive_callback(receive_callback_t) {}
    virtual void set_disconnect_callback(disconnect_callback_t) {}
    virtual void set_error_callback(error_callback_t) {}
    virtual void set_writability_callback(writability_callback_t) {}

    // Legacy naming alias & std::error_code overload (REQ-API-12, R4-C97)
    void set_disconnection_callback(disconnect_callback_t cb) {
        set_disconnect_callback(std::move(cb));
    }
    void set_disconnection_callback(std::function<void(const std::string&)> cb) {
        if (!cb) {
            set_disconnect_callback(disconnect_callback_t{});
            return;
        }
        const std::string sid = id();
        set_disconnect_callback([fn = std::move(cb), sid]() { fn(sid); });
    }
    void set_disconnection_callback(std::nullptr_t) {
        set_disconnect_callback(disconnect_callback_t{});
    }

    void set_error_callback(error_code_callback_t cb) {
        if (!cb) {
            set_error_callback(error_callback_t{});
            return;
        }
        set_error_callback(error_callback_t{
            [fn = std::move(cb)](const error_info& info) { fn(to_std_error_code(info)); }});
    }
    void set_error_callback(std::nullptr_t) {
        set_error_callback(error_callback_t{});
    }

    // Flow-control and hard-close controls (API-Compat section 4.1, ADR-044)
    virtual void abort() {
        close();
    }
    [[nodiscard]] virtual void_result pause_receive() {
        return void_result::err(error_code::operation_not_supported,
                                "pause_receive not supported by this session");
    }
    [[nodiscard]] virtual void_result resume_receive() {
        return void_result::err(error_code::operation_not_supported,
                                "resume_receive not supported by this session");
    }
};

}  // namespace interfaces
}  // namespace kcenon::network
