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
    recv_op_ = std::make_unique<io_op>();
    recv_op_->token = token_;
    recv_op_->kind = io_op_kind::recv;
    recv_op_->fd = fd_;
    recv_op_->buf = recv_buf_.data();
    recv_op_->len = recv_buf_.size();
    recv_in_flight_ = true;
    arm_read_idle_timer();
    if (auto r = backend_->submit(recv_op_.get()); r.is_err()) {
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
    if (closed_ || send_in_flight_ || !queue_.has_pending())
        return;
    active_send_buf_ = queue_.peek_front();
    if (active_send_buf_.empty())
        return;

    send_op_ = std::make_unique<io_op>();
    send_op_->token = token_;
    send_op_->kind = io_op_kind::send;
    send_op_->fd = fd_;
    send_op_->buf = active_send_buf_.data();
    send_op_->len = active_send_buf_.size();
    send_in_flight_ = true;
    arm_write_stall_timer();
    if (auto r = backend_->submit(send_op_.get()); r.is_err()) {
        send_in_flight_ = false;
        close(r.error().code);
    }
}

void stream_conn::on_completion(const io_completion& c) {
    if (closed_ || c.token != token_)
        return;

    if (c.kind == io_op_kind::recv) {
        recv_in_flight_ = false;
        cancel_read_idle_timer();
        if (c.err != 0) {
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
        cancel_write_stall_timer();
        if (c.err != 0) {
            close(c.err);
            return;
        }
        if (metrics_) {
            metrics_->bytes_sent.fetch_add(c.bytes, std::memory_order_relaxed);
        }
        auto tr = queue_.consume(c.bytes);
        if (tr.crossed_low && on_watermark_) {
            on_watermark_(false);
        }
        flush_send_queue();
    }
}

void stream_conn::arm_write_stall_timer() {
    cancel_write_stall_timer();
    if (cfg_.disable_write_stall_timeout || !loop_)
        return;
    write_stall_tid_ = loop_->schedule_timer(cfg_.write_stall_timeout, [this]() {
        if (!closed_ && send_in_flight_) {
            if (metrics_) {
                metrics_->timeouts_fired.fetch_add(1, std::memory_order_relaxed);
            }
            close(error_code::timed_out);
        }
    });
}

void stream_conn::cancel_write_stall_timer() {
    if (write_stall_tid_.valid() && loop_) {
        (void)loop_->cancel_timer(write_stall_tid_);
        write_stall_tid_ = timer_id{};
    }
}

void stream_conn::arm_read_idle_timer() {
    cancel_read_idle_timer();
    if (cfg_.disable_read_idle_timeout || !loop_)
        return;
    read_idle_tid_ = loop_->schedule_timer(cfg_.read_idle_timeout, [this]() {
        if (!closed_ && recv_in_flight_) {
            if (metrics_) {
                metrics_->timeouts_fired.fetch_add(1, std::memory_order_relaxed);
            }
            close(error_code::timed_out);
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
    if (recv_in_flight_ && recv_op_) {
        backend_->cancel(recv_op_.get());
        recv_in_flight_ = false;
    }
    if (send_in_flight_ && send_op_) {
        backend_->cancel(send_op_.get());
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
