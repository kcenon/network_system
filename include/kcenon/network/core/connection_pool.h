// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Legacy & Facade TCP connection_pool (R2-C19, R2-C24, API-Compat section 4.2)
// Zero OS / OpenSSL / asio includes (REQ-API-04, TST-BLD-02).

#include <kcenon/network/execution_env.h>
#include <kcenon/network/export.h>
#include <kcenon/network/interfaces/i_protocol_client.h>
#include <kcenon/network/observability.h>
#include <kcenon/network/result.h>
#include <kcenon/network/transport_security.h>

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace kcenon::network {
inline namespace abi {
namespace core {

class KCENON_NETWORK_API connection_pool {
public:
    using client_ptr = std::shared_ptr<interfaces::i_protocol_client>;
    using factory_fn = std::function<result<client_ptr>()>;

    struct config {
        std::string host{};
        std::uint16_t port{0};
        std::size_t pool_size{10};
        std::chrono::milliseconds acquire_timeout{30000};
        bool use_ssl{false};
        transport_security security{transport_security::plaintext()};
        bool explicit_security{false};
    };

    connection_pool(config cfg, factory_fn factory)
        : cfg_(std::move(cfg)), factory_(std::move(factory)) {}

    ~connection_pool() {
        shutdown();
    }

    connection_pool(const connection_pool&) = delete;
    connection_pool& operator=(const connection_pool&) = delete;

    [[nodiscard]] void_result initialize() {
        std::lock_guard<std::mutex> lk(mu_);
        if (shutdown_) {
            return void_result::err(error_code::invalid_state, "connection_pool is shut down");
        }
        if (initialized_)
            return kcenon::network::ok();
        if (cfg_.pool_size == 0 || !factory_) {
            return void_result::err(error_code::invalid_argument,
                                    "pool_size must be > 0 and factory must be valid");
        }
        for (std::size_t i = 0; i < cfg_.pool_size; ++i) {
            auto r = factory_();
            if (r.is_err()) {
                for (auto& c : all_) {
                    if (c)
                        (void)c->stop();
                }
                all_.clear();
                idle_.clear();
                return void_result::err(r.error());
            }
            auto cli = std::move(r.value());
            if (!cfg_.host.empty() && cfg_.port != 0 && !cli->is_connected()) {
                auto sr = cli->start(cfg_.host, cfg_.port);
                if (sr.is_err()) {
                    for (auto& c : all_) {
                        if (c)
                            (void)c->stop();
                    }
                    all_.clear();
                    idle_.clear();
                    return sr;
                }
            }
            all_.push_back(cli);
            idle_.push_back(std::move(cli));
        }
        initialized_ = true;
        return kcenon::network::ok();
    }

    [[nodiscard]] result<client_ptr> acquire() {
        std::unique_lock<std::mutex> lk(mu_);
        if (shutdown_) {
            return result<client_ptr>::err(error_code::invalid_state,
                                           "connection_pool is shut down");
        }
        if (!initialized_) {
            lk.unlock();
            auto ir = initialize();
            if (ir.is_err())
                return result<client_ptr>::err(ir.error());
            lk.lock();
        }
        const bool ok = cv_.wait_for(lk, cfg_.acquire_timeout,
                                     [this]() { return shutdown_ || !idle_.empty(); });
        if (shutdown_) {
            return result<client_ptr>::err(error_code::cancelled,
                                           "connection_pool shut down during acquire");
        }
        if (!ok || idle_.empty()) {
            return result<client_ptr>::err(error_code::timed_out,
                                           "connection_pool acquire timed out");
        }
        auto cli = std::move(idle_.front());
        idle_.pop_front();
        return result<client_ptr>::ok(std::move(cli));
    }

    void release(client_ptr cli) {
        if (!cli)
            return;
        std::lock_guard<std::mutex> lk(mu_);
        if (shutdown_) {
            (void)cli->stop();
            return;
        }
        idle_.push_back(std::move(cli));
        cv_.notify_one();
    }

    void shutdown() {
        std::vector<client_ptr> to_stop;
        {
            std::lock_guard<std::mutex> lk(mu_);
            if (shutdown_)
                return;
            shutdown_ = true;
            to_stop.swap(all_);
            idle_.clear();
        }
        cv_.notify_all();
        for (auto& c : to_stop) {
            if (c) {
                (void)c->stop();
                c->wait_for_stop();
            }
        }
    }

    [[nodiscard]] std::size_t size() const noexcept {
        std::lock_guard<std::mutex> lk(mu_);
        return all_.size();
    }

    [[nodiscard]] std::size_t available() const noexcept {
        std::lock_guard<std::mutex> lk(mu_);
        return idle_.size();
    }

private:
    config cfg_;
    factory_fn factory_;
    mutable std::mutex mu_;
    std::condition_variable cv_;
    bool initialized_{false};
    bool shutdown_{false};
    std::vector<client_ptr> all_;
    std::deque<client_ptr> idle_;
};

}  // namespace core
}  // namespace abi
}  // namespace kcenon::network
