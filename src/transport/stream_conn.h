// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Async stream connection over io_backend + event_loop + send_queue (ISS-109, 110, 112)
// Enforces single flush path (ADR-005), separate control budget K_max (ADR-006),
// and per-connection write-stall / read-idle deadlines (WBS-0.17: 30s default).

#include <kcenon/network/observability.h>
#include <kcenon/network/result.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "core/event_loop.h"
#include "core/io_backend.h"
#include "core/send_queue.h"

namespace kcenon::network::internal {

struct stream_conn_config {
    send_queue_limits queue_limits{};
    std::size_t recv_buffer_size{16 * 1024};
    std::chrono::milliseconds write_stall_timeout{std::chrono::seconds(30)};  // WBS-0.17
    std::chrono::milliseconds read_idle_timeout{std::chrono::seconds(60)};
    bool disable_write_stall_timeout{false};  // Named opt-out only (REQ-SEC-12)
    bool disable_read_idle_timeout{false};
};

class stream_conn {
public:
    using recv_callback_t = std::function<void(const std::uint8_t*, std::size_t)>;
    using close_callback_t = std::function<void(int err_code)>;
    using watermark_callback_t = std::function<void(bool above_high)>;

    [[nodiscard]] static result<std::unique_ptr<stream_conn>> create(
        io_backend* backend, event_loop* loop, native_socket_t fd, io_token token,
        stream_conn_config cfg = {}, runtime_metrics* metrics = nullptr);

    ~stream_conn();

    stream_conn(const stream_conn&) = delete;
    stream_conn& operator=(const stream_conn&) = delete;

    void set_recv_callback(recv_callback_t cb) {
        on_recv_ = std::move(cb);
    }
    void set_close_callback(close_callback_t cb) {
        on_close_ = std::move(cb);
    }
    void set_watermark_callback(watermark_callback_t cb) {
        on_watermark_ = std::move(cb);
    }

    [[nodiscard]] void_result start_read();
    [[nodiscard]] void_result send(std::vector<std::uint8_t> data,
                                   send_priority prio = send_priority::data);

    // Must be called from event_loop completion handler when c.token == token_.
    void on_completion(const io_completion& c);

    void close(int reason = 0);

    [[nodiscard]] bool is_closed() const noexcept {
        return closed_;
    }
    [[nodiscard]] io_token token() const noexcept {
        return token_;
    }
    [[nodiscard]] native_socket_t fd() const noexcept {
        return fd_;
    }
    [[nodiscard]] std::size_t queued_data_bytes() const noexcept {
        return queue_.data_bytes();
    }
    [[nodiscard]] std::size_t queued_control_bytes() const noexcept {
        return queue_.control_bytes();
    }

private:
    stream_conn(io_backend* backend, event_loop* loop, native_socket_t fd, io_token token,
                stream_conn_config cfg, runtime_metrics* metrics);

    void arm_read_locked();
    void flush_send_queue();
    void arm_write_stall_timer(clock_source::duration delay);
    void cancel_write_stall_timer();
    void arm_read_idle_timer(clock_source::duration delay);
    void cancel_read_idle_timer();
    [[nodiscard]] clock_source::time_point current_time() const noexcept;

    io_backend* backend_;
    event_loop* loop_;
    native_socket_t fd_;
    io_token token_;
    stream_conn_config cfg_;
    runtime_metrics* metrics_;

    send_queue queue_;
    std::vector<std::uint8_t> recv_buf_;
    std::array<io_iovec, io_op::max_iov> send_iov_{};

    io_op recv_op_{};
    io_op send_op_{};
    bool recv_in_flight_{false};
    bool send_in_flight_{false};
    bool closed_{false};

    clock_source::time_point last_read_ts_{};
    clock_source::time_point last_write_ts_{};
    timer_id write_stall_tid_{};
    timer_id read_idle_tid_{};

    recv_callback_t on_recv_{};
    close_callback_t on_close_{};
    watermark_callback_t on_watermark_{};
};

}  // namespace kcenon::network::internal
