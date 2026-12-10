// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public execution environment & env_handle (ISS-113, ISS-114 / ADR-009, ADR-003, D11)
// Threads are owned strictly by execution_env; runtimes connect via a shared env_link
// so post-destroy handles safely observe env_shutting_down without dangling pointers.

#include <kcenon/network/export.h>
#include <kcenon/network/result.h>

#include <cstddef>
#include <functional>
#include <memory>

namespace kcenon::network {
inline namespace abi {

struct execution_env_options {
    std::size_t default_loop_threads{1};   // N=1 default (Open Q6 confirmed 2026-12-07)
    std::size_t worker_pool_threads{2};    // Lazy pool for blocking work (ADR-009)
    std::size_t max_blocking_queue{1024};  // Bounded blocking queue (ADR-006)
    // Optional external thread-pool submitter (e.g. thread_system::thread_pool, ADR-009 / ADR-047)
    std::function<void(std::function<void()>)> external_submit{};
};

class env_link;

class KCENON_NETWORK_API env_handle {
public:
    env_handle() = default;
    explicit env_handle(std::shared_ptr<env_link> link) noexcept : link_(std::move(link)) {}

    [[nodiscard]] bool is_open() const noexcept;
    [[nodiscard]] bool is_on_env_thread() const noexcept;
    [[nodiscard]] void_result spawn_loop_worker(std::function<void()> fn) const;
    [[nodiscard]] void_result post_blocking(std::function<void()> fn) const;
    [[nodiscard]] void_result defer_reap(std::function<void()> destroyer) const;

private:
    std::shared_ptr<env_link> link_;
};

class KCENON_NETWORK_API execution_env {
public:
    explicit execution_env(execution_env_options opts = {});
    ~execution_env();

    execution_env(const execution_env&) = delete;
    execution_env& operator=(const execution_env&) = delete;

    [[nodiscard]] env_handle handle() const noexcept;
    void shutdown();

    [[nodiscard]] std::size_t spawned_thread_count() const noexcept;

private:
    execution_env_options opts_;
    std::shared_ptr<env_link> link_;
};

}  // namespace abi
}  // namespace kcenon::network
