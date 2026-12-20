// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "transport/stream_conn.h"

namespace kcenon::network::internal {

result<std::unique_ptr<stream_conn>> stream_conn::create(io_backend* backend, event_loop* loop,
                                                         native_socket_t fd, io_token token,
                                                         stream_conn_config cfg,
                                                         runtime_metrics* metrics) {
    if (!backend || !loop || fd == invalid_socket) {
        return result<std::unique_ptr<stream_conn>>::err(
            error_code::invalid_argument, "backend, loop, and valid fd are required");
    }
    // REQ-SEC-12 / ADR-006 7-1 / ADR-007 8: zero or negative limits/deadlines are creation errors.
    if (cfg.queue_limits.max_data_bytes == 0 || cfg.queue_limits.max_control_bytes == 0 ||
        cfg.recv_buffer_size == 0) {
        return result<std::unique_ptr<stream_conn>>::err(
            error_code::invalid_argument, "buffer/queue limits must be > 0 (REQ-SEC-12)");
    }
    if (!cfg.disable_write_stall_timeout && cfg.write_stall_timeout.count() <= 0) {
        return result<std::unique_ptr<stream_conn>>::err(
            error_code::invalid_argument,
            "write_stall_timeout must be > 0 unless explicitly disabled");
    }
    if (!cfg.disable_read_idle_timeout && cfg.read_idle_timeout.count() <= 0) {
        return result<std::unique_ptr<stream_conn>>::err(
            error_code::invalid_argument,
            "read_idle_timeout must be > 0 unless explicitly disabled");
    }
    if (auto r = backend->attach(fd, token); r.is_err()) {
        return result<std::unique_ptr<stream_conn>>::err(r.error().code, r.error().message);
    }

    std::unique_ptr<stream_conn> conn(new stream_conn(backend, loop, fd, token, cfg, metrics));
    return result<std::unique_ptr<stream_conn>>::ok(std::move(conn));
}

stream_conn::stream_conn(io_backend* backend, event_loop* loop, native_socket_t fd, io_token token,
                         stream_conn_config cfg, runtime_metrics* metrics)
    : backend_(backend)
    , loop_(loop)
    , fd_(fd)
    , token_(token)
    , cfg_(cfg)
    , metrics_(metrics)
    , queue_(cfg.queue_limits)
    , recv_buf_(cfg.recv_buffer_size) {}

stream_conn::~stream_conn() {
    if (!closed_) {
        close(error_code::cancelled);
    }
}

clock_source::time_point stream_conn::current_time() const noexcept {
    return (loop_ && loop_->clock()) ? loop_->clock()->now() : clock_source::time_point{};
}

void_result stream_conn::start_read() {
    if (closed_) {
        return void_result::err(error_code::connection_closed, "connection is closed");
    }
    arm_read_locked();
    return kcenon::network::ok();
}

void stream_conn::arm_read_locked() {
    if (closed_ || recv_in_flight_)
        return;
    recv_op_.reset(token_, io_op_kind::recv, fd_);
    recv_op_.buf = recv_buf_.data();
    recv_op_.len = recv_buf_.size();
    recv_in_flight_ = true;
    last_read_ts_ = current_time();
    if (!read_idle_tid_.valid()) {
        arm_read_idle_timer(cfg_.read_idle_timeout);
    }
    if (auto r = backend_->submit(&recv_op_); r.is_err()) {
        recv_in_flight_ = false;
        close(r.error().code);
    }
}

void_result stream_conn::send(std::vector<std::uint8_t> data, send_priority prio) {
    if (closed_) {
        return void_result::err(error_code::connection_closed, "connection is closed");
    }
    auto enq = queue_.enqueue(std::move(data), prio);
    if (enq.is_err()) {
        if (metrics_ && enq.error().code == error_code::backpressure_saturated) {
            metrics_->backpressure_rejections.fetch_add(1, std::memory_order_relaxed);
        }
        return void_result::err(enq.error().code, enq.error().message);
    }
    if (enq.value().crossed_high && on_watermark_) {
        on_watermark_(true);
    }
    flush_send_queue();
    return kcenon::network::ok();
}

void stream_conn::flush_send_queue() {
    if (closed_ || send_in_flight_)
        return;
    const std::size_t cnt = queue_.prepare_write(send_iov_.data(), send_iov_.size());
    if (cnt == 0)
        return;

    send_op_.reset(token_, io_op_kind::send, fd_);
    send_op_.buf = const_cast<void*>(send_iov_[0].buf);
    send_op_.len = send_iov_[0].len;
    send_op_.iov = send_iov_.data();
    send_op_.iov_count = cnt;
    send_in_flight_ = true;
    last_write_ts_ = current_time();
    if (!write_stall_tid_.valid()) {
        arm_write_stall_timer(cfg_.write_stall_timeout);
    }
    if (auto r = backend_->submit(&send_op_); r.is_err()) {
        send_in_flight_ = false;
        queue_.abort_write();
        close(r.error().code);
    }
}

void stream_conn::on_completion(const io_completion& c) {
    if (closed_ || c.token != token_)
        return;

    if (c.kind == io_op_kind::recv) {
        recv_in_flight_ = false;
        if (c.err != 0) {
            cancel_read_idle_timer();
            close(c.err);
            return;
        }
        if (metrics_) {
            metrics_->bytes_received.fetch_add(c.bytes, std::memory_order_relaxed);
        }
        if (on_recv_ && c.bytes > 0) {
            on_recv_(recv_buf_.data(), c.bytes);
        }
        if (!closed_) {
            arm_read_locked();
        }
    } else if (c.kind == io_op_kind::send) {
        send_in_flight_ = false;
        if (c.err != 0) {
            cancel_write_stall_timer();
            close(c.err);
            return;
        }
        if (c.bytes > 0) {
            last_write_ts_ = current_time();
            if (metrics_) {
                metrics_->bytes_sent.fetch_add(c.bytes, std::memory_order_relaxed);
            }
        }
        auto tr = queue_.consume(c.bytes);
        if (tr.crossed_low && on_watermark_) {
            on_watermark_(false);
        }
        flush_send_queue();
    }
}

void stream_conn::arm_write_stall_timer(clock_source::duration delay) {
    if (cfg_.disable_write_stall_timeout || !loop_ || !loop_->clock() || closed_)
        return;
    write_stall_tid_ = loop_->schedule_timer(delay, [this]() {
        write_stall_tid_ = timer_id{};
        if (closed_ || !send_in_flight_)
            return;
        const auto elapsed = current_time() - last_write_ts_;
        if (elapsed >= cfg_.write_stall_timeout) {
            if (metrics_) {
                metrics_->timeouts_fired.fetch_add(1, std::memory_order_relaxed);
            }
            close(error_code::timed_out);
        } else {
            const auto rem = std::chrono::duration_cast<clock_source::duration>(
                cfg_.write_stall_timeout - elapsed);
            arm_write_stall_timer(rem);
        }
    });
}

void stream_conn::cancel_write_stall_timer() {
    if (write_stall_tid_.valid() && loop_) {
        (void)loop_->cancel_timer(write_stall_tid_);
        write_stall_tid_ = timer_id{};
    }
}

void stream_conn::arm_read_idle_timer(clock_source::duration delay) {
    if (cfg_.disable_read_idle_timeout || !loop_ || !loop_->clock() || closed_)
        return;
    read_idle_tid_ = loop_->schedule_timer(delay, [this]() {
        read_idle_tid_ = timer_id{};
        if (closed_ || !recv_in_flight_)
            return;
        const auto elapsed = current_time() - last_read_ts_;
        if (elapsed >= cfg_.read_idle_timeout) {
            if (metrics_) {
                metrics_->timeouts_fired.fetch_add(1, std::memory_order_relaxed);
            }
            close(error_code::timed_out);
        } else {
            const auto rem = std::chrono::duration_cast<clock_source::duration>(
                cfg_.read_idle_timeout - elapsed);
            arm_read_idle_timer(rem);
        }
    });
}

void stream_conn::cancel_read_idle_timer() {
    if (read_idle_tid_.valid() && loop_) {
        (void)loop_->cancel_timer(read_idle_tid_);
        read_idle_tid_ = timer_id{};
    }
}

void stream_conn::close(int reason) {
    if (closed_)
        return;
    closed_ = true;
    cancel_write_stall_timer();
    cancel_read_idle_timer();
    if (recv_in_flight_) {
        backend_->cancel(&recv_op_);
        recv_in_flight_ = false;
    }
    if (send_in_flight_) {
        backend_->cancel(&send_op_);
        send_in_flight_ = false;
    }
    backend_->detach(fd_, token_);
    queue_.clear();
    if (metrics_) {
        metrics_->connections_closed.fetch_add(1, std::memory_order_relaxed);
    }
    if (on_close_) {
        auto cb = std::move(on_close_);
        cb(reason);
    }
}

}  // namespace kcenon::network::internal
