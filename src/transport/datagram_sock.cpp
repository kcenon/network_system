// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "transport/datagram_sock.h"

namespace kcenon::network::internal {

result<std::unique_ptr<datagram_sock>> datagram_sock::create(io_backend* backend,
                                                             native_socket_t fd, io_token token,
                                                             datagram_config cfg) {
    if (!backend || fd == invalid_socket) {
        return result<std::unique_ptr<datagram_sock>>::err(error_code::invalid_argument,
                                                           "backend and valid fd are required");
    }
    if (cfg.max_datagram_size == 0 || cfg.max_datagram_size > 65507) {
        return result<std::unique_ptr<datagram_sock>>::err(
            error_code::invalid_argument, "max_datagram_size must be in [1, 65507]");
    }
    if (auto r = backend->attach(fd, token); r.is_err()) {
        return result<std::unique_ptr<datagram_sock>>::err(r.error().code, r.error().message);
    }
    std::unique_ptr<datagram_sock> sock(new datagram_sock(backend, fd, token, cfg));
    return result<std::unique_ptr<datagram_sock>>::ok(std::move(sock));
}

datagram_sock::datagram_sock(io_backend* backend, native_socket_t fd, io_token token,
                             datagram_config cfg)
    : backend_(backend), fd_(fd), token_(token), cfg_(cfg), recv_buf_(cfg.max_datagram_size) {}

datagram_sock::~datagram_sock() {
    close();
}

void_result datagram_sock::start_read() {
    if (closed_) {
        return void_result::err(error_code::connection_closed, "datagram socket is closed");
    }
    arm_recv();
    return kcenon::network::ok();
}

void datagram_sock::arm_recv() {
    if (closed_ || recv_in_flight_)
        return;
    recv_op_ = std::make_unique<io_op>();
    recv_op_->token = token_;
    recv_op_->kind = io_op_kind::dgram_recv;
    recv_op_->fd = fd_;
    recv_op_->buf = recv_buf_.data();
    recv_op_->len = recv_buf_.size();
    recv_in_flight_ = true;
    (void)backend_->submit(recv_op_.get());
}

void_result datagram_sock::send_datagram(std::vector<std::uint8_t> payload) {
    if (closed_) {
        return void_result::err(error_code::connection_closed, "datagram socket is closed");
    }
    if (payload.empty() || payload.size() > cfg_.max_datagram_size) {
        return void_result::err(error_code::invalid_argument, "datagram payload size out of range");
    }
    send_buf_ = std::move(payload);
    send_op_ = std::make_unique<io_op>();
    send_op_->token = token_;
    send_op_->kind = io_op_kind::dgram_send;
    send_op_->fd = fd_;
    send_op_->buf = send_buf_.data();
    send_op_->len = send_buf_.size();
    return backend_->submit(send_op_.get());
}

void datagram_sock::on_completion(const io_completion& c) {
    if (closed_ || c.token != token_)
        return;
    if (c.kind == io_op_kind::dgram_recv) {
        recv_in_flight_ = false;
        if (c.err == 0 && on_recv_) {
            on_recv_(recv_buf_.data(), c.bytes);
        }
        if (!closed_) {
            arm_recv();
        }
    }
}

void datagram_sock::close() {
    if (closed_)
        return;
    closed_ = true;
    if (recv_in_flight_ && recv_op_) {
        backend_->cancel(recv_op_.get());
        recv_in_flight_ = false;
    }
    if (send_op_) {
        backend_->cancel(send_op_.get());
    }
    backend_->detach(fd_, token_);
}

}  // namespace kcenon::network::internal
