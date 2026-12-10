// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public DTLS 1.2+ (Secure UDP) Facade with HMAC-SHA256 Cookie Exchange (ADR-025 J-4,
// REQ-TLS-37..42) Zero OS / OpenSSL / asio includes (REQ-API-04, TST-BLD-02).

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

namespace kcenon::network {
inline namespace abi {
namespace facade {

class KCENON_NETWORK_API dtls_facade {
public:
    struct server_config {
        std::string server_id{"dtls_server"};
        std::string bind_address{"127.0.0.1"};
        std::uint16_t port{0};
        transport_security security{transport_security::tls_strict()};
        bool require_cookie_exchange{true};  // REQ-TLS-38 DoS amplification defense
        std::size_t max_sessions{1024};
        std::size_t max_datagram_size{16384};
    };

    struct client_config {
        std::string client_id{"dtls_client"};
        std::string host{};
        std::uint16_t port{0};
        transport_security security{transport_security::tls_strict()};
        std::chrono::milliseconds timeout{30000};
    };

    [[nodiscard]] static result<std::shared_ptr<interfaces::i_protocol_server>> create_server(
        const server_config& config, const execution_env* env = nullptr,
        runtime_metrics* metrics = nullptr, rate_limited_logger* logger = nullptr);

    [[nodiscard]] static result<std::shared_ptr<interfaces::i_protocol_client>> create_client(
        const client_config& config, const execution_env* env = nullptr,
        runtime_metrics* metrics = nullptr, rate_limited_logger* logger = nullptr);
};

}  // namespace facade
}  // namespace abi
}  // namespace kcenon::network
