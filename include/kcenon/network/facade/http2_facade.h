// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public HTTP/2 Facade & Server (ADR-028, RFC 9113 over TLS ALPN "h2")
// Plaintext HTTP/2 is intentionally excluded (REQ-SEC-02, ADR-025).
// Zero OS / OpenSSL / asio includes (REQ-API-04, TST-BLD-02).

#include <kcenon/network/execution_env.h>
#include <kcenon/network/export.h>
#include <kcenon/network/http2/http2_types.h>
#include <kcenon/network/interfaces/i_network_component.h>
#include <kcenon/network/observability.h>
#include <kcenon/network/result.h>
#include <kcenon/network/transport_security.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace kcenon::network {
inline namespace abi {
namespace facade {

class KCENON_NETWORK_API http2_facade {
public:
    struct server_config {
        std::string server_id{"http2_server"};
        std::string bind_address{"127.0.0.1"};
        std::uint16_t port{0};
        transport_security security{transport_security::tls_strict()};
        std::size_t max_connections{1024};
        http2::h2_limits limits{};
        // RFC 9110 §8.4: compress responses when client sends accept-encoding: gzip.
        bool enable_gzip_compression{false};
        std::size_t gzip_min_bytes{256};
    };

    struct client_config {
        std::string client_id{"http2_client"};
        std::string host{};
        std::uint16_t port{443};
        transport_security security{transport_security::tls_strict()};
        std::chrono::milliseconds timeout{30000};
        http2::h2_limits limits{};
        // RFC 9110 §8.4: advertise accept-encoding: gzip and auto-decompress gzip responses.
        bool enable_gzip{false};
    };

    // Execute a single HTTP/2 request over TLS (ALPN "h2") and return full response + trailers.
    [[nodiscard]] static result<http2::h2_response> send_request(
        const client_config& config, const http::http_request& request,
        const execution_env* env = nullptr, runtime_metrics* metrics = nullptr,
        rate_limited_logger* logger = nullptr);
};

}  // namespace facade

namespace core {

class KCENON_NETWORK_API http2_server final : public interfaces::i_network_component {
public:
    using config = facade::http2_facade::server_config;
    using handler_t = http2::h2_handler_t;

    explicit http2_server(config cfg = {}, const execution_env* env = nullptr,
                          runtime_metrics* metrics = nullptr,
                          rate_limited_logger* logger = nullptr);
    ~http2_server() override;

    http2_server(const http2_server&) = delete;
    http2_server& operator=(const http2_server&) = delete;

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

// Persistent multiplexed HTTP/2 client over a single TLS ALPN "h2" connection (ADR-028).
// Thread-safe: multiple threads may issue concurrent requests on the same connection.
class KCENON_NETWORK_API http2_client {
public:
    using config = facade::http2_facade::client_config;

    explicit http2_client(config cfg = {}, const execution_env* env = nullptr,
                          runtime_metrics* metrics = nullptr,
                          rate_limited_logger* logger = nullptr);
    ~http2_client();

    http2_client(const http2_client&) = delete;
    http2_client& operator=(const http2_client&) = delete;

    [[nodiscard]] void_result connect(const std::string& host, std::uint16_t port);
    [[nodiscard]] void_result disconnect();
    [[nodiscard]] bool is_connected() const noexcept;

    [[nodiscard]] result<http2::h2_response> send(
        const http::http_request& request,
        const std::vector<std::pair<std::string, std::string>>& trailers = {});
    [[nodiscard]] result<http2::h2_response> get(
        const std::string& target,
        const std::vector<std::pair<std::string, std::string>>& headers = {});
    [[nodiscard]] result<http2::h2_response> post(
        const std::string& target, const std::vector<std::uint8_t>& body,
        const std::vector<std::pair<std::string, std::string>>& headers = {});
    [[nodiscard]] void_result ping(
        std::chrono::milliseconds timeout = std::chrono::milliseconds(5000));

private:
    struct impl;
    std::unique_ptr<impl> impl_;
};

}  // namespace core
}  // namespace abi
}  // namespace kcenon::network
