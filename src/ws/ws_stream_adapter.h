// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Transport-backed RFC 6455 WebSocket Stream Adapter (ISS-144 / WBS-3.9)
// Handles HTTP Upgrade handshake, masked/unmasked framing, automatic Ping->Pong
// over control-frame K_max budget (ADR-006), and Close handshake.

#include <kcenon/network/result.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "transport/stream_conn.h"
#include "ws/ws_frame.h"

namespace kcenon::network::ws_internal {

enum class ws_role : std::uint8_t {
    client = 0,
    server = 1,
};

class KCENON_NETWORK_API ws_stream_adapter {
public:
    using open_callback_t = std::function<void()>;
    using message_callback_t =
        std::function<void(ws_opcode opcode, const std::vector<std::uint8_t>& payload)>;
    using close_callback_t = std::function<void(int err_code)>;
    using transport_send_fn =
        std::function<void_result(std::vector<std::uint8_t>, internal::send_priority)>;
    using transport_close_fn = std::function<void(int)>;

    ws_stream_adapter(internal::stream_conn* conn, ws_role role, ws_limits limits = {});
    ws_stream_adapter(transport_send_fn send_fn, transport_close_fn close_fn, ws_role role,
                      ws_limits limits = {});

    void on_transport_bytes(const std::uint8_t* data, std::size_t n);
    void on_transport_closed(int err);

    void set_open_callback(open_callback_t cb) {
        on_open_ = std::move(cb);
    }
    void set_message_callback(message_callback_t cb) {
        on_message_ = std::move(cb);
    }
    void set_close_callback(close_callback_t cb) {
        on_close_ = std::move(cb);
    }
    void set_expected_path(std::string path) {
        expected_path_ = std::move(path);
    }
    void set_subprotocols(std::vector<std::string> protocols) {
        subprotocols_ = std::move(protocols);
    }
    void set_enable_permessage_deflate(bool enable, std::size_t min_bytes = 128) noexcept {
        enable_deflate_ = enable;
        deflate_min_bytes_ = min_bytes;
    }
    [[nodiscard]] const std::string& negotiated_subprotocol() const noexcept {
        return negotiated_subprotocol_;
    }
    [[nodiscard]] bool permessage_deflate_negotiated() const noexcept {
        return deflate_negotiated_;
    }

    [[nodiscard]] void_result start_client_handshake(const std::string& host,
                                                     const std::string& target,
                                                     const std::string& client_key_b64);
    [[nodiscard]] void_result start_server_handshake();

    [[nodiscard]] void_result send_text(std::string_view text);
    [[nodiscard]] void_result send_binary(std::span<const std::uint8_t> data);
    [[nodiscard]] void_result send_ping(std::span<const std::uint8_t> data = {});
    [[nodiscard]] void_result send_close(std::uint16_t status_code = 1000);

    [[nodiscard]] bool is_open() const noexcept {
        return state_ == ws_state::open;
    }

private:
    enum class ws_state : std::uint8_t {
        init,
        handshaking,
        open,
        closing,
        closed,
    };

    void install_callbacks();
    void_result send_raw(std::vector<std::uint8_t> bytes,
                         internal::send_priority prio = internal::send_priority::data);
    void handle_handshake_bytes(const std::uint8_t* data, std::size_t n);
    void handle_frame_bytes(std::span<const std::uint8_t> bytes);
    void fail_and_close(int code);

    internal::stream_conn* conn_{nullptr};
    transport_send_fn send_fn_{};
    transport_close_fn close_fn_{};
    ws_role role_;
    ws_limits limits_{};
    ws_frame_decoder decoder_;
    ws_state state_{ws_state::init};
    std::string handshake_buf_;
    std::string expected_accept_;
    std::string expected_path_{};
    std::vector<std::string> subprotocols_{};
    std::string negotiated_subprotocol_{};
    bool enable_deflate_{false};
    std::size_t deflate_min_bytes_{128};
    bool deflate_negotiated_{false};
    bool frag_active_{false};
    bool frag_compressed_{false};
    ws_opcode frag_opcode_{ws_opcode::binary};
    std::vector<std::uint8_t> frag_buf_{};

    open_callback_t on_open_{};
    message_callback_t on_message_{};
    close_callback_t on_close_{};
};

}  // namespace kcenon::network::ws_internal
