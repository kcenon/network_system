// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include "backend/kqueue_backend.h"

#if defined(__APPLE__)
    #include <fcntl.h>
    #include <sys/event.h>
    #include <sys/socket.h>
    #include <sys/uio.h>
    #include <unistd.h>

    #include <cerrno>

namespace kcenon::network::internal {

kqueue_backend::fd_slots* kqueue_backend::find_slots(native_socket_t fd) noexcept {
    if (fd >= 0 && fd < k_dense_fd_limit) {
        const auto idx = static_cast<std::size_t>(fd);
        return (idx < dense_slots_.size()) ? &dense_slots_[idx] : nullptr;
    }
    auto it = overflow_slots_.find(fd);
    return (it != overflow_slots_.end()) ? &it->second : nullptr;
}

kqueue_backend::fd_slots& kqueue_backend::ensure_slots(native_socket_t fd) {
    if (fd >= 0 && fd < k_dense_fd_limit) {
        const auto idx = static_cast<std::size_t>(fd);
        if (idx >= dense_slots_.size()) {
            dense_slots_.resize(idx + 1);
        }
        return dense_slots_[idx];
    }
    return overflow_slots_[fd];
}

void kqueue_backend::set_read_op(fd_slots& s, io_op* op) noexcept {
    if (s.read_op == nullptr && op != nullptr) {
        ++pending_op_count_;
    } else if (s.read_op != nullptr && op == nullptr) {
        --pending_op_count_;
    }
    s.read_op = op;
}

void kqueue_backend::set_write_op(fd_slots& s, io_op* op) noexcept {
    if (s.write_op == nullptr && op != nullptr) {
        ++pending_op_count_;
    } else if (s.write_op != nullptr && op == nullptr) {
        --pending_op_count_;
    }
    s.write_op = op;
}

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
    (void)ensure_slots(fd);
    return kcenon::network::ok();
}

void kqueue_backend::detach(native_socket_t fd, io_token) noexcept {
    if (kq_ >= 0 && fd >= 0) {
        struct kevent evs[2]{};
        EV_SET(&evs[0], static_cast<std::uintptr_t>(fd), EVFILT_READ, EV_DELETE, 0, 0, nullptr);
        EV_SET(&evs[1], static_cast<std::uintptr_t>(fd), EVFILT_WRITE, EV_DELETE, 0, 0, nullptr);
        ::kevent(kq_, evs, 2, nullptr, 0, nullptr);
    }
    if (fd_slots* slots = find_slots(fd)) {
        if (io_op* op = slots->read_op) {
            if (op->try_finish(op_state::cancelled)) {
                immediate_ready_.push_back(io_completion{op->token, op->kind, error_code::cancelled,
                                                         0, invalid_socket, op});
            }
            set_read_op(*slots, nullptr);
        }
        if (io_op* op = slots->write_op) {
            if (op->try_finish(op_state::cancelled)) {
                immediate_ready_.push_back(io_completion{op->token, op->kind, error_code::cancelled,
                                                         0, invalid_socket, op});
            }
            set_write_op(*slots, nullptr);
        }
        if (fd >= k_dense_fd_limit) {
            overflow_slots_.erase(fd);
        }
    }
}

void kqueue_backend::try_drive_recv(io_op* op, fd_slots& slots, std::vector<io_completion>& out) {
    ssize_t n = -1;
    if (op->kind == io_op_kind::dgram_recv && op->peer_addr && op->peer_addr_len) {
        socklen_t slen = static_cast<socklen_t>(*op->peer_addr_len);
        do {
            n = ::recvfrom(static_cast<int>(op->fd), op->buf, op->len, 0,
                           reinterpret_cast<sockaddr*>(op->peer_addr), &slen);
        } while (n < 0 && errno == EINTR);
        if (n >= 0) {
            *op->peer_addr_len = static_cast<std::uint32_t>(slen);
        }
    } else {
        do {
            n = ::recv(static_cast<int>(op->fd), op->buf, op->len, 0);
        } while (n < 0 && errno == EINTR);
    }
    if (n > 0) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(io_completion{op->token, op->kind, 0, static_cast<std::size_t>(n),
                                        invalid_socket, op});
        }
        set_read_op(slots, nullptr);
    } else if (n == 0 && op->kind == io_op_kind::recv) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(io_completion{op->token, op->kind, error_code::connection_closed, 0,
                                        invalid_socket, op});
        }
        set_read_op(slots, nullptr);
    } else if (n == 0) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(io_completion{op->token, op->kind, 0, 0, invalid_socket, op});
        }
        set_read_op(slots, nullptr);
    } else if (errno != EAGAIN && errno != EWOULDBLOCK) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(
                io_completion{op->token, op->kind, error_code::io_error, 0, invalid_socket, op});
        }
        set_read_op(slots, nullptr);
    } else {
        set_read_op(slots, op);
    }
}

