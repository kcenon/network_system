// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public tcp_facade (ADR-042, ADR-046, ADR-050, D10, R2-C19..C21)
// - New API overloads require explicit transport_security and bind_address.
// - Compat facade overloads preserve D10 defaults (plaintext, bind 0.0.0.0; AR-02/AR-04 accepted).
// - In No-TLS packages (KCENON_NETWORK_TLS_ENABLED==0), use_ssl=true returns
// operation_not_supported.

#include <kcenon/network/core/connection_pool.h>
#include <kcenon/network/execution_env.h>
#include <kcenon/network/export.h>
#include <kcenon/network/interfaces/i_protocol_client.h>
#include <kcenon/network/interfaces/i_protocol_server.h>
#include <kcenon/network/observability.h>
#include <kcenon/network/result.h>
#include <kcenon/network/transport_security.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>

namespace kcenon::network {
namespace facade {

struct tcp_server_config {
    std::string server_id{"tcp_server"};
    std::string bind_address{"0.0.0.0"};  // Compat default (D10 / AR-04)
    std::uint16_t port{0};
    bool use_ssl{false};  // Compat default (D10 / AR-02)
    transport_security security{transport_security::plaintext()};
    bool explicit_security{false};
    std::size_t max_connections{1024};

    // Legacy & production parity fields (R2-C20, SC-02)
    std::string cert_path{};
    std::string key_path{};
    std::optional<std::string> tls_version{};
    std::size_t max_connections_per_ip{0};  // 0 = unlimited
    std::chrono::milliseconds read_idle_timeout{60000};
    std::chrono::milliseconds write_stall_timeout{30000};
    bool keep_alive{false};
    std::size_t recv_buffer_size{0};
    std::size_t send_buffer_size{0};
};

struct tcp_client_config {
    std::string client_id{"tcp_client"};
    std::string host{};
    std::uint16_t port{0};
    bool use_ssl{false};  // Compat default (D10 / AR-02)
    transport_security security{transport_security::plaintext()};
    bool explicit_security{false};
    std::size_t max_connections{1024};

    // Legacy & production parity fields (R2-C20, R4-C65)
    std::chrono::milliseconds timeout{30000};
    std::optional<std::string> ca_cert_path{};
    bool verify_certificate{true};
    bool auto_start{true};  // Auto-start when host and port != 0 (R4-C65, API-Compat section 6)
    std::chrono::milliseconds read_idle_timeout{60000};
    std::chrono::milliseconds write_stall_timeout{30000};
    bool keep_alive{false};
    std::size_t recv_buffer_size{0};
    std::size_t send_buffer_size{0};
};

class KCENON_NETWORK_API tcp_facade {
public:
    // Nested config aliases matching legacy tcp_facade::server_config / client_config / pool_config
    using server_config = tcp_server_config;
    using client_config = tcp_client_config;
    using pool_config = core::connection_pool::config;

    /**
     * @brief Zero-copy span receive callback for a TCP session or client.
     */
    using span_receive_callback_t = std::function<void(std::span<const std::uint8_t>)>;

    /**
     * @brief Zero-copy span receive callback for a TCP server (session id + payload view).
     */
    using server_span_receive_callback_t =
        std::function<void(const std::string&, std::span<const std::uint8_t>)>;

    // Compat factory (D10)
    [[nodiscard]] static result<std::shared_ptr<interfaces::i_protocol_server>> create_server(
        const tcp_server_config& cfg, runtime_metrics* metrics = nullptr,
        rate_limited_logger* logger = nullptr, const execution_env* env = nullptr);

    [[nodiscard]] static result<std::shared_ptr<interfaces::i_protocol_client>> create_client(
        const tcp_client_config& cfg, runtime_metrics* metrics = nullptr,
        rate_limited_logger* logger = nullptr, const execution_env* env = nullptr);

    // Legacy connection pool factory (R2-C19, API-Compat section 4.2)
    [[nodiscard]] static result<std::shared_ptr<core::connection_pool>> create_connection_pool(
        const pool_config& cfg, runtime_metrics* metrics = nullptr,
        rate_limited_logger* logger = nullptr, const execution_env* env = nullptr);

    // New explicit-security factory (D10: requires transport_security & bind address)
    [[nodiscard]] static result<std::shared_ptr<interfaces::i_protocol_server>>
    create_server_secure(std::string server_id, std::string bind_address, std::uint16_t port,
                         transport_security security, runtime_metrics* metrics = nullptr,
                         rate_limited_logger* logger = nullptr, const execution_env* env = nullptr);

    [[nodiscard]] static result<std::shared_ptr<interfaces::i_protocol_client>>
    create_client_secure(std::string client_id, transport_security security,
                         runtime_metrics* metrics = nullptr, rate_limited_logger* logger = nullptr,
                         const execution_env* env = nullptr);

    /**
     * @brief Registers a zero-copy span receive callback on a TCP session.
     * @param session Target session created by tcp_facade.
     * @param cb Span callback invoked on the I/O loop thread without copying the receive buffer.
     * @return ok() on success, or invalid_argument / operation_not_supported on failure.
     */
    [[nodiscard]] static void_result set_span_receive_callback(
        const std::shared_ptr<interfaces::i_session>& session, span_receive_callback_t cb);

    /**
     * @brief Registers a zero-copy span receive callback on a TCP client.
     * @param client Target client created by tcp_facade.
     * @param cb Span callback invoked on the I/O loop thread without copying the receive buffer.
     * @return ok() on success, or invalid_argument / operation_not_supported on failure.
     */
    [[nodiscard]] static void_result set_span_receive_callback(
        const std::shared_ptr<interfaces::i_protocol_client>& client, span_receive_callback_t cb);

    /**
     * @brief Registers a zero-copy span receive callback on a TCP server.
     * @param server Target server created by tcp_facade.
     * @param cb Span callback invoked on the I/O loop thread without copying the receive buffer.
     * @return ok() on success, or invalid_argument / operation_not_supported on failure.
     */
    [[nodiscard]] static void_result set_span_receive_callback(
        const std::shared_ptr<interfaces::i_protocol_server>& server,
        server_span_receive_callback_t cb);
};

}  // namespace facade
}  // namespace kcenon::network
