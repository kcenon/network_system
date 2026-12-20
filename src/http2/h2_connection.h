// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Sans-I/O HTTP/2 Connection State Machine (RFC 9113, ADR-028)
// Enforces Rapid Reset (RST_STREAM cap), CONTINUATION flood cap, MAX_CONCURRENT_STREAMS,
// flow-control WINDOW_UPDATE, PING/SETTINGS ACK, and trailers (for gRPC).

#include <kcenon/network/export.h>
#include <kcenon/network/http2/http2_types.h>
#include <kcenon/network/result.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

#include "http2/hpack.h"

namespace kcenon::network::http2_internal {

enum class h2_role : std::uint8_t {
    client = 0,
    server = 1,
};

enum class h2_frame_type : std::uint8_t {
    data = 0x0,
    headers = 0x1,
    priority = 0x2,
    rst_stream = 0x3,
    settings = 0x4,
    push_promise = 0x5,
    ping = 0x6,
    goaway = 0x7,
    window_update = 0x8,
    continuation = 0x9,
    priority_update = 0x10,  // RFC 9218 §7.1 PRIORITY_UPDATE for request streams
};

namespace h2_flags {
inline constexpr std::uint8_t end_stream = 0x01;
inline constexpr std::uint8_t ack = 0x01;
inline constexpr std::uint8_t end_headers = 0x04;
inline constexpr std::uint8_t padded = 0x08;
inline constexpr std::uint8_t priority = 0x20;
}  // namespace h2_flags

class KCENON_NETWORK_API h2_connection {
public:
    using request_callback_t = std::function<void(const http2::h2_request&)>;
    using response_callback_t = std::function<void(const http2::h2_response&)>;
    using ping_ack_callback_t = std::function<void(std::uint64_t opaque_data)>;
    using stream_reset_callback_t =
        std::function<void(std::uint32_t stream_id, http2::h2_error_code)>;

    h2_connection(h2_role role, http2::h2_limits limits = {});

    void set_request_callback(request_callback_t cb) {
        on_request_ = std::move(cb);
    }
    void set_response_callback(response_callback_t cb) {
        on_response_ = std::move(cb);
    }
    void set_ping_ack_callback(ping_ack_callback_t cb) {
        on_ping_ack_ = std::move(cb);
    }
    void set_stream_reset_callback(stream_reset_callback_t cb) {
        on_stream_reset_ = std::move(cb);
    }

    // Emit initial preface (client) and SETTINGS frame.
    void start();

    // Feed inbound decrypted bytes from TLS transport.
    [[nodiscard]] void_result feed(std::span<const std::uint8_t> data);

    // Take queued outbound bytes to send over TLS transport.
    [[nodiscard]] std::vector<std::uint8_t> take_outbound();

    // Client: open a new odd-numbered stream and send HEADERS (+ optional DATA + optional
    // trailers).
    [[nodiscard]] result<std::uint32_t> submit_request(
        const http::http_request& req, const std::string& authority,
        const std::vector<std::pair<std::string, std::string>>& trailers = {});

    // Server: send response HEADERS + optional DATA + optional trailing HEADERS (END_STREAM).
    [[nodiscard]] void_result submit_response(std::uint32_t stream_id,
                                              const http2::h2_response& resp);

    void send_ping(std::uint64_t opaque_data);
    void send_goaway(http2::h2_error_code err);
    void submit_priority_update(std::uint32_t stream_id, const http::http_priority& prio);

    [[nodiscard]] bool goaway_sent() const noexcept {
        return goaway_sent_;
    }
    [[nodiscard]] bool goaway_received() const noexcept {
        return goaway_received_;
    }
    [[nodiscard]] std::uint32_t rst_stream_count() const noexcept {
        return rst_stream_count_;
    }
    [[nodiscard]] std::int64_t conn_send_window() const noexcept {
        return conn_send_window_;
    }
    [[nodiscard]] std::uint32_t peer_initial_window_size() const noexcept {
        return peer_initial_window_size_;
    }
    [[nodiscard]] bool peer_connect_protocol_enabled() const noexcept {
        return peer_connect_protocol_enabled_;
    }
    [[nodiscard]] bool peer_no_rfc7540_priorities() const noexcept {
        return peer_no_rfc7540_priorities_;
    }
    [[nodiscard]] http::http_priority stream_priority(std::uint32_t stream_id) const noexcept;

private:
    struct stream_state {
        bool headers_received{false};
        http::http_request req{};
        http::http_response resp{};
        header_list_t trailers{};
        std::int64_t send_window{65535};
        std::uint32_t recv_consumed{0};
        std::vector<std::uint8_t> pending_data{};
        std::size_t pending_offset{0};
        header_list_t pending_trailers{};
        bool pending_end_stream{false};
        bool erase_after_send{false};
        http::http_priority priority{};
    };

    struct active_stream_ref {
        std::uint32_t sid{0};
        std::uint8_t urgency{3};
        bool incremental{false};
        stream_state* st{nullptr};
    };

    void write_frame(h2_frame_type type, std::uint8_t flags, std::uint32_t stream_id,
                     std::span<const std::uint8_t> payload);
    void_result process_frame(h2_frame_type type, std::uint8_t flags, std::uint32_t stream_id,
                              std::span<const std::uint8_t> payload);
    void_result finish_header_block(std::uint32_t stream_id, bool end_stream);
    void write_header_block(std::uint32_t stream_id, std::span<const std::uint8_t> hblock,
                            bool end_stream);
    void queue_outbound_body(std::uint32_t stream_id, std::span<const std::uint8_t> body,
                             const std::vector<std::pair<std::string, std::string>>& trailers,
                             bool erase_after_send);
    void flush_flow_controlled_data();
    void emit_settings();

    h2_role role_;
    http2::h2_limits limits_;
    std::uint32_t peer_max_frame_size_{16384};
    std::uint32_t peer_max_concurrent_streams_{100};
    std::uint32_t peer_initial_window_size_{65535};
    bool peer_connect_protocol_enabled_{false};
    bool peer_no_rfc7540_priorities_{false};
    std::int64_t conn_send_window_{65535};
    std::uint32_t conn_recv_consumed_{0};
    hpack_codec hpack_;

    bool preface_received_{false};
    bool goaway_sent_{false};
    bool goaway_received_{false};
    std::uint32_t next_stream_id_{1};
    std::uint32_t last_peer_stream_id_{0};
    std::uint32_t rst_stream_count_{0};
    std::size_t pending_send_streams_count_{0};

    // CONTINUATION reassembly state
    bool awaiting_continuation_{false};
    std::uint32_t cont_stream_id_{0};
    bool cont_end_stream_{false};
    std::uint32_t cont_frame_count_{0};
    std::vector<std::uint8_t> cont_header_block_{};

    std::vector<std::uint8_t> rx_buf_{};
    std::size_t rx_offset_{0};
    std::vector<std::uint8_t> tx_buf_{};
    std::unordered_map<std::uint32_t, stream_state> streams_{};
    std::unordered_map<std::uint32_t, http::http_priority> pending_priorities_{};
    std::vector<active_stream_ref> active_streams_scratch_{};
    std::vector<std::uint32_t> to_erase_scratch_{};

    request_callback_t on_request_{};
    response_callback_t on_response_{};
    ping_ack_callback_t on_ping_ack_{};
    stream_reset_callback_t on_stream_reset_{};
};

}  // namespace kcenon::network::http2_internal
