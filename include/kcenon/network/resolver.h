// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public injectable resolver interface & bounded admission (ISS-116 / WBS-1.13 / ADR-008, ADR-006
// section 6)
#include <kcenon/network/execution_env.h>
#include <kcenon/network/export.h>
#include <kcenon/network/result.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace kcenon::network {
inline namespace abi {

struct resolved_endpoint {
    std::string address;
    std::uint16_t port{0};
    bool is_ipv6{false};
};

using resolve_callback_t = std::function<void(result<std::vector<resolved_endpoint>>)>;

class KCENON_NETWORK_API resolver {
public:
    virtual ~resolver() = default;
    virtual void_result resolve(std::string host, std::uint16_t port, resolve_callback_t cb) = 0;
};

// Bounded concurrency wrapper enforcing ADR-006 section 6 (max_in_flight)
class KCENON_NETWORK_API bounded_resolver final : public resolver {
public:
    bounded_resolver(resolver* inner, std::size_t max_in_flight = 32) noexcept
        : inner_(inner), max_in_flight_(max_in_flight) {}

    void_result resolve(std::string host, std::uint16_t port, resolve_callback_t cb) override {
        if (!inner_) {
            return void_result::err(error_code::invalid_state, "null inner resolver");
        }
        std::size_t cur = in_flight_.load(std::memory_order_acquire);
        while (true) {
            if (cur >= max_in_flight_) {
                return void_result::err(error_code::resource_exhausted,
                                        "resolver max_in_flight exceeded");
            }
            if (in_flight_.compare_exchange_weak(cur, cur + 1, std::memory_order_acq_rel)) {
                break;
            }
        }
        auto wrapped = [this, user_cb = std::move(cb)](result<std::vector<resolved_endpoint>> r) {
            in_flight_.fetch_sub(1, std::memory_order_acq_rel);
            if (user_cb)
                user_cb(std::move(r));
        };
        auto st = inner_->resolve(std::move(host), port, std::move(wrapped));
        if (st.is_err()) {
            in_flight_.fetch_sub(1, std::memory_order_acq_rel);
        }
        return st;
    }

    [[nodiscard]] std::size_t in_flight() const noexcept {
        return in_flight_.load(std::memory_order_acquire);
    }

private:
    resolver* inner_;
    std::size_t max_in_flight_;
    std::atomic<std::size_t> in_flight_{0};
};

// OS getaddrinfo-backed resolver dispatched onto execution_env blocking worker pool (ADR-008)
class KCENON_NETWORK_API system_resolver final : public resolver {
public:
    explicit system_resolver(env_handle env = {}) noexcept : env_(std::move(env)) {}

    void_result resolve(std::string host, std::uint16_t port, resolve_callback_t cb) override;

private:
    env_handle env_;
};

}  // namespace abi
}  // namespace kcenon::network
