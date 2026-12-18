// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "backend/epoll_backend.h"

#if defined(__linux__)
    #include <sys/epoll.h>
    #include <sys/eventfd.h>
    #include <sys/socket.h>
    #include <unistd.h>

    #include <cerrno>
    #include <cstdint>

namespace kcenon::network::internal {

namespace {
constexpr std::uint64_t k_wake_tag = 0xFFFFFFFFFFFFFFFFULL;
}  // namespace

epoll_backend::epoll_backend() {
    epfd_ = ::epoll_create1(EPOLL_CLOEXEC);
    wake_fd_ = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (epfd_ >= 0 && wake_fd_ >= 0) {
        struct epoll_event ev{};
        ev.events = EPOLLIN | EPOLLET;
        ev.data.u64 = k_wake_tag;
        if (::epoll_ctl(epfd_, EPOLL_CTL_ADD, wake_fd_, &ev) < 0) {
            ::close(wake_fd_);
            ::close(epfd_);
            wake_fd_ = -1;
            epfd_ = -1;
        }
    }
}

epoll_backend::~epoll_backend() {
    if (wake_fd_ >= 0) {
        ::close(wake_fd_);
        wake_fd_ = -1;
    }
    if (epfd_ >= 0) {
        ::close(epfd_);
        epfd_ = -1;
    }
}

void_result epoll_backend::attach(native_socket_t fd, io_token token) {
    if (!valid() || fd < 0) {
        return void_result::err(error_code::invalid_argument, "invalid epoll or fd");
    }
    struct epoll_event ev{};
    ev.events = EPOLLIN | EPOLLOUT | EPOLLET | EPOLLRDHUP;
    ev.data.fd = static_cast<int>(fd);
    if (::epoll_ctl(epfd_, EPOLL_CTL_ADD, static_cast<int>(fd), &ev) < 0) {
        return void_result::err(error_code::io_error, "epoll_ctl ADD failed");
    }
    attached_[fd] = token;
    return kcenon::network::ok();
}

void epoll_backend::detach(native_socket_t fd, io_token) noexcept {
    if (epfd_ >= 0 && fd >= 0) {
        ::epoll_ctl(epfd_, EPOLL_CTL_DEL, static_cast<int>(fd), nullptr);
    }
    attached_.erase(fd);
    if (auto it = pending_read_.find(fd); it != pending_read_.end()) {
        if (it->second->try_finish(op_state::cancelled)) {
            immediate_ready_.push_back(io_completion{it->second->token, it->second->kind,
                                                     error_code::cancelled, 0, invalid_socket,
                                                     it->second});
        }
        pending_read_.erase(it);
    }
    if (auto it = pending_write_.find(fd); it != pending_write_.end()) {
        if (it->second->try_finish(op_state::cancelled)) {
            immediate_ready_.push_back(io_completion{it->second->token, it->second->kind,
                                                     error_code::cancelled, 0, invalid_socket,
                                                     it->second});
        }
        pending_write_.erase(it);
    }
}

void epoll_backend::try_drive_recv(io_op* op, std::vector<io_completion>& out) {
    ssize_t n = -1;
    if (op->kind == io_op_kind::dgram_recv && op->peer_addr && op->peer_addr_len) {
        socklen_t slen = static_cast<socklen_t>(*op->peer_addr_len);
        n = ::recvfrom(static_cast<int>(op->fd), op->buf, op->len, MSG_DONTWAIT,
                       reinterpret_cast<sockaddr*>(op->peer_addr), &slen);
        if (n >= 0) {
            *op->peer_addr_len = static_cast<std::uint32_t>(slen);
        }
    } else {
        n = ::recv(static_cast<int>(op->fd), op->buf, op->len, MSG_DONTWAIT);
    }
    if (n > 0) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(io_completion{op->token, op->kind, 0, static_cast<std::size_t>(n),
                                        invalid_socket, op});
        }
        pending_read_.erase(op->fd);
    } else if (n == 0 && op->kind == io_op_kind::recv) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(io_completion{op->token, op->kind, error_code::connection_closed, 0,
                                        invalid_socket, op});
        }
        pending_read_.erase(op->fd);
    } else if (n == 0) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(io_completion{op->token, op->kind, 0, 0, invalid_socket, op});
        }
        pending_read_.erase(op->fd);
    } else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(
                io_completion{op->token, op->kind, error_code::io_error, 0, invalid_socket, op});
        }
        pending_read_.erase(op->fd);
    } else {
        pending_read_[op->fd] = op;
    }
}

void epoll_backend::try_drive_send(io_op* op, std::vector<io_completion>& out) {
    ssize_t n = ::send(static_cast<int>(op->fd), op->buf, op->len, MSG_NOSIGNAL | MSG_DONTWAIT);
    if (n >= 0) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(io_completion{op->token, op->kind, 0, static_cast<std::size_t>(n),
                                        invalid_socket, op});
        }
        pending_write_.erase(op->fd);
    } else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(
                io_completion{op->token, op->kind, error_code::io_error, 0, invalid_socket, op});
        }
        pending_write_.erase(op->fd);
    } else {
        pending_write_[op->fd] = op;
    }
}

