// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public HTTP/1.1 Server with route registration & HTTPS support (R2-C19..C20, R2-C39)
// Zero OS / OpenSSL / asio includes (REQ-API-04, TST-BLD-02).

#include <kcenon/network/execution_env.h>
#include <kcenon/network/export.h>
#include <kcenon/network/facade/http_facade.h>
#include <kcenon/network/http/http_types.h>
#include <kcenon/network/interfaces/i_network_component.h>
#include <kcenon/network/observability.h>
#include <kcenon/network/result.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace kcenon::network {
inline namespace abi {
namespace core {

class KCENON_NETWORK_API http_server final : public interfaces::i_network_component {
public:
    using config = facade::http_facade::server_config;
    using handler_t = http::http_handler_t;

    explicit http_server(config cfg = {}, const execution_env* env = nullptr,
                         runtime_metrics* metrics = nullptr, rate_limited_logger* logger = nullptr);
    ~http_server() override;

    http_server(const http_server&) = delete;
    http_server& operator=(const http_server&) = delete;

    void route(std::string method, std::string path, handler_t handler);
    void get(std::string path, handler_t handler) {
        route("GET", std::move(path), std::move(handler));
    }
    void post(std::string path, handler_t handler) {
        route("POST", std::move(path), std::move(handler));
    }
    void put(std::string path, handler_t handler) {
        route("PUT", std::move(path), std::move(handler));
    }
    void del(std::string path, handler_t handler) {
        route("DELETE", std::move(path), std::move(handler));
    }
    void patch(std::string path, handler_t handler) {
        route("PATCH", std::move(path), std::move(handler));
    }
    void set_default_handler(handler_t handler);

    [[nodiscard]] void_result start(std::uint16_t port = 0);
    [[nodiscard]] void_result stop();

    [[nodiscard]] bool is_running() const noexcept override;
    void wait_for_stop() override;
    [[nodiscard]] void_result try_wait_for_stop() override;
    [[nodiscard]] bool try_wait_for_stop(std::chrono::milliseconds timeout) override;

    [[nodiscard]] std::uint16_t bound_port() const noexcept;
    [[nodiscard]] std::size_t connection_count() const noexcept;

private:
    struct impl;
    std::unique_ptr<impl> impl_;
};

}  // namespace core
}  // namespace abi
}  // namespace kcenon::network
