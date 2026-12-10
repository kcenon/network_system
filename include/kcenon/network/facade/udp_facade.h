// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public UDP Facade (ISS-151 / WBS-4.4, R2-C19..C20, R4-C65)
// Zero OS / OpenSSL / asio includes (REQ-API-04, TST-BLD-02).

#include <kcenon/network/execution_env.h>
#include <kcenon/network/export.h>
#include <kcenon/network/interfaces/i_protocol_client.h>
#include <kcenon/network/interfaces/i_protocol_server.h>
#include <kcenon/network/observability.h>
#include <kcenon/network/result.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace kcenon::network {
inline namespace abi {
namespace facade {

class KCENON_NETWORK_API udp_facade {
public:
    struct server_config {
        std::uint16_t port{0};
        std::string bind_address{"0.0.0.0"};
        std::string server_id{};
        std::size_t max_datagram_size{65507};
        bool auto_start{true};  // Auto-start when port != 0 (R4-C65, API-Compat section 6)
        bool broadcast{false};
        std::string multicast_group{};
        std::size_t max_peers{4096};
        std::chrono::milliseconds peer_idle_timeout{60000};
    };

    struct client_config {
        std::string host{};
        std::uint16_t port{0};
        std::string client_id{};
        std::size_t max_datagram_size{65507};
        bool auto_start{true};  // Auto-start when host and port != 0 (R4-C65)
        bool broadcast{false};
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
