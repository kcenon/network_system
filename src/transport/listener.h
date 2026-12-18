// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Async listener with max_connections cap (ISS-118 / WBS-1.15 / REQ-SEC-12)

#include <kcenon/network/observability.h>
#include <kcenon/network/result.h>

#include <atomic>
#include <cstddef>
#include <functional>
#include <memory>

#include "core/io_backend.h"

namespace kcenon::network::internal {

struct listener_config {
    std::size_t max_connections{1024};  // 0 is invalid (REQ-SEC-12)
};

class listener {
public:
    using accept_callback_t = std::function<void(native_socket_t accepted_fd)>;

    [[nodiscard]] static result<std::unique_ptr<listener>> create(
        io_backend* backend, native_socket_t listen_fd, io_token token, listener_config cfg = {},
        runtime_metrics* metrics = nullptr);

    ~listener();

    listener(const listener&) = delete;
    listener& operator=(const listener&) = delete;

    void set_accept_callback(accept_callback_t cb) {
        on_accept_ = std::move(cb);
    }
    [[nodiscard]] void_result start();
    void stop();

    void on_completion(const io_completion& c);
    void notify_connection_closed() noexcept;

    [[nodiscard]] std::size_t active_connections() const noexcept {
        return active_conns_.load(std::memory_order_acquire);
    }
    [[nodiscard]] std::size_t rejected_connections() const noexcept {
        return rejected_conns_.load(std::memory_order_acquire);
    }
    [[nodiscard]] std::size_t max_connections() const noexcept {
        return cfg_.max_connections;
    }

    // Gate check usable both from OS accept completions and simulation tests
    [[nodiscard]] bool try_admit_connection() noexcept;

private:
    listener(io_backend* backend, native_socket_t listen_fd, io_token token, listener_config cfg,
             runtime_metrics* metrics);

    void arm_accept();

    io_backend* backend_;
    native_socket_t fd_;
    io_token token_;
    listener_config cfg_;
    runtime_metrics* metrics_;
    std::unique_ptr<io_op> accept_op_;
    bool running_{false};
    std::atomic<std::size_t> active_conns_{0};
    std::atomic<std::size_t> rejected_conns_{0};
    accept_callback_t on_accept_{};
};

}  // namespace kcenon::network::internal
