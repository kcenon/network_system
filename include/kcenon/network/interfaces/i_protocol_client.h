// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public i_protocol_client interface (ADR-040, ADR-042, ADR-043, ADR-044, ADR-045, ADR-049)
#include <kcenon/network/export.h>
#include <kcenon/network/interfaces/connection_observer.h>
#include <kcenon/network/interfaces/i_network_component.h>
#include <kcenon/network/result.h>

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <system_error>
#include <vector>

namespace kcenon::network {
inline namespace abi {
namespace interfaces {

class KCENON_NETWORK_API i_protocol_client : public i_network_component {
public:
    using receive_callback_t = std::function<void(const std::vector<std::uint8_t>&)>;
    using connected_callback_t = std::function<void()>;
    using disconnected_callback_t = std::function<void()>;
    using error_callback_t = std::function<void(const error_info&)>;
    using error_code_callback_t = std::function<void(std::error_code)>;
    using writability_callback_t = std::function<void()>;

    ~i_protocol_client() override = default;

    [[nodiscard]] virtual void_result start(const std::string& host, std::uint16_t port) = 0;
    [[nodiscard]] virtual void_result stop() = 0;
    [[nodiscard]] virtual bool is_connected() const noexcept = 0;
    [[nodiscard]] bool is_running() const noexcept override {
        return is_connected();
    }
    [[nodiscard]] virtual void_result send(std::vector<std::uint8_t> data) = 0;

    // Graceful close and backpressure writability notification (ADR-044, API-Compat section 4.1)
    virtual void close() {
        (void)stop();
    }
    virtual void set_writability_callback(writability_callback_t) {}

    virtual void set_receive_callback(receive_callback_t cb) = 0;
    virtual void set_connected_callback(connected_callback_t cb) = 0;
    virtual void set_disconnected_callback(disconnected_callback_t cb) = 0;
    virtual void set_error_callback(error_callback_t cb) = 0;

    // Legacy std::error_code callback overload (REQ-API-12, R2-C06)
    void set_error_callback(error_code_callback_t cb) {
        if (!cb) {
            set_error_callback(error_callback_t{});
            return;
        }
        set_error_callback(error_callback_t{
            [fn = std::move(cb)](const error_info& info) { fn(to_std_error_code(info)); }});
    }

    // Legacy connection_observer attachment (REQ-API-01, R2-C06, R4-C45)
    virtual void set_observer(std::shared_ptr<connection_observer> observer) {
        if (!observer) {
            set_receive_callback({});
            set_connected_callback({});
            set_disconnected_callback({});
            set_error_callback(error_callback_t{});
            return;
        }
        set_receive_callback([observer](const std::vector<std::uint8_t>& data) {
            observer->on_receive(std::span<const std::uint8_t>(data.data(), data.size()));
        });
        set_connected_callback([observer]() { observer->on_connected(); });
        set_disconnected_callback([observer]() { observer->on_disconnected(); });
        set_error_callback(error_callback_t{
            [observer](const error_info& info) { observer->on_error(to_std_error_code(info)); }});
    }
};

}  // namespace interfaces
}  // namespace abi
}  // namespace kcenon::network
