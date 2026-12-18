// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// S2 compatibility session header (ADR-043 section 3, ADR-045 section 4)
// The ONLY header installed under detail/; does not include any private headers.
#include <kcenon/network/interfaces/i_session.h>

#include <cstdint>
#include <utility>
#include <vector>

namespace kcenon::network {
namespace session {

class KCENON_NETWORK_API messaging_session : public interfaces::i_session {
public:
    ~messaging_session() override = default;

    // Legacy concrete-session parity methods (R4-C97, R4-C98, API-Compat section 4.3)
    [[nodiscard]] void_result send_packet(std::vector<std::uint8_t>&& data) {
        return send(std::move(data));
    }
    [[nodiscard]] void_result send_packet(const std::vector<std::uint8_t>& data) {
        return send(data);
    }
    void stop_session() {
        close();
    }
    [[nodiscard]] bool is_stopped() const noexcept {
        return !is_connected();
    }
    [[nodiscard]] std::string server_id() const {
        return id();
    }
};

// S2 TLS sibling session type (api-compatibility.md section 4.3, does not inherit
// messaging_session)
class KCENON_NETWORK_API secure_session : public interfaces::i_session {
public:
    ~secure_session() override = default;

    [[nodiscard]] void_result send_packet(std::vector<std::uint8_t>&& data) {
        return send(std::move(data));
    }
    [[nodiscard]] void_result send_packet(const std::vector<std::uint8_t>& data) {
        return send(data);
    }
    void stop_session() {
        close();
    }
    [[nodiscard]] bool is_stopped() const noexcept {
        return !is_connected();
    }
    [[nodiscard]] std::string server_id() const {
        return id();
    }
};

}  // namespace session
}  // namespace kcenon::network
