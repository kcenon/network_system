// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// S2 legacy thread-pool integration utilities (API-Compat section 4.3, R4 section 2.3:
// file_trans_system) Delegates execution to execution_env (zero raw std::thread in public headers,
// REQ-THR-01 / D9).

#include <kcenon/network/execution_env.h>
#include <kcenon/network/export.h>
#include <kcenon/network/version.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <utility>

namespace kcenon::network {
inline namespace abi {
namespace integration {

class KCENON_NETWORK_API thread_pool_interface {
public:
    virtual ~thread_pool_interface() = default;

    virtual std::future<void> submit(std::function<void()> task) = 0;
    virtual std::future<void> submit_delayed(std::function<void()> task,
                                             std::chrono::milliseconds delay) = 0;
    [[nodiscard]] virtual std::size_t worker_count() const = 0;
    [[nodiscard]] virtual bool is_running() const = 0;
    [[nodiscard]] virtual std::size_t pending_tasks() const = 0;
};

class KCENON_NETWORK_API basic_thread_pool final : public thread_pool_interface {
public:
    explicit basic_thread_pool(std::size_t workers = 2)
        : worker_count_(workers == 0 ? 1 : workers)
        , env_(execution_env_options{1, workers == 0 ? 1 : workers, 256}) {}

    ~basic_thread_pool() override {
        stop();
    }

    std::future<void> submit(std::function<void()> task) override {
        auto prom = std::make_shared<std::promise<void>>();
        auto fut = prom->get_future();
        if (!running_.load(std::memory_order_acquire) || !task) {
            prom->set_value();
            return fut;
        }
        pending_.fetch_add(1, std::memory_order_relaxed);
        auto st = env_.handle().post_blocking([this, prom, fn = std::move(task)]() mutable {
            try {
                fn();
                prom->set_value();
            } catch (...) {
                prom->set_exception(std::current_exception());
            }
            pending_.fetch_sub(1, std::memory_order_relaxed);
        });
        if (st.is_err()) {
            pending_.fetch_sub(1, std::memory_order_relaxed);
            prom->set_value();
        }
        return fut;
    }

    std::future<void> submit_delayed(std::function<void()> task,
                                     std::chrono::milliseconds delay) override {
        return submit([fn = std::move(task), delay]() {
            if (delay.count() > 0) {
                std::mutex mu;
                std::condition_variable cv;
                std::unique_lock<std::mutex> lk(mu);
                (void)cv.wait_for(lk, delay);
            }
            if (fn)
                fn();
        });
    }

    [[nodiscard]] std::size_t worker_count() const override {
        return worker_count_;
    }
    [[nodiscard]] bool is_running() const override {
        return running_.load(std::memory_order_acquire);
    }
    [[nodiscard]] std::size_t pending_tasks() const override {
        return pending_.load(std::memory_order_relaxed);
    }

    void stop() {
        if (running_.exchange(false, std::memory_order_acq_rel)) {
            env_.shutdown();
        }
    }

private:
    std::size_t worker_count_{2};
    execution_env env_;
    std::atomic<bool> running_{true};
    std::atomic<std::size_t> pending_{0};
};

}  // namespace integration
}  // namespace abi
}  // namespace kcenon::network
