// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Windows IOCP completion-model backend (ISS-107 / WBS-1.4 / ADR-001 / D8)
// Minimum platform: Windows 10/11 (_WIN32_WINNT=0x0A00).
// OVERLAPPED lifetime (REQ-IO-13, REQ-IO-14): every in-flight OVERLAPPED
// wrapper is heap-allocated and freed ONLY when GetQueuedCompletionStatusEx
// dequeues its completion packet, never immediately on cancel().

#include <unordered_map>
#include <vector>

#include "core/io_backend.h"

namespace kcenon::network::internal {

class iocp_backend final : public io_backend {
public:
    iocp_backend();
    ~iocp_backend() override;

    iocp_backend(const iocp_backend&) = delete;
    iocp_backend& operator=(const iocp_backend&) = delete;

    [[nodiscard]] bool valid() const noexcept {
        return iocp_ != nullptr;
    }

    void_result attach(native_socket_t fd, io_token token) override;
    void detach(native_socket_t fd, io_token token) noexcept override;
    void_result submit(io_op* op) override;
    void cancel(io_op* op) noexcept override;
    std::size_t wait(std::chrono::milliseconds timeout, std::vector<io_completion>& out) override;
    void wake() noexcept override;

private:
    void* iocp_{nullptr};  // HANDLE
    std::unordered_map<native_socket_t, io_token> attached_;
    std::vector<io_completion> immediate_ready_;
    std::vector<io_op*> pending_connects_;
    std::size_t immediate_streak_{0};
};

}  // namespace kcenon::network::internal
