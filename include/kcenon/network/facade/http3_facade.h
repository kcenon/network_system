// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public HTTP/3 (RFC 9114 + QPACK RFC 9204) Facade & Server over OpenSSL QUIC (ADR-028)
// Zero OS / OpenSSL / asio / external library dependencies (REQ-API-04, TST-BLD-02).

#include <kcenon/network/execution_env.h>
#include <kcenon/network/export.h>
#include <kcenon/network/http/http_types.h>
#include <kcenon/network/http3/http3_types.h>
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

class KCENON_NETWORK_API http3_facade {
public:
    struct server_config {
        std::string server_id{"http3_server"};
        std::string bind_address{"127.0.0.1"};
        std::uint16_t port{0};
        transport_security security{transport_security::tls_strict()};
        std::size_t max_connections{1024};
        http3::h3_limits limits{};
        // RFC 9110 §8.4: compress responses when client sends accept-encoding: gzip.
        bool enable_gzip_compression{false};
        std::size_t gzip_min_bytes{256};
    };

    struct client_config {
        std::string client_id{"http3_client"};
        std::string host{};
        std::uint16_t port{443};
        transport_security security{transport_security::tls_strict()};
        std::chrono::milliseconds timeout{30000};
        http3::h3_limits limits{};
        // RFC 9110 §8.4: advertise accept-encoding: gzip and auto-decompress gzip responses.
        bool enable_gzip{false};
    };

    [[nodiscard]] static result<http::http_response> send_request(
        const client_config& config, const http::http_request& request,
        const execution_env* env = nullptr, runtime_metrics* metrics = nullptr,
        rate_limited_logger* logger = nullptr);
};

}  // namespace facade

namespace core {

class KCENON_NETWORK_API http3_server final : public interfaces::i_network_component {
public:
    using config = facade::http3_facade::server_config;
    using handler_t = http::http_handler_t;

    explicit http3_server(config cfg = {}, const execution_env* env = nullptr,
                          runtime_metrics* metrics = nullptr,
                          rate_limited_logger* logger = nullptr);
    ~http3_server() override;

    http3_server(const http3_server&) = delete;
    http3_server& operator=(const http3_server&) = delete;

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
    // RFC 9220 Extended CONNECT route (e.g. protocol = "connect-udp", "webtransport", "websocket")
    void connect_protocol(std::string protocol, std::string path, handler_t handler);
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

// Persistent HTTP/3 client reusing a single QUIC (ALPN "h3") connection across requests.
class KCENON_NETWORK_API http3_client {
public:
    using config = facade::http3_facade::client_config;

    explicit http3_client(config cfg = {}, const execution_env* env = nullptr,
                          runtime_metrics* metrics = nullptr,
                          rate_limited_logger* logger = nullptr);
    ~http3_client();

    http3_client(const http3_client&) = delete;
    http3_client& operator=(const http3_client&) = delete;

    [[nodiscard]] void_result connect(const std::string& host, std::uint16_t port);
    [[nodiscard]] void_result disconnect();
    [[nodiscard]] bool is_connected() const noexcept;

    [[nodiscard]] result<http::http_response> send(const http::http_request& request);
    [[nodiscard]] result<http::http_response> get(
        const std::string& target,
        const std::vector<std::pair<std::string, std::string>>& headers = {});
    [[nodiscard]] result<http::http_response> post(
        const std::string& target, const std::vector<std::uint8_t>& body,
        const std::vector<std::pair<std::string, std::string>>& headers = {});
    // RFC 9220 Extended CONNECT (e.g. protocol = "connect-udp", "webtransport", "websocket")
    [[nodiscard]] result<http::http_response> extended_connect(
        const std::string& protocol, const std::string& target,
        const std::vector<std::uint8_t>& body = {},
        const std::vector<std::pair<std::string, std::string>>& headers = {});

    [[nodiscard]] std::uint64_t qpack_tx_insert_count() const noexcept;
    [[nodiscard]] std::uint64_t qpack_rx_insert_count() const noexcept;

private:
    struct impl;
    std::unique_ptr<impl> impl_;
};

}  // namespace core
}  // namespace abi
}  // namespace kcenon::network