void epoll_backend::try_drive_accept(io_op* op, std::vector<io_completion>& out) {
    int client =
        ::accept4(static_cast<int>(op->fd), nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC);
    if (client >= 0) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(io_completion{op->token, io_op_kind::accept, 0, 0,
                                        static_cast<native_socket_t>(client), op});
        } else {
            ::close(client);
        }
        pending_read_.erase(op->fd);
    } else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(io_completion{op->token, io_op_kind::accept, error_code::io_error, 0,
                                        invalid_socket, op});
        }
        pending_read_.erase(op->fd);
    } else {
        pending_read_[op->fd] = op;
    }
}

void epoll_backend::try_drive_connect(io_op* op, std::vector<io_completion>& out) {
    int so_err = 0;
    socklen_t len = sizeof(so_err);
    int rc = ::getsockopt(static_cast<int>(op->fd), SOL_SOCKET, SO_ERROR, &so_err, &len);
    const int mapped = (rc == 0 && so_err == 0) ? 0 : error_code::connection_refused;
    if (op->try_finish(op_state::completed)) {
        out.push_back(io_completion{op->token, io_op_kind::connect, mapped, 0, invalid_socket, op});
    }
    pending_write_.erase(op->fd);
}

void_result epoll_backend::submit(io_op* op) {
    if (!op || op->fd < 0) {
        return void_result::err(error_code::invalid_argument, "invalid op");
    }
    switch (op->kind) {
        case io_op_kind::recv:
        case io_op_kind::dgram_recv:
            try_drive_recv(op, immediate_ready_);
            return kcenon::network::ok();
        case io_op_kind::send:
        case io_op_kind::dgram_send:
            try_drive_send(op, immediate_ready_);
            return kcenon::network::ok();
        case io_op_kind::accept:
            try_drive_accept(op, immediate_ready_);
            return kcenon::network::ok();
        case io_op_kind::connect:
            pending_write_[op->fd] = op;
            return kcenon::network::ok();
    }
    return void_result::err(error_code::operation_not_supported, "unsupported op kind");
}

void epoll_backend::cancel(io_op* op) noexcept {
    if (!op)
        return;
    if (auto it = pending_read_.find(op->fd); it != pending_read_.end() && it->second == op) {
        pending_read_.erase(it);
    }
    if (auto it = pending_write_.find(op->fd); it != pending_write_.end() && it->second == op) {
        pending_write_.erase(it);
    }
    if (op->try_finish(op_state::cancelled)) {
        immediate_ready_.push_back(
            io_completion{op->token, op->kind, error_code::cancelled, 0, invalid_socket, op});
    }
}

std::size_t epoll_backend::wait(std::chrono::milliseconds timeout,
                                std::vector<io_completion>& out) {
    const std::size_t before = out.size();
    if (!immediate_ready_.empty()) {
        out.insert(out.end(), immediate_ready_.begin(), immediate_ready_.end());
        immediate_ready_.clear();
        return out.size() - before;
    }

    struct epoll_event events[64]{};
    int n = ::epoll_wait(epfd_, events, 64, static_cast<int>(timeout.count()));
    if (n <= 0) {
        return 0;
    }

    for (int i = 0; i < n; ++i) {
        if (events[i].data.u64 == k_wake_tag) {
            std::uint64_t val = 0;
            while (::read(wake_fd_, &val, sizeof(val)) > 0) {
            }
            continue;
        }
        const auto fd = static_cast<native_socket_t>(events[i].data.fd);
        const std::uint32_t mask = events[i].events;

        if ((mask & (EPOLLIN | EPOLLRDHUP | EPOLLHUP | EPOLLERR)) != 0) {
            if (auto it = pending_read_.find(fd); it != pending_read_.end()) {
                io_op* op = it->second;
                if (op->kind == io_op_kind::accept) {
                    try_drive_accept(op, out);
                } else {
                    try_drive_recv(op, out);
                }
            }
        }
        if ((mask & (EPOLLOUT | EPOLLHUP | EPOLLERR)) != 0) {
            if (auto it = pending_write_.find(fd); it != pending_write_.end()) {
                io_op* op = it->second;
                if (op->kind == io_op_kind::connect) {
                    try_drive_connect(op, out);
                } else {
                    try_drive_send(op, out);
                }
            }
        }
    }
    return out.size() - before;
}

void epoll_backend::wake() noexcept {
    if (wake_fd_ < 0)
        return;
    std::uint64_t one = 1;
    (void)::write(wake_fd_, &one, sizeof(one));
}

}  // namespace kcenon::network::internal
#endif
