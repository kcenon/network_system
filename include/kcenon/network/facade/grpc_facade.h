// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public gRPC over HTTP/2 Facade, Persistent Multiplexed Client & Streaming Server (ADR-028)
// Zero grpc++ / protobuf / OS / OpenSSL / asio dependencies (REQ-API-04, TST-BLD-02).

#include <kcenon/network/execution_env.h>
#include <kcenon/network/export.h>
#include <kcenon/network/facade/http2_facade.h>
#include <kcenon/network/grpc/grpc_types.h>
#include <kcenon/network/interfaces/i_network_component.h>
#include <kcenon/network/observability.h>
#include <kcenon/network/result.h>
#include <kcenon/network/transport_security.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace kcenon::network {
inline namespace abi {
namespace facade {

class KCENON_NETWORK_API grpc_facade {
public:
    struct server_config {
        std::string server_id{"grpc_server"};
        std::string bind_address{"127.0.0.1"};
        std::uint16_t port{0};
        transport_security security{transport_security::tls_strict()};
        std::size_t max_connections{1024};
        std::size_t max_message_bytes{4 * 1024 * 1024};  // REQ-PRT-44 bounded message size
        std::size_t max_messages_per_stream{1024};
        bool enable_gzip_compression{true};
        http2::h2_limits h2_limits{};
    };

    struct client_config {
        std::string client_id{"grpc_client"};
        std::string host{};
        std::uint16_t port{443};
        transport_security security{transport_security::tls_strict()};
        std::chrono::milliseconds timeout{30000};
        std::size_t max_message_bytes{4 * 1024 * 1024};
        std::size_t max_messages_per_stream{1024};
        grpc::grpc_compression compression{grpc::grpc_compression::identity};
        http2::h2_limits h2_limits{};
        // Automatically reconnect a dropped HTTP/2 channel once before failing an RPC.
        bool auto_reconnect{true};
        // Optional multi-endpoint list for client-side load balancing.
        std::vector<std::pair<std::string, std::uint16_t>> endpoints{};
        grpc::grpc_lb_policy lb_policy{grpc::grpc_lb_policy::round_robin};
    };

    // Execute a one-shot unary gRPC call over HTTP/2 + TLS (ALPN "h2").
    [[nodiscard]] static result<grpc::grpc_response> call_unary(
        const client_config& config, const std::string& full_method,
        const std::vector<std::uint8_t>& payload,
        const std::vector<std::pair<std::string, std::string>>& metadata = {},
        const execution_env* env = nullptr, runtime_metrics* metrics = nullptr,
        rate_limited_logger* logger = nullptr);
};

}  // namespace facade

namespace core {

class KCENON_NETWORK_API grpc_server final : public interfaces::i_network_component {
public:
    using config = facade::grpc_facade::server_config;

    explicit grpc_server(config cfg = {}, const execution_env* env = nullptr,
                         runtime_metrics* metrics = nullptr, rate_limited_logger* logger = nullptr);
    ~grpc_server() override;

    grpc_server(const grpc_server&) = delete;
    grpc_server& operator=(const grpc_server&) = delete;

    void register_unary(std::string full_method, grpc::unary_handler_t handler);
    void register_server_streaming(std::string full_method,
                                   grpc::server_streaming_handler_t handler);
    void register_client_streaming(std::string full_method,
                                   grpc::client_streaming_handler_t handler);
    void register_bidi_streaming(std::string full_method, grpc::bidi_streaming_handler_t handler);
    void add_interceptor(grpc::interceptor_t interceptor);
    void enable_health_service();
    void set_service_health(std::string service_name, grpc::grpc_health_status status);
    void enable_reflection_service();
    [[nodiscard]] std::vector<std::string> list_registered_services() const;
    [[nodiscard]] std::vector<std::string> list_service_methods(
        const std::string& service_name) const;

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

// Persistent multiplexed gRPC client over a single HTTP/2 + TLS ALPN "h2" connection.
// Thread-safe: supports concurrent Unary, Server/Client/Bidi Streaming RPCs on one connection.
class KCENON_NETWORK_API grpc_client {
public:
    using config = facade::grpc_facade::client_config;

    explicit grpc_client(config cfg = {}, const execution_env* env = nullptr,
                         runtime_metrics* metrics = nullptr, rate_limited_logger* logger = nullptr);
    ~grpc_client();

    grpc_client(const grpc_client&) = delete;
    grpc_client& operator=(const grpc_client&) = delete;

    [[nodiscard]] void_result connect(const std::string& host, std::uint16_t port);
    [[nodiscard]] void_result connect_endpoints(
        std::vector<std::pair<std::string, std::uint16_t>> endpoints);
    [[nodiscard]] void_result disconnect();
    [[nodiscard]] bool is_connected() const noexcept;
    [[nodiscard]] void_result ping(
        std::chrono::milliseconds timeout = std::chrono::milliseconds(5000));

    [[nodiscard]] result<grpc::grpc_response> call_unary(
        const std::string& full_method, const std::vector<std::uint8_t>& payload,
        const std::vector<std::pair<std::string, std::string>>& metadata = {});

    [[nodiscard]] result<grpc::grpc_stream_response> call_server_streaming(
        const std::string& full_method, const std::vector<std::uint8_t>& payload,
        const std::vector<std::pair<std::string, std::string>>& metadata = {});

    [[nodiscard]] result<grpc::grpc_response> call_client_streaming(
        const std::string& full_method, const std::vector<std::vector<std::uint8_t>>& messages,
        const std::vector<std::pair<std::string, std::string>>& metadata = {});

    [[nodiscard]] result<grpc::grpc_stream_response> call_bidi_streaming(
        const std::string& full_method, const std::vector<std::vector<std::uint8_t>>& messages,
        const std::vector<std::pair<std::string, std::string>>& metadata = {});

    [[nodiscard]] result<grpc::grpc_health_status> check_health(
        const std::string& service_name = "");
    [[nodiscard]] result<std::vector<grpc::grpc_health_status>> watch_health(
        const std::string& service_name = "");
    [[nodiscard]] result<std::vector<std::string>> list_services();
    [[nodiscard]] result<std::vector<std::string>> describe_service_methods(
        const std::string& service_name);
    void set_lb_policy(grpc::grpc_lb_policy policy);
    [[nodiscard]] std::size_t refresh_endpoint_health(const std::string& service_name = "");

private:
    struct impl;
    std::unique_ptr<impl> impl_;
};

}  // namespace core
}  // namespace abi
}  // namespace kcenon::network
