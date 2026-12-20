// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// I/O-free RFC 6455 WebSocket Frame Codec & Handshake Core (ISS-140..143 / ADR-024..026)
// Zero OS socket or OpenSSL dependency (uses kcenon::network::crypto_random_bytes for masking).

#include <kcenon/network/export.h>
#include <kcenon/network/result.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kcenon::network::ws_internal {

enum class ws_opcode : std::uint8_t {
    continuation = 0x0,
    text = 0x1,
    binary = 0x2,
    close = 0x8,
    ping = 0x9,
    pong = 0xA,
};

struct ws_frame {
    bool fin{true};
    ws_opcode opcode{ws_opcode::text};
    bool masked{false};
    std::vector<std::uint8_t> payload;
    bool rsv1{false};
};

struct ws_limits {
    std::size_t max_frame_payload{16 * 1024 * 1024};
    bool allow_rsv1{false};
};

// RFC 6455 section 1.3 Sec-WebSocket-Accept = Base64(SHA-1(key + GUID))
// Implemented in pure C++20 so No-TLS (K-20) builds require zero OpenSSL.
[[nodiscard]] KCENON_NETWORK_API std::string compute_ws_accept_key(std::string_view client_key);

// Strict UTF-8 validation (RFC 6455 section 8.1)
[[nodiscard]] KCENON_NETWORK_API bool is_valid_utf8(std::span<const std::uint8_t> bytes) noexcept;

// Encode a single RFC 6455 frame; if mask==true, generates 4-byte key via crypto_random_bytes.
[[nodiscard]] KCENON_NETWORK_API result<std::vector<std::uint8_t>> encode_ws_frame(
    const ws_frame& frame, bool mask);

// Encode a single RFC 6455 frame directly from a payload span without copying into ws_frame.
[[nodiscard]] KCENON_NETWORK_API result<std::vector<std::uint8_t>> encode_ws_frame_view(
    bool fin, ws_opcode opcode, bool rsv1, std::span<const std::uint8_t> payload, bool mask);

// Incremental RFC 6455 frame decoder enforcing masking direction, RSV==0, control frame rules, and
// UTF-8.
class KCENON_NETWORK_API ws_frame_decoder {
public:
    explicit ws_frame_decoder(bool expect_masked, ws_limits limits = {})
        : expect_masked_(expect_masked), limits_(limits) {}

    void set_allow_rsv1(bool allow) noexcept {
        limits_.allow_rsv1 = allow;
    }

    [[nodiscard]] result<std::vector<ws_frame>> feed(std::span<const std::uint8_t> data);

private:
    bool expect_masked_;
    ws_limits limits_;
    std::vector<std::uint8_t> buf_;
    std::size_t read_pos_{0};
};

}  // namespace kcenon::network::ws_internal
