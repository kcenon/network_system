// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "transport/listener.h"

#if defined(_WIN32)
    #include <winsock2.h>
#else
    #include <unistd.h>
#endif

namespace kcenon::network::internal {

namespace {
void close_native_socket(native_socket_t fd) noexcept {
    if (fd == invalid_socket)
        return;
#if defined(_WIN32)
    ::closesocket(static_cast<SOCKET>(fd));
#else
    ::close(static_cast<int>(fd));
#endif
}
}  // namespace

result<std::unique_ptr<listener>> listener::create(io_backend* backend, native_socket_t listen_fd,
                                                   io_token token, listener_config cfg,
                                                   runtime_metrics* metrics) {
    if (!backend || listen_fd == invalid_socket) {
        return result<std::unique_ptr<listener>>::err(error_code::invalid_argument,
                                                      "backend and valid listen_fd are required");
    }
    if (cfg.max_connections == 0) {
        return result<std::unique_ptr<listener>>::err(error_code::invalid_argument,
                                                      "max_connections must be > 0 (REQ-SEC-12)");
    }
    if (auto r = backend->attach(listen_fd, token); r.is_err()) {
        return result<std::unique_ptr<listener>>::err(r.error().code, r.error().message);
    }
    std::unique_ptr<listener> l(new listener(backend, listen_fd, token, cfg, metrics));
    return result<std::unique_ptr<listener>>::ok(std::move(l));
}

listener::listener(io_backend* backend, native_socket_t listen_fd, io_token token,
                   listener_config cfg, runtime_metrics* metrics)
    : backend_(backend), fd_(listen_fd), token_(token), cfg_(cfg), metrics_(metrics) {}

listener::~listener() {
    stop();
}

void_result listener::start() {
    if (running_)
        return kcenon::network::ok();
    running_ = true;
    arm_accept();
    return kcenon::network::ok();
}

void listener::stop() {
    if (!running_)
        return;
    running_ = false;
    if (accept_op_) {
        backend_->cancel(accept_op_.get());
        accept_op_.reset();
    }
    backend_->detach(fd_, token_);
}

void listener::arm_accept() {
    if (!running_)
        return;
    accept_op_ = std::make_unique<io_op>();
    accept_op_->token = token_;
    accept_op_->kind = io_op_kind::accept;
    accept_op_->fd = fd_;
    (void)backend_->submit(accept_op_.get());
}

bool listener::try_admit_connection() noexcept {
    std::size_t cur = active_conns_.load(std::memory_order_acquire);
    while (cur < cfg_.max_connections) {
        if (active_conns_.compare_exchange_weak(cur, cur + 1, std::memory_order_acq_rel)) {
            if (metrics_) {
                metrics_->connections_accepted.fetch_add(1, std::memory_order_relaxed);
            }
            return true;
        }
    }
    rejected_conns_.fetch_add(1, std::memory_order_relaxed);
    return false;
}

void listener::notify_connection_closed() noexcept {
    std::size_t cur = active_conns_.load(std::memory_order_acquire);
    while (cur > 0) {
        if (active_conns_.compare_exchange_weak(cur, cur - 1, std::memory_order_acq_rel)) {
            break;
        }
    }
}

void listener::on_completion(const io_completion& c) {
    if (!running_ || c.token != token_ || c.kind != io_op_kind::accept)
        return;
    if (c.err == 0 && c.accepted_fd != invalid_socket) {
        if (try_admit_connection()) {
            if (on_accept_) {
                on_accept_(c.accepted_fd);
            } else {
                close_native_socket(c.accepted_fd);
                notify_connection_closed();
            }
        } else {
            close_native_socket(c.accepted_fd);
        }
    }
    if (running_) {
        arm_accept();
    }
}

}  // namespace kcenon::network::internal
