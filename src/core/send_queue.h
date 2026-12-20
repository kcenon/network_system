// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Per-connection send queue with backpressure & separate control-frame budget K (ISS-112 / WBS-1.9
// / ADR-005, ADR-006) Never blocks on saturation: returns error_code::backpressure_saturated
// immediately.

#include <kcenon/network/result.h>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <span>
#include <vector>

#include "core/io_backend.h"

namespace kcenon::network::internal {

struct send_queue_limits {
    std::size_t max_data_bytes{1024 * 1024};   // 1 MiB default (WBS-0.17)
    std::size_t high_watermark{768 * 1024};    // 75%
    std::size_t low_watermark{256 * 1024};     // 25%
    std::size_t max_control_bytes{64 * 1024};  // K_max = 64 KiB (ADR-006 1-1)
};

enum class send_priority : std::uint8_t {
    data = 0,
    control = 1,  // Close / Pong / TLS alert (accounted against K_max)
};

struct send_chunk {
    std::vector<std::uint8_t> bytes;
    std::size_t offset{0};
    send_priority priority{send_priority::data};

    [[nodiscard]] std::size_t remaining() const noexcept {
        return bytes.size() - offset;
    }
    [[nodiscard]] const std::uint8_t* data() const noexcept {
        return bytes.data() + offset;
    }
};

struct watermark_transition {
    bool crossed_high{false};
    bool crossed_low{false};
};

class send_queue {
public:
    explicit send_queue(send_queue_limits limits = {}) : limits_(limits) {}

    // Thread-safe enqueue from any thread (ADR-005). Never blocks.
    [[nodiscard]] result<watermark_transition> enqueue(std::vector<std::uint8_t> payload,
                                                       send_priority prio = send_priority::data) {
        const std::size_t sz = payload.size();
        if (sz == 0) {
            return result<watermark_transition>::ok(watermark_transition{});
        }
        std::lock_guard<std::mutex> lk(mu_);
        if (prio == send_priority::control) {
            if (control_bytes_ + sz > limits_.max_control_bytes) {
                return result<watermark_transition>::err(error_code::backpressure_saturated,
                                                         "control send queue K_max exceeded");
            }
            control_q_.push_back(send_chunk{std::move(payload), 0, prio});
            control_bytes_ += sz;
            return result<watermark_transition>::ok(watermark_transition{});
        }

        if (data_bytes_ + sz > limits_.max_data_bytes) {
            return result<watermark_transition>::err(error_code::backpressure_saturated,
                                                     "data send queue backpressure saturated");
        }

        data_q_.push_back(send_chunk{std::move(payload), 0, prio});
        data_bytes_ += sz;

        watermark_transition tr{};
        if (!above_high_ && data_bytes_ >= limits_.high_watermark) {
            above_high_ = true;
            tr.crossed_high = true;
        }
        return result<watermark_transition>::ok(tr);
    }

    // Peek front chunk (control frames prioritized ahead of data, ADR-006 1-1)
    [[nodiscard]] bool has_pending() const noexcept {
        std::lock_guard<std::mutex> lk(mu_);
        return !control_q_.empty() || !data_q_.empty();
    }

    // Prepare up to max_slices pinned iovec slices for the next write (loop thread only).
    // Tracks active queue ownership until consume() or abort_write() completes.
    [[nodiscard]] std::size_t prepare_write(io_iovec* out, std::size_t max_slices) {
        if (!out || max_slices == 0) {
            return 0;
        }
        std::lock_guard<std::mutex> lk(mu_);
        if (in_flight_ != active_queue::none) {
            return 0;
        }
        auto fill_from = [&](const std::deque<send_chunk>& q) -> std::size_t {
            std::size_t count = 0;
            for (const auto& chunk : q) {
                const std::size_t rem = chunk.remaining();
                if (rem == 0) {
                    continue;
                }
                out[count++] = io_iovec{chunk.data(), rem};
                if (count == max_slices) {
                    break;
                }
            }
            return count;
        };
        if (!control_q_.empty()) {
            const std::size_t count = fill_from(control_q_);
            if (count > 0) {
                in_flight_ = active_queue::control;
            }
            return count;
        }
        if (!data_q_.empty()) {
            const std::size_t count = fill_from(data_q_);
            if (count > 0) {
                in_flight_ = active_queue::data;
            }
            return count;
        }
        return 0;
    }

