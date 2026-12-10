// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public connection_observer interface and helpers (REQ-API-01, R2-C09)
#include <kcenon/network/export.h>
#include <kcenon/network/version.h>

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>

namespace kcenon::network {
inline namespace abi {
namespace interfaces {

class KCENON_NETWORK_API connection_observer {
public:
    virtual ~connection_observer() = default;

    virtual void on_receive(std::span<const std::uint8_t> data) = 0;
    virtual void on_connected() = 0;
    virtual void on_disconnected(std::optional<std::string_view> reason = std::nullopt) = 0;
    virtual void on_error(std::error_code ec) = 0;
};

class KCENON_NETWORK_API null_connection_observer : public connection_observer {
public:
    void on_receive(std::span<const std::uint8_t>) override {}
    void on_connected() override {}
    void on_disconnected(std::optional<std::string_view> = std::nullopt) override {}
    void on_error(std::error_code) override {}
};

// Adapts 4 std::function callbacks to the connection_observer interface.
// Callbacks may be updated before or after start() (API-Compat section 4.1).
class KCENON_NETWORK_API callback_adapter : public connection_observer {
public:
    using receive_fn_t = std::function<void(std::span<const std::uint8_t>)>;
    using connected_fn_t = std::function<void()>;
    using disconnected_fn_t = std::function<void(std::optional<std::string_view>)>;
    using error_fn_t = std::function<void(std::error_code)>;

    callback_adapter() = default;

    callback_adapter(receive_fn_t on_recv, connected_fn_t on_conn = {},
                     disconnected_fn_t on_disc = {}, error_fn_t on_err = {})
        : on_receive_(std::move(on_recv))
        , on_connected_(std::move(on_conn))
        , on_disconnected_(std::move(on_disc))
        , on_error_(std::move(on_err)) {}

    callback_adapter& on_receive(receive_fn_t cb) {
        on_receive_ = std::move(cb);
        return *this;
    }

    callback_adapter& on_connected(connected_fn_t cb) {
        on_connected_ = std::move(cb);
        return *this;
    }

    callback_adapter& on_disconnected(disconnected_fn_t cb) {
        on_disconnected_ = std::move(cb);
        return *this;
    }

    callback_adapter& on_error(error_fn_t cb) {
        on_error_ = std::move(cb);
        return *this;
    }

    void on_receive(std::span<const std::uint8_t> data) override {
        if (on_receive_)
            on_receive_(data);
    }

    void on_connected() override {
        if (on_connected_)
            on_connected_();
    }

    void on_disconnected(std::optional<std::string_view> reason = std::nullopt) override {
        if (on_disconnected_)
            on_disconnected_(reason);
    }

    void on_error(std::error_code ec) override {
        if (on_error_)
            on_error_(ec);
    }

private:
    receive_fn_t on_receive_{};
    connected_fn_t on_connected_{};
    disconnected_fn_t on_disconnected_{};
    error_fn_t on_error_{};
};

}  // namespace interfaces
}  // namespace abi
}  // namespace kcenon::network
