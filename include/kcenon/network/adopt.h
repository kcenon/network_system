// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public OS stream socket adoption API (ADR-047 section 1, REQ-API-09)
// Zero OS / OpenSSL / asio includes (REQ-API-04, TST-BLD-02).

#include <kcenon/network/execution_env.h>
#include <kcenon/network/export.h>
#include <kcenon/network/interfaces/i_session.h>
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

struct adopt_options {
    std::string session_id{};
    std::size_t max_send_bytes{1024 * 1024};
    std::chrono::milliseconds write_stall_timeout{30000};
    std::chrono::milliseconds read_idle_timeout{60000};
};

// Adopts an already-connected OS stream socket descriptor (POSIX fd or Windows SOCKET cast to
// intptr_t) into a managed i_session without exposing asio or OS socket headers in the public API.
[[nodiscard]] KCENON_NETWORK_API result<std::shared_ptr<interfaces::i_session>> adopt_stream_socket(
    const execution_env* env, std::intptr_t native_socket,
    transport_security security = transport_security::plaintext(), bool is_server_role = true,
    adopt_options opts = {}, runtime_metrics* metrics = nullptr,
    rate_limited_logger* logger = nullptr);

}  // namespace abi
}  // namespace kcenon::network
