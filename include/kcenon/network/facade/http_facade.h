// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public HTTP/1.1 Facade (ISS-152 / WBS-4.5, R2-C19..C20)
// Zero OS / OpenSSL / asio includes (REQ-API-04, TST-BLD-02).

#include <kcenon/network/execution_env.h>
#include <kcenon/network/export.h>
#include <kcenon/network/http/http_types.h>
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

class KCENON_NETWORK_API http_facade {
public:
    struct client_config {
        std::string host{};
        std::uint16_t port{80};
        bool use_tls{false};
        bool use_ssl{false};  // Legacy alias (R2-C20, R4-C71)
        std::string client_id{"http_client"};
        std::string path{"/"};
        std::chrono::milliseconds timeout{30000};
        tls_profile security{};
        transport_security transport_sec{transport_security::plaintext()};
        bool explicit_security{false};
        std::size_t max_header_bytes{64 * 1024};
        std::size_t max_body_bytes{16 * 1024 * 1024};
        // RFC 9110 §8.4: advertise Accept-Encoding: gzip and auto-decompress gzip responses.
        bool enable_gzip{false};
    };

    struct server_config {
        std::uint16_t port{0};
        std::string bind_address{"0.0.0.0"};
        std::string server_id{"http_server"};
        bool use_tls{false};
        bool use_ssl{false};
        tls_profile security{};
        transport_security transport_sec{transport_security::plaintext()};
        bool explicit_security{false};
        std::size_t max_connections{1024};
        std::size_t max_header_bytes{64 * 1024};
        std::size_t max_body_bytes{16 * 1024 * 1024};
        // RFC 9110 §8.4: compress responses when client sends Accept-Encoding: gzip.
        bool enable_gzip_compression{false};
        std::size_t gzip_min_bytes{256};
    };

    [[nodiscard]] static result<std::shared_ptr<interfaces::i_protocol_client>> create_client(
        const client_config& config, const execution_env* env = nullptr,
        runtime_metrics* metrics = nullptr, rate_limited_logger* logger = nullptr);

    [[nodiscard]] static result<std::shared_ptr<interfaces::i_protocol_server>> create_server(
        const server_config& config, const execution_env* env = nullptr,
        runtime_metrics* metrics = nullptr, rate_limited_logger* logger = nullptr);

    // Structured HTTP/1.1 request/response helper returning full status code, headers, and body.
    [[nodiscard]] static result<http::http_response> send_request(
        const client_config& config, const http::http_request& request,
        const execution_env* env = nullptr, runtime_metrics* metrics = nullptr,
        rate_limited_logger* logger = nullptr);
};

}  // namespace facade
}  // namespace abi
}  // namespace kcenon::network
