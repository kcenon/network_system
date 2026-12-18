// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Legacy QUIC client adapter (ADR-028, R4 section 2.3: file_trans_system)
// Zero OS / OpenSSL / asio includes (REQ-API-04, TST-BLD-02).

#include <kcenon/network/facade/quic_facade.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace kcenon::network {
namespace core {

using quic_client_config = facade::quic_facade::client_config;

class KCENON_NETWORK_API messaging_quic_client {
public:
    explicit messaging_quic_client(std::string client_id = "quic_client",
                                   transport_security sec = transport_security::tls_strict(),
                                   const execution_env* env = nullptr,
                                   runtime_metrics* metrics = nullptr,
                                   rate_limited_logger* logger = nullptr) {
        facade::quic_facade::client_config cfg{};
        cfg.client_id = std::move(client_id);
        cfg.security = std::move(sec);
        auto r = facade::quic_facade::create_client(cfg, env, metrics, logger);
        if (r.is_ok()) {
            impl_ = std::move(r.value());
        } else {
            init_error_ = r.error();
        }
    }

    [[nodiscard]] void_result start_client(const std::string& host, std::uint16_t port) {
        if (!impl_)
            return void_result::err(init_error_);
        return impl_->start(host, port);
    }

    [[nodiscard]] void_result stop_client() {
        if (!impl_)
            return kcenon::network::ok();
        return impl_->stop();
    }

    void wait_for_stop() {
        if (impl_)
            impl_->wait_for_stop();
    }

    [[nodiscard]] bool is_connected() const noexcept {
        return impl_ && impl_->is_connected();
    }

    [[nodiscard]] void_result send_packet(std::vector<std::uint8_t> data) {
        if (!impl_)
            return void_result::err(init_error_);
        return impl_->send(std::move(data));
    }

    void set_receive_callback(interfaces::i_protocol_client::receive_callback_t cb) {
        if (impl_)
            impl_->set_receive_callback(std::move(cb));
    }
    void set_connected_callback(interfaces::i_protocol_client::connected_callback_t cb) {
        if (impl_)
            impl_->set_connected_callback(std::move(cb));
    }
    void set_disconnected_callback(interfaces::i_protocol_client::disconnected_callback_t cb) {
        if (impl_)
            impl_->set_disconnected_callback(std::move(cb));
    }
    void set_error_callback(interfaces::i_protocol_client::error_callback_t cb) {
        if (impl_)
            impl_->set_error_callback(std::move(cb));
    }
    void set_observer(std::shared_ptr<interfaces::connection_observer> obs) {
        if (impl_)
            impl_->set_observer(std::move(obs));
    }

private:
    error_info init_error_{error_code::invalid_state, "uninitialized"};
    std::shared_ptr<interfaces::i_protocol_client> impl_;
};

}  // namespace core
}  // namespace kcenon::network
