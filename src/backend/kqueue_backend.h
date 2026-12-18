// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// macOS kqueue completion-model backend (ISS-106 / WBS-1.3 / ADR-001)
// Uses EV_CLEAR edge-triggered notifications + EVFILT_USER cross-thread wake.

#include <unordered_map>
#include <vector>

#include "core/io_backend.h"

namespace kcenon::network::internal {

class kqueue_backend final : public io_backend {
public:
    kqueue_backend();
    ~kqueue_backend() override;

    kqueue_backend(const kqueue_backend&) = delete;
    kqueue_backend& operator=(const kqueue_backend&) = delete;

    [[nodiscard]] bool valid() const noexcept {
        return kq_ >= 0;
    }

    void_result attach(native_socket_t fd, io_token token) override;
    void detach(native_socket_t fd, io_token token) noexcept override;
    void_result submit(io_op* op) override;
    void cancel(io_op* op) noexcept override;
    std::size_t wait(std::chrono::milliseconds timeout, std::vector<io_completion>& out) override;
    void wake() noexcept override;

private:
    static constexpr std::uintptr_t wake_ident = 0x57414B45ULL;

    void try_drive_recv(io_op* op, std::vector<io_completion>& out);
    void try_drive_send(io_op* op, std::vector<io_completion>& out);
    void try_drive_accept(io_op* op, std::vector<io_completion>& out);
    void try_drive_connect(io_op* op, std::vector<io_completion>& out);

    int kq_{-1};
    std::unordered_map<native_socket_t, io_token> attached_;
    std::unordered_map<native_socket_t, io_op*> pending_recv_;
    std::unordered_map<native_socket_t, io_op*> pending_send_;
    std::vector<io_completion> immediate_ready_;
};

}  // namespace kcenon::network::internal
