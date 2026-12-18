// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "backend/kqueue_backend.h"

#if defined(__APPLE__)
    #include <fcntl.h>
    #include <sys/event.h>
    #include <sys/socket.h>
    #include <unistd.h>

    #include <cerrno>

namespace kcenon::network::internal {

kqueue_backend::kqueue_backend() {
    kq_ = ::kqueue();
    if (kq_ >= 0) {
        struct kevent ev{};
        EV_SET(&ev, wake_ident, EVFILT_USER, EV_ADD | EV_CLEAR, 0, 0, nullptr);
        ::kevent(kq_, &ev, 1, nullptr, 0, nullptr);
    }
}

kqueue_backend::~kqueue_backend() {
    if (kq_ >= 0) {
        ::close(kq_);
        kq_ = -1;
    }
}

void_result kqueue_backend::attach(native_socket_t fd, io_token token) {
    if (kq_ < 0 || fd < 0) {
        return void_result::err(error_code::invalid_argument, "invalid kqueue or fd");
    }
    struct kevent evs[2]{};
    void* udata = reinterpret_cast<void*>(static_cast<std::uintptr_t>(token.pack()));
    EV_SET(&evs[0], static_cast<std::uintptr_t>(fd), EVFILT_READ, EV_ADD | EV_CLEAR, 0, 0, udata);
    EV_SET(&evs[1], static_cast<std::uintptr_t>(fd), EVFILT_WRITE, EV_ADD | EV_CLEAR, 0, 0, udata);
    if (::kevent(kq_, evs, 2, nullptr, 0, nullptr) < 0) {
        return void_result::err(error_code::io_error, "kevent attach failed");
    }
    attached_[fd] = token;
    return kcenon::network::ok();
}

void kqueue_backend::detach(native_socket_t fd, io_token) noexcept {
    if (kq_ >= 0 && fd >= 0) {
        struct kevent evs[2]{};
        EV_SET(&evs[0], static_cast<std::uintptr_t>(fd), EVFILT_READ, EV_DELETE, 0, 0, nullptr);
        EV_SET(&evs[1], static_cast<std::uintptr_t>(fd), EVFILT_WRITE, EV_DELETE, 0, 0, nullptr);
        ::kevent(kq_, evs, 2, nullptr, 0, nullptr);
    }
    attached_.erase(fd);
    if (auto it = pending_recv_.find(fd); it != pending_recv_.end()) {
        if (it->second->try_finish(op_state::cancelled)) {
            immediate_ready_.push_back(io_completion{it->second->token, io_op_kind::recv,
                                                     error_code::cancelled, 0, invalid_socket,
                                                     it->second});
        }
        pending_recv_.erase(it);
    }
    if (auto it = pending_send_.find(fd); it != pending_send_.end()) {
        if (it->second->try_finish(op_state::cancelled)) {
            immediate_ready_.push_back(io_completion{it->second->token, io_op_kind::send,
                                                     error_code::cancelled, 0, invalid_socket,
                                                     it->second});
        }
        pending_send_.erase(it);
    }
}

void kqueue_backend::try_drive_recv(io_op* op, std::vector<io_completion>& out) {
    ssize_t n = -1;
    if (op->kind == io_op_kind::dgram_recv && op->peer_addr && op->peer_addr_len) {
        socklen_t slen = static_cast<socklen_t>(*op->peer_addr_len);
        n = ::recvfrom(static_cast<int>(op->fd), op->buf, op->len, 0,
                       reinterpret_cast<sockaddr*>(op->peer_addr), &slen);
        if (n >= 0) {
            *op->peer_addr_len = static_cast<std::uint32_t>(slen);
        }
    } else {
        n = ::recv(static_cast<int>(op->fd), op->buf, op->len, 0);
    }
    if (n > 0) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(io_completion{op->token, op->kind, 0, static_cast<std::size_t>(n),
                                        invalid_socket, op});
        }
        pending_recv_.erase(op->fd);
    } else if (n == 0 && op->kind == io_op_kind::recv) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(io_completion{op->token, op->kind, error_code::connection_closed, 0,
                                        invalid_socket, op});
        }
        pending_recv_.erase(op->fd);
    } else if (n == 0) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(io_completion{op->token, op->kind, 0, 0, invalid_socket, op});
        }
        pending_recv_.erase(op->fd);
    } else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(
                io_completion{op->token, op->kind, error_code::io_error, 0, invalid_socket, op});
        }
        pending_recv_.erase(op->fd);
    } else {
        pending_recv_[op->fd] = op;
    }
}

void kqueue_backend::try_drive_send(io_op* op, std::vector<io_completion>& out) {
    ssize_t n = ::send(static_cast<int>(op->fd), op->buf, op->len, 0);
    if (n >= 0) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(io_completion{op->token, op->kind, 0, static_cast<std::size_t>(n),
                                        invalid_socket, op});
        }
        pending_send_.erase(op->fd);
    } else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(
                io_completion{op->token, op->kind, error_code::io_error, 0, invalid_socket, op});
        }
        pending_send_.erase(op->fd);
    } else {
        pending_send_[op->fd] = op;
    }
}

