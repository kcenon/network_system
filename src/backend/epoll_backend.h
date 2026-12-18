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
    void try_drive_recv(io_op* op, std::vector<io_completion>& out);
    void try_drive_send(io_op* op, std::vector<io_completion>& out);
    void try_drive_accept(io_op* op, std::vector<io_completion>& out);
    void try_drive_connect(io_op* op, std::vector<io_completion>& out);

    int epfd_{-1};
    int wake_fd_{-1};
    std::unordered_map<native_socket_t, io_token> attached_;
    std::unordered_map<native_socket_t, io_op*> pending_read_;
    std::unordered_map<native_socket_t, io_op*> pending_write_;
    std::vector<io_completion> immediate_ready_;
};

}  // namespace kcenon::network::internal