void kqueue_backend::try_drive_send(io_op* op, fd_slots& slots, std::vector<io_completion>& out) {
    ssize_t n = -1;
    if (op->iov && op->iov_count > 1) {
        struct iovec iovecs[io_op::max_iov]{};
        const std::size_t cnt =
            (op->iov_count < io_op::max_iov) ? op->iov_count : io_op::max_iov;
        for (std::size_t i = 0; i < cnt; ++i) {
            iovecs[i].iov_base = const_cast<void*>(op->iov[i].buf);
            iovecs[i].iov_len = op->iov[i].len;
        }
        do {
            n = ::writev(static_cast<int>(op->fd), iovecs, static_cast<int>(cnt));
        } while (n < 0 && errno == EINTR);
    } else {
        const void* buf_ptr = (op->iov && op->iov_count == 1) ? op->iov[0].buf : op->buf;
        const std::size_t buf_len = (op->iov && op->iov_count == 1) ? op->iov[0].len : op->len;
        do {
            n = ::send(static_cast<int>(op->fd), buf_ptr, buf_len, 0);
        } while (n < 0 && errno == EINTR);
    }
    if (n >= 0) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(io_completion{op->token, op->kind, 0, static_cast<std::size_t>(n),
                                        invalid_socket, op});
        }
        set_write_op(slots, nullptr);
    } else if (errno != EAGAIN && errno != EWOULDBLOCK) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(
                io_completion{op->token, op->kind, error_code::io_error, 0, invalid_socket, op});
        }
        set_write_op(slots, nullptr);
    } else {
        set_write_op(slots, op);
    }
}

void kqueue_backend::try_drive_accept(io_op* op, fd_slots& slots,
                                      std::vector<io_completion>& out) {
    // macOS lacks accept4 (ASM-06): set O_NONBLOCK, FD_CLOEXEC, SO_NOSIGPIPE (ASM-05).
    int client = -1;
    do {
        client = ::accept(static_cast<int>(op->fd), nullptr, nullptr);
    } while (client < 0 && errno == EINTR);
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
        set_read_op(slots, nullptr);
    } else if (errno != EAGAIN && errno != EWOULDBLOCK) {
        if (op->try_finish(op_state::completed)) {
            out.push_back(io_completion{op->token, io_op_kind::accept, error_code::io_error, 0,
                                        invalid_socket, op});
        }
        set_read_op(slots, nullptr);
    } else {
        set_read_op(slots, op);
    }
}

void kqueue_backend::try_drive_connect(io_op* op, fd_slots& slots,
                                       std::vector<io_completion>& out) {
    int so_err = 0;
    socklen_t len = sizeof(so_err);
    int rc = ::getsockopt(static_cast<int>(op->fd), SOL_SOCKET, SO_ERROR, &so_err, &len);
    const int mapped = (rc == 0 && so_err == 0) ? 0 : error_code::connection_refused;
    if (op->try_finish(op_state::completed)) {
        out.push_back(io_completion{op->token, io_op_kind::connect, mapped, 0, invalid_socket, op});
    }
    set_write_op(slots, nullptr);
}

void_result kqueue_backend::submit(io_op* op) {
    if (!op || op->fd < 0) {
        return void_result::err(error_code::invalid_argument, "invalid op");
    }
    fd_slots& slots = ensure_slots(op->fd);
    if (op->kind == io_op_kind::recv || op->kind == io_op_kind::dgram_recv) {
        try_drive_recv(op, slots, immediate_ready_);
        return kcenon::network::ok();
    }
    if (op->kind == io_op_kind::send || op->kind == io_op_kind::dgram_send) {
        try_drive_send(op, slots, immediate_ready_);
        return kcenon::network::ok();
    }
    if (op->kind == io_op_kind::accept) {
        try_drive_accept(op, slots, immediate_ready_);
        return kcenon::network::ok();
    }
    if (op->kind == io_op_kind::connect) {
        set_write_op(slots, op);
        return kcenon::network::ok();
    }
    return void_result::err(error_code::operation_not_supported, "unsupported op kind");
}

void kqueue_backend::cancel(io_op* op) noexcept {
    if (!op)
        return;
    if (fd_slots* slots = find_slots(op->fd)) {
        if (slots->read_op == op) {
            set_read_op(*slots, nullptr);
        }
        if (slots->write_op == op) {
            set_write_op(*slots, nullptr);
        }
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
        if (pending_op_count_ == 0) {
            return out.size() - before;
        }
        timeout = std::chrono::milliseconds(0);
    }

    struct kevent events[64]{};
    struct timespec ts{};
    ts.tv_sec = static_cast<time_t>(timeout.count() / 1000);
    ts.tv_nsec = static_cast<long>((timeout.count() % 1000) * 1000000L);

    int n = ::kevent(kq_, nullptr, 0, events, 64, &ts);
    if (n <= 0) {
        return out.size() - before;
    }

    for (int i = 0; i < n; ++i) {
        const auto& ev = events[i];
        if (ev.filter == EVFILT_USER && ev.ident == wake_ident) {
            continue;
        }
        const auto fd = static_cast<native_socket_t>(ev.ident);
        fd_slots* slots = find_slots(fd);
        if (!slots) {
            continue;
        }
        if (ev.filter == EVFILT_READ) {
            if (io_op* op = slots->read_op) {
                if (op->kind == io_op_kind::accept) {
                    try_drive_accept(op, *slots, out);
                } else {
                    try_drive_recv(op, *slots, out);
                }
            }
        } else if (ev.filter == EVFILT_WRITE) {
            if (io_op* op = slots->write_op) {
                if (op->kind == io_op_kind::connect) {
                    try_drive_connect(op, *slots, out);
                } else {
                    try_drive_send(op, *slots, out);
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