void kqueue_backend::try_drive_accept(io_op* op, std::vector<io_completion>& out) {
    // macOS lacks accept4 (ASM-06): set O_NONBLOCK, FD_CLOEXEC, SO_NOSIGPIPE (ASM-05).
    int client = ::accept(static_cast<int>(op->fd), nullptr, nullptr);
    if (client >= 0) {
        int fl = ::fcntl(client, F_GETFL, 0);
        if (fl >= 0) {
            (void)::fcntl(client, F_SETFL, fl | O_NONBLOCK);
        }
        (void)::fcntl(client, F_SETFD, FD_CLOEXEC);
        int one = 1;
        (void)::setsockopt(client, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
        if (op->try_finish(op_state::completed)) {
            out.push_back(io_completion{op->token, io_op_kind::accept, 0, 0,
                                        static_cast<native_socket_t>(client), op});
        } else {
            ::close(client);
        }
        pending_recv_.erase(op->fd);
    } else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(io_completion{op->token, io_op_kind::accept, error_code::io_error, 0,
                                        invalid_socket, op});
        }
        pending_recv_.erase(op->fd);
    } else {
        pending_recv_[op->fd] = op;
    }
}

void kqueue_backend::try_drive_connect(io_op* op, std::vector<io_completion>& out) {
    int so_err = 0;
    socklen_t len = sizeof(so_err);
    int rc = ::getsockopt(static_cast<int>(op->fd), SOL_SOCKET, SO_ERROR, &so_err, &len);
    const int mapped = (rc == 0 && so_err == 0) ? 0 : error_code::connection_refused;
    if (op->try_finish(op_state::completed)) {
        out.push_back(io_completion{op->token, io_op_kind::connect, mapped, 0, invalid_socket, op});
    }
    pending_send_.erase(op->fd);
}

void_result kqueue_backend::submit(io_op* op) {
    if (!op || op->fd < 0) {
        return void_result::err(error_code::invalid_argument, "invalid op");
    }
    if (op->kind == io_op_kind::recv || op->kind == io_op_kind::dgram_recv) {
        try_drive_recv(op, immediate_ready_);
        return kcenon::network::ok();
    }
    if (op->kind == io_op_kind::send || op->kind == io_op_kind::dgram_send) {
        try_drive_send(op, immediate_ready_);
        return kcenon::network::ok();
    }
    if (op->kind == io_op_kind::accept) {
        try_drive_accept(op, immediate_ready_);
        return kcenon::network::ok();
    }
    if (op->kind == io_op_kind::connect) {
        pending_send_[op->fd] = op;
        return kcenon::network::ok();
    }
    return void_result::err(error_code::operation_not_supported, "unsupported op kind");
}

void kqueue_backend::cancel(io_op* op) noexcept {
    if (!op)
        return;
    if (auto it = pending_recv_.find(op->fd); it != pending_recv_.end() && it->second == op) {
        pending_recv_.erase(it);
    }
    if (auto it = pending_send_.find(op->fd); it != pending_send_.end() && it->second == op) {
        pending_send_.erase(it);
    }
    if (op->try_finish(op_state::cancelled)) {
        immediate_ready_.push_back(
            io_completion{op->token, op->kind, error_code::cancelled, 0, invalid_socket, op});
    }
}

std::size_t kqueue_backend::wait(std::chrono::milliseconds timeout,
                                 std::vector<io_completion>& out) {
    const std::size_t before = out.size();
    if (!immediate_ready_.empty()) {
        out.insert(out.end(), immediate_ready_.begin(), immediate_ready_.end());
        immediate_ready_.clear();
        return out.size() - before;
    }

    struct kevent events[64]{};
    struct timespec ts{};
    ts.tv_sec = static_cast<time_t>(timeout.count() / 1000);
    ts.tv_nsec = static_cast<long>((timeout.count() % 1000) * 1000000L);

    int n = ::kevent(kq_, nullptr, 0, events, 64, &ts);
    if (n <= 0) {
        return 0;
    }

    for (int i = 0; i < n; ++i) {
        const auto& ev = events[i];
        if (ev.filter == EVFILT_USER && ev.ident == wake_ident) {
            continue;
        }
        const auto fd = static_cast<native_socket_t>(ev.ident);
        if (ev.filter == EVFILT_READ) {
            if (auto it = pending_recv_.find(fd); it != pending_recv_.end()) {
                if (it->second->kind == io_op_kind::accept) {
                    try_drive_accept(it->second, out);
                } else {
                    try_drive_recv(it->second, out);
                }
            }
        } else if (ev.filter == EVFILT_WRITE) {
            if (auto it = pending_send_.find(fd); it != pending_send_.end()) {
                if (it->second->kind == io_op_kind::connect) {
                    try_drive_connect(it->second, out);
                } else {
                    try_drive_send(it->second, out);
                }
            }
        }
    }
    return out.size() - before;
}

void kqueue_backend::wake() noexcept {
    if (kq_ < 0)
        return;
    struct kevent trig{};
    EV_SET(&trig, wake_ident, EVFILT_USER, 0, NOTE_TRIGGER, 0, nullptr);
    ::kevent(kq_, &trig, 1, nullptr, 0, nullptr);
}

}  // namespace kcenon::network::internal
#endif
