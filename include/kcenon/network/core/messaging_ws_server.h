// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Legacy WebSocket server convenience wrapper (1:1 replacement parity)
// Zero OS / OpenSSL / asio includes (REQ-API-04, TST-BLD-02).

#include <kcenon/network/facade/websocket_facade.h>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace kcenon::network {
inline namespace abi {
namespace core {

class messaging_ws_server {
public:
    explicit messaging_ws_server(std::string server_id = "ws_server", std::string path = "/",
                                 transport_security sec = transport_security::plaintext(),
                                 const execution_env* env = nullptr,
                                 runtime_metrics* metrics = nullptr,
                                 rate_limited_logger* logger = nullptr) {
        facade::websocket_facade::server_config cfg{};
        cfg.server_id = std::move(server_id);
        cfg.path = std::move(path);
        cfg.transport_sec = std::move(sec);
        cfg.explicit_security = true;
        auto r = facade::websocket_facade::create_server(cfg, env, metrics, logger);
        if (r.is_ok()) {
            impl_ = std::move(r.value());
        } else {
            init_error_ = r.error();
        }
    }

    [[nodiscard]] void_result start_server(std::uint16_t port = 0) {
        if (!impl_)
            return void_result::err(init_error_);
        return impl_->start(port);
    }

    [[nodiscard]] void_result stop_server() {
        if (!impl_)
            return kcenon::network::ok();
        return impl_->stop();
    }

    void wait_for_stop() {
        if (impl_)
            impl_->wait_for_stop();
    }

    [[nodiscard]] bool is_running() const noexcept {
        return impl_ && impl_->is_running();
    }
    [[nodiscard]] std::uint16_t bound_port() const noexcept {
        return impl_ ? impl_->bound_port() : 0;
    }
    [[nodiscard]] std::size_t connection_count() const noexcept {
        return impl_ ? impl_->connection_count() : 0;
    }

    void set_connection_callback(interfaces::i_protocol_server::connection_callback_t cb) {
        if (impl_)
            impl_->set_connection_callback(std::move(cb));
    }
    void set_disconnection_callback(interfaces::i_protocol_server::disconnection_callback_t cb) {
        if (impl_)
            impl_->set_disconnection_callback(std::move(cb));
    }
    void set_receive_callback(interfaces::i_protocol_server::receive_callback_t cb) {
        if (impl_)
            impl_->set_receive_callback(std::move(cb));
    }
    void set_error_callback(interfaces::i_protocol_server::error_callback_t cb) {
        if (impl_)
            impl_->set_error_callback(std::move(cb));
    }

private:
    error_info init_error_{error_code::invalid_state, "uninitialized"};
    std::shared_ptr<interfaces::i_protocol_server> impl_;
};

}  // namespace core
}  // namespace abi
}  // namespace kcenon::network
