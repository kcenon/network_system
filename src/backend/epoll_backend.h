// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Linux epoll completion-model backend (ISS-105 / WBS-1.2 / ADR-001)
// Edge-triggered epoll (EPOLLET | EPOLLRDHUP) + eventfd cross-thread wake.
// Minimum kernel: Linux 5.4+ (ASM-08: epoll_create1, eventfd2, accept4).

#include <unordered_map>
#include <vector>

#include "core/io_backend.h"

namespace kcenon::network::internal {

class epoll_backend final : public io_backend {
public:
    epoll_backend();
    ~epoll_backend() override;

    epoll_backend(const epoll_backend&) = delete;
    epoll_backend& operator=(const epoll_backend&) = delete;

    [[nodiscard]] bool valid() const noexcept {
        return epfd_ >= 0 && wake_fd_ >= 0;
    }

    void_result attach(native_socket_t fd, io_token token) override;
    void detach(native_socket_t fd, io_token token) noexcept override;
    void_result submit(io_op* op) override;
    void cancel(io_op* op) noexcept override;
    std::size_t wait(std::chrono::milliseconds timeout, std::vector<io_completion>& out) override;
    void wake() noexcept override;

private:
    struct fd_slots {
        io_op* read_op{nullptr};
        io_op* write_op{nullptr};
    };

    static constexpr native_socket_t k_dense_fd_limit = 65536;

    fd_slots* find_slots(native_socket_t fd) noexcept;
    fd_slots& ensure_slots(native_socket_t fd);
    void set_read_op(fd_slots& s, io_op* op) noexcept;
    void set_write_op(fd_slots& s, io_op* op) noexcept;

    void try_drive_recv(io_op* op, fd_slots& slots, std::vector<io_completion>& out);
    void try_drive_send(io_op* op, fd_slots& slots, std::vector<io_completion>& out);
    void try_drive_accept(io_op* op, fd_slots& slots, std::vector<io_completion>& out);
    void try_drive_connect(io_op* op, fd_slots& slots, std::vector<io_completion>& out);

    int epfd_{-1};
    int wake_fd_{-1};
    std::vector<fd_slots> dense_slots_;
    std::unordered_map<native_socket_t, fd_slots> overflow_slots_;
    std::size_t pending_op_count_{0};
    std::vector<io_completion> immediate_ready_;
};

}  // namespace kcenon::network::internal
