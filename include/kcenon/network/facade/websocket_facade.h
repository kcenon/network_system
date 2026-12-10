// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public WebSocket Facade (ISS-153 / WBS-4.6, R2-C19..C20, R4-C66)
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
#include <memory>
#include <string>
#include <vector>

namespace kcenon::network {
inline namespace abi {
namespace facade {

class KCENON_NETWORK_API websocket_facade {
public:
    struct client_config {
        std::string client_id{"ws_client"};
        std::string host{};
        std::uint16_t port{80};
        std::string target{"/"};
        bool use_tls{false};
        bool use_ssl{false};  // Legacy alias
        tls_profile security{};
        transport_security transport_sec{transport_security::plaintext()};
        bool explicit_security{false};
        std::size_t max_frame_payload{16 * 1024 * 1024};
        std::chrono::milliseconds ping_interval{0};
        // RFC 6455 §1.9 subprotocol negotiation (Sec-WebSocket-Protocol).
        std::vector<std::string> subprotocols{};
        // RFC 7692 permessage-deflate compression (zero-dependency RFC 1951 codec).
        bool enable_permessage_deflate{false};
        std::size_t deflate_min_bytes{128};
    };

    struct server_config {
        std::string server_id{"ws_server"};
        std::uint16_t port{0};
        std::string bind_address{"0.0.0.0"};
        std::string path{"/"};  // Expected HTTP upgrade target path (C-32; empty = accept any)
        bool use_tls{false};
        bool use_ssl{false};  // Legacy alias
        tls_profile security{};
        transport_security transport_sec{transport_security::plaintext()};
        bool explicit_security{false};
        std::size_t max_connections{1024};
        std::size_t max_frame_payload{16 * 1024 * 1024};
        std::chrono::milliseconds ping_interval{0};
        // RFC 6455 §1.9 supported subprotocols (first client match is selected).
        std::vector<std::string> subprotocols{};
        // RFC 7692 permessage-deflate compression.
        bool enable_permessage_deflate{false};
        std::size_t deflate_min_bytes{128};
    };

    [[nodiscard]] static result<std::shared_ptr<interfaces::i_protocol_client>> create_client(
        const client_config& config, const execution_env* env = nullptr,
        runtime_metrics* metrics = nullptr, rate_limited_logger* logger = nullptr);

    [[nodiscard]] static result<std::shared_ptr<interfaces::i_protocol_server>> create_server(
        const server_config& config, const execution_env* env = nullptr,
        runtime_metrics* metrics = nullptr, rate_limited_logger* logger = nullptr);
};

}  // namespace facade
}  // namespace abi
}  // namespace kcenon::network
