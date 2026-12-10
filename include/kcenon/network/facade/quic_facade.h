// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public QUIC (RFC 9000/9002) Facade over OpenSSL 3.5+/4.x native QUIC (ADR-028)
// Zero OS / OpenSSL / asio includes (REQ-API-04, TST-BLD-02).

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
#include <string>
#include <vector>

namespace kcenon::network {
inline namespace abi {
namespace facade {

class KCENON_NETWORK_API quic_facade {
public:
    struct server_config {
        std::string server_id{"quic_server"};
        std::string bind_address{"127.0.0.1"};
        std::uint16_t port{0};
        transport_security security{transport_security::tls_strict()};
        std::vector<std::string> alpn_protocols{"kcenon-quic"};
        std::size_t max_connections{1024};
        // Optional TLS 1.3 0-RTT max early data bytes (0 = disabled).
        std::uint32_t max_early_data{0};
        // Optional callback invoked when a client-initiated unidirectional stream delivers data.
        std::function<void(const std::string& session_id, std::vector<std::uint8_t>)>
            on_unidirectional_data{};
    };

    struct client_config {
        std::string client_id{"quic_client"};
        std::string host{};
        std::uint16_t port{443};
        transport_security security{transport_security::tls_strict()};
        std::vector<std::string> alpn_protocols{"kcenon-quic"};
        std::chrono::milliseconds timeout{30000};
        // Optional serialized TLS 1.3 session ticket for QUIC session resumption.
        std::vector<std::uint8_t> resume_session_ticket{};
        // Optional 0-RTT early data payload (requires resume_session_ticket; falls back to 1-RTT if
        // rejected).
        std::vector<std::uint8_t> early_data{};
        // Invoked when the peer issues a TLS 1.3 NewSessionTicket (DER-encoded SSL_SESSION).
        std::function<void(std::vector<std::uint8_t>)> on_session_ticket{};
        // Invoked once after QUIC handshake completes with true if the session was resumed.
        std::function<void(bool resumed)> on_handshake_complete{};
        // Invoked when early_data was configured, reporting whether 0-RTT was accepted (true) or
        // fell back to 1-RTT (false).
        std::function<void(bool accepted)> on_early_data_status{};
    };

    [[nodiscard]] static result<std::shared_ptr<interfaces::i_protocol_server>> create_server(
        const server_config& config, const execution_env* env = nullptr,
        runtime_metrics* metrics = nullptr, rate_limited_logger* logger = nullptr);

    [[nodiscard]] static result<std::shared_ptr<interfaces::i_protocol_client>> create_client(
        const client_config& config, const execution_env* env = nullptr,
        runtime_metrics* metrics = nullptr, rate_limited_logger* logger = nullptr);

    // Opens N independent bidirectional QUIC streams (SSL_new_stream) over a single QUIC
    // connection, sends each payload on its own stream, and returns the replies in order.
    [[nodiscard]] static result<std::vector<std::vector<std::uint8_t>>> exchange_multi_stream(
        const client_config& config, const std::vector<std::vector<std::uint8_t>>& payloads,
        const execution_env* env = nullptr);

    // Opens N independent client-initiated unidirectional QUIC streams (SSL_STREAM_FLAG_UNI),
    // sends each message, concludes each stream cleanly (FIN), and flushes delivery.
    [[nodiscard]] static void_result send_unidirectional(
        const client_config& config, const std::vector<std::vector<std::uint8_t>>& messages,
        const execution_env* env = nullptr);
};

}  // namespace facade
}  // namespace abi
}  // namespace kcenon::network