    // Release active write ownership if a prepared write was not submitted.
    void abort_write() noexcept {
        std::lock_guard<std::mutex> lk(mu_);
        in_flight_ = active_queue::none;
    }

    // Copy the front chunk for socket write; loop thread only.
    [[nodiscard]] std::vector<std::uint8_t> peek_front() const {
        std::lock_guard<std::mutex> lk(mu_);
        if (!control_q_.empty()) {
            const auto& c = control_q_.front();
            return std::vector<std::uint8_t>(c.data(), c.data() + c.remaining());
        }
        if (!data_q_.empty()) {
            const auto& c = data_q_.front();
            return std::vector<std::uint8_t>(c.data(), c.data() + c.remaining());
        }
        return {};
    }

    // Advance the in-flight queue after n bytes written; returns watermark transition.
    watermark_transition consume(std::size_t n) {
        std::lock_guard<std::mutex> lk(mu_);
        watermark_transition tr{};
        active_queue target = in_flight_;
        in_flight_ = active_queue::none;
        if (target == active_queue::none) {
            if (!control_q_.empty()) {
                target = active_queue::control;
            } else if (!data_q_.empty()) {
                target = active_queue::data;
            } else {
                return tr;
            }
        }
        if (target == active_queue::control) {
            std::size_t rem = n;
            while (rem > 0 && !control_q_.empty()) {
                auto& c = control_q_.front();
                const std::size_t avail = c.remaining();
                const std::size_t step = (rem > avail) ? avail : rem;
                c.offset += step;
                control_bytes_ -= step;
                rem -= step;
                if (c.remaining() == 0) {
                    control_q_.pop_front();
                }
            }
            return tr;
        }
        std::size_t rem = n;
        while (rem > 0 && !data_q_.empty()) {
            auto& c = data_q_.front();
            const std::size_t avail = c.remaining();
            const std::size_t step = (rem > avail) ? avail : rem;
            c.offset += step;
            data_bytes_ -= step;
            rem -= step;
            if (c.remaining() == 0) {
                data_q_.pop_front();
            }
        }
        if (above_high_ && data_bytes_ <= limits_.low_watermark) {
            above_high_ = false;
            tr.crossed_low = true;
        }
        return tr;
    }

    [[nodiscard]] std::size_t data_bytes() const noexcept {
        std::lock_guard<std::mutex> lk(mu_);
        return data_bytes_;
    }

    [[nodiscard]] std::size_t control_bytes() const noexcept {
        std::lock_guard<std::mutex> lk(mu_);
        return control_bytes_;
    }

    [[nodiscard]] bool is_above_high_watermark() const noexcept {
        std::lock_guard<std::mutex> lk(mu_);
        return above_high_;
    }

    void clear() {
        std::lock_guard<std::mutex> lk(mu_);
        control_q_.clear();
        data_q_.clear();
        control_bytes_ = 0;
        data_bytes_ = 0;
        above_high_ = false;
        in_flight_ = active_queue::none;
    }

private:
    enum class active_queue : std::uint8_t {
        none = 0,
        control = 1,
        data = 2,
    };

    send_queue_limits limits_;
    mutable std::mutex mu_;
    std::deque<send_chunk> control_q_;
    std::deque<send_chunk> data_q_;
    std::size_t control_bytes_{0};
    std::size_t data_bytes_{0};
    bool above_high_{false};
    active_queue in_flight_{active_queue::none};
};

}  // namespace kcenon::network::internal
