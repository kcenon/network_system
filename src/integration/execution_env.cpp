// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#include <kcenon/network/execution_env.h>

#include <atomic>
#include <condition_variable>
#include <deque>
#include <exception>
#include <mutex>
#include <thread>
#include <vector>

namespace kcenon::network {
inline namespace abi {

namespace {
thread_local const env_link* tls_current_env_link = nullptr;
thread_local bool tls_in_reaper_thread = false;
}  // namespace

class env_link {
public:
    explicit env_link(execution_env_options opts) : opts_(opts) {}

    bool is_open() const noexcept {
        return open_.load(std::memory_order_acquire);
    }

    bool is_current_thread() const noexcept {
        return tls_current_env_link == this;
    }

    void_result spawn(std::function<void()> fn) {
        std::function<void(std::function<void()>)> ext_submit;
        {
            std::lock_guard<std::mutex> lk(mu_);
            if (!open_.load(std::memory_order_acquire)) {
                return void_result::err(error_code::env_shutting_down,
                                        "execution_env is closing or closed");
            }
            if (opts_.external_submit) {
                ext_submit = opts_.external_submit;
            } else {
                workers_.emplace_back([this, task = std::move(fn)]() {
                    tls_current_env_link = this;
                    if (task)
                        task();
                    tls_current_env_link = nullptr;
                });
                return kcenon::network::ok();
            }
        }
        ext_submit([this, task = std::move(fn)]() {
            tls_current_env_link = this;
            if (task)
                task();
            tls_current_env_link = nullptr;
        });
        return kcenon::network::ok();
    }

    void_result post_blocking(std::function<void()> fn) {
        if (!fn)
            return kcenon::network::ok();
        std::lock_guard<std::mutex> lk(mu_);
        if (!open_.load(std::memory_order_acquire)) {
            return void_result::err(error_code::env_shutting_down,
                                    "execution_env is closing or closed");
        }
        if (blocking_queue_.size() >= opts_.max_blocking_queue) {
            return void_result::err(error_code::resource_exhausted,
                                    "blocking worker pool queue full");
        }
        ensure_blocking_pool_locked();
        blocking_queue_.push_back(std::move(fn));
        pool_cv_.notify_one();
        return kcenon::network::ok();
    }

    void_result defer_reap(std::function<void()> destroyer) {
        if (!destroyer)
            return kcenon::network::ok();
        // F3 invariant (ADR-009 section 3.10): reaper cycle terminates after diagnostics.
        if (tls_in_reaper_thread && tls_current_env_link == this) {
            std::terminate();
        }
        std::lock_guard<std::mutex> lk(mu_);
        if (!open_.load(std::memory_order_acquire)) {
            return void_result::err(error_code::env_shutting_down,
                                    "execution_env is closing or closed");
        }
        ensure_reaper_locked();
        reap_queue_.push_back(std::move(destroyer));
        reap_cv_.notify_one();
        return kcenon::network::ok();
    }

    void close_and_join() {
        // F1 invariant (ADR-009 section 3-6): destroying from inside own worker thread terminates.
        if (tls_current_env_link == this) {
            std::terminate();
        }
        std::vector<std::thread> loop_to_join;
        std::vector<std::thread> pool_to_join;
        std::thread reaper_to_join;
        {
            std::lock_guard<std::mutex> lk(mu_);
            open_.store(false, std::memory_order_release);
            loop_to_join.swap(workers_);
            pool_to_join.swap(pool_threads_);
            if (reaper_thread_.joinable()) {
                reaper_to_join = std::move(reaper_thread_);
            }
        }
        pool_cv_.notify_all();
        reap_cv_.notify_all();

        for (auto& t : loop_to_join) {
            if (t.joinable())
                t.join();
        }
        for (auto& t : pool_to_join) {
            if (t.joinable())
                t.join();
        }
        if (reaper_to_join.joinable()) {
            reaper_to_join.join();
        }
    }

    std::size_t thread_count() const noexcept {
        std::lock_guard<std::mutex> lk(mu_);
        return workers_.size() + pool_threads_.size() + (reaper_thread_.joinable() ? 1U : 0U);
    }

private:
    void ensure_blocking_pool_locked() {
        if (!pool_threads_.empty())
            return;
        const std::size_t count = (opts_.worker_pool_threads == 0) ? 1U : opts_.worker_pool_threads;
        pool_threads_.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            pool_threads_.emplace_back([this]() {
                tls_current_env_link = this;
                while (true) {
                    std::function<void()> task;
                    {
                        std::unique_lock<std::mutex> lk(mu_);
                        pool_cv_.wait(lk, [this]() {
                            return !blocking_queue_.empty() ||
                                   !open_.load(std::memory_order_acquire);
                        });
                        if (blocking_queue_.empty()) {
                            if (!open_.load(std::memory_order_acquire))
                                break;
                            continue;
                        }
                        task = std::move(blocking_queue_.front());
                        blocking_queue_.pop_front();
                    }
                    if (task) {
                        try {
                            task();
                        } catch (...) {
                            // Isolate worker pool from user callback exceptions
                        }
                    }
                }
                tls_current_env_link = nullptr;
            });
        }
    }

    void ensure_reaper_locked() {
        if (reaper_thread_.joinable())
            return;
        reaper_thread_ = std::thread([this]() {
            tls_current_env_link = this;
            tls_in_reaper_thread = true;
            while (true) {
                std::function<void()> job;
                {
                    std::unique_lock<std::mutex> lk(mu_);
                    reap_cv_.wait(lk, [this]() {
                        return !reap_queue_.empty() || !open_.load(std::memory_order_acquire);
                    });
                    if (reap_queue_.empty()) {
                        if (!open_.load(std::memory_order_acquire))
                            break;
                        continue;
                    }
                    job = std::move(reap_queue_.front());
                    reap_queue_.pop_front();
                }
                if (job) {
                    try {
                        job();
                    } catch (...) {
                    }
                }
            }
            tls_in_reaper_thread = false;
            tls_current_env_link = nullptr;
        });
    }

    execution_env_options opts_;
    std::atomic<bool> open_{true};
    mutable std::mutex mu_;
    std::vector<std::thread> workers_;

    std::vector<std::thread> pool_threads_;
    std::deque<std::function<void()>> blocking_queue_;
    std::condition_variable pool_cv_;

    std::thread reaper_thread_;
    std::deque<std::function<void()>> reap_queue_;
    std::condition_variable reap_cv_;
};

bool env_handle::is_open() const noexcept {
    return link_ && link_->is_open();
}

bool env_handle::is_on_env_thread() const noexcept {
    return link_ && link_->is_current_thread();
}

void_result env_handle::spawn_loop_worker(std::function<void()> fn) const {
    if (!link_) {
        return void_result::err(error_code::env_shutting_down, "empty env_handle");
    }
    return link_->spawn(std::move(fn));
}

void_result env_handle::post_blocking(std::function<void()> fn) const {
    if (!link_) {
        return void_result::err(error_code::env_shutting_down, "empty env_handle");
    }
    return link_->post_blocking(std::move(fn));
}

void_result env_handle::defer_reap(std::function<void()> destroyer) const {
    if (!link_) {
        return void_result::err(error_code::env_shutting_down, "empty env_handle");
    }
    return link_->defer_reap(std::move(destroyer));
}

execution_env::execution_env(execution_env_options opts)
    : opts_(opts), link_(std::make_shared<env_link>(opts)) {}

execution_env::~execution_env() {
    shutdown();
}

env_handle execution_env::handle() const noexcept {
    return env_handle(link_);
}

void execution_env::shutdown() {
    if (link_) {
        link_->close_and_join();
    }
}

std::size_t execution_env::spawned_thread_count() const noexcept {
    return link_ ? link_->thread_count() : 0;
}

}  // namespace abi
}  // namespace kcenon::network
