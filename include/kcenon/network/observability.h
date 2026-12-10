// BSD 3-Clause License
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Public observability: rate-limited warning logger & trace/metrics hooks (ISS-120, ISS-123 /
// ADR-012)
#include <kcenon/network/clock.h>
#include <kcenon/network/export.h>
#include <kcenon/network/version.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string_view>

namespace kcenon::network {
inline namespace abi {

enum class log_level : std::uint8_t {
    trace = 0,
    debug = 1,
    info = 2,
    warn = 3,
    error = 4,
};

class KCENON_NETWORK_API log_sink {
public:
    virtual ~log_sink() = default;
    virtual void write(log_level level, std::string_view category, std::string_view message) = 0;
};

// Runtime metrics counters (including SC-74 insecure verification counter)
struct runtime_metrics {
    std::atomic<std::uint64_t> connections_accepted{0};
    std::atomic<std::uint64_t> connections_closed{0};
    std::atomic<std::uint64_t> bytes_sent{0};
    std::atomic<std::uint64_t> bytes_received{0};
    std::atomic<std::uint64_t> backpressure_rejections{0};
    std::atomic<std::uint64_t> timeouts_fired{0};
    std::atomic<std::uint64_t> insecure_no_verification_used{0};  // SC-74
    std::atomic<std::uint64_t> warnings_suppressed{0};            // WBS-1.17 / TST-SIM-32
};

// Token-bucket rate limiter for warning logs (ISS-120 / WBS-1.17 / ADR-012)
class KCENON_NETWORK_API rate_limited_logger {
public:
    explicit rate_limited_logger(
        log_sink* sink, const clock_source* clk, runtime_metrics* metrics = nullptr,
        std::chrono::milliseconds min_interval = std::chrono::milliseconds(1000)) noexcept
        : sink_(sink), clock_(clk), metrics_(metrics), min_interval_(min_interval) {}

    bool warn(std::string_view category, std::string_view message) {
        if (!sink_ || !clock_)
            return false;
        const auto now_ns = clock_->now().time_since_epoch().count();
        const auto interval_ns =
            std::chrono::duration_cast<clock_source::duration>(min_interval_).count();

        auto prev = last_emit_ns_.load(std::memory_order_acquire);
        if (prev != 0 && (now_ns - prev) < interval_ns) {
            if (metrics_) {
                metrics_->warnings_suppressed.fetch_add(1, std::memory_order_relaxed);
            }
            return false;
        }
        if (last_emit_ns_.compare_exchange_strong(prev, now_ns, std::memory_order_acq_rel)) {
            sink_->write(log_level::warn, category, message);
            return true;
        }
        if (metrics_) {
            metrics_->warnings_suppressed.fetch_add(1, std::memory_order_relaxed);
        }
        return false;
    }

private:
    log_sink* sink_;
    const clock_source* clock_;
    runtime_metrics* metrics_;
    std::chrono::milliseconds min_interval_;
    std::atomic<clock_source::duration::rep> last_emit_ns_{0};
};

}  // namespace abi
}  // namespace kcenon::network
