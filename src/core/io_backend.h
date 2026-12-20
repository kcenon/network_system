// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Internal completion-model io_backend interface (ADR-001, ADR-004, ADR-011)
// Private header: NEVER installed (REQ-TST-09, ADR-046 section 4).

#include <kcenon/network/result.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace kcenon::network::internal {

using native_socket_t = std::intptr_t;
inline constexpr native_socket_t invalid_socket = -1;

struct io_token {
    std::uint32_t slot{0};
    std::uint32_t generation{0};

    [[nodiscard]] constexpr std::uint64_t pack() const noexcept {
        return (static_cast<std::uint64_t>(generation) << 32) | slot;
    }

    [[nodiscard]] static constexpr io_token unpack(std::uint64_t raw) noexcept {
        return io_token{
            static_cast<std::uint32_t>(raw & 0xFFFFFFFFULL),
            static_cast<std::uint32_t>(raw >> 32),
        };
    }

    bool operator==(const io_token&) const noexcept = default;
};

enum class io_op_kind : std::uint8_t {
    accept,
    connect,
    recv,
    send,
    dgram_recv,
    dgram_send,
};

enum class op_state : std::uint8_t {
    pending = 0,
    completed = 1,
    cancelled = 2,
};

struct io_completion {
    io_token token{};
    io_op_kind kind{io_op_kind::recv};
    int err{0};  // 0 on success, error_code::* otherwise
    std::size_t bytes{0};
    native_socket_t accepted_fd{invalid_socket};
    void* op_ptr{nullptr};
};

struct io_iovec {
    const void* buf{nullptr};
    std::size_t len{0};
};

// Every submitted op transitions atomically via CAS exactly once (REQ-RT-11, ADR-003 section 8).
struct io_op {
    static constexpr std::size_t max_iov = 16;

    io_token token{};
    io_op_kind kind{io_op_kind::recv};
    native_socket_t fd{invalid_socket};
    void* buf{nullptr};
    std::size_t len{0};
    void* peer_addr{nullptr};  // Optional sockaddr_storage* for dgram_recv
    std::uint32_t* peer_addr_len{nullptr};
    std::atomic<op_state> state{op_state::pending};
    const io_iovec* iov{nullptr};
    std::size_t iov_count{0};

    void reset(io_token tok, io_op_kind k, native_socket_t f) noexcept {
        token = tok;
        kind = k;
        fd = f;
        buf = nullptr;
        len = 0;
        peer_addr = nullptr;
        peer_addr_len = nullptr;
        state.store(op_state::pending, std::memory_order_relaxed);
        iov = nullptr;
        iov_count = 0;
    }

    [[nodiscard]] bool try_finish(op_state target) noexcept {
        op_state expected = op_state::pending;
        return state.compare_exchange_strong(expected, target, std::memory_order_acq_rel);
    }
};

class io_backend {
public:
    virtual ~io_backend() = default;

    virtual void_result attach(native_socket_t fd, io_token token) = 0;
    virtual void detach(native_socket_t fd, io_token token) noexcept = 0;
    virtual void_result submit(io_op* op) = 0;
    virtual void cancel(io_op* op) noexcept = 0;
    virtual std::size_t wait(std::chrono::milliseconds timeout,
                             std::vector<io_completion>& out) = 0;
    virtual void wake() noexcept = 0;
};

}  // namespace kcenon::network::internal
