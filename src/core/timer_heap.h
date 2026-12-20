// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Binary-heap timer wheel driven by injected clock_source (ISS-110 / WBS-1.7 / ADR-007)
// Deterministic cancellation and generation-bumped reset; loop-thread owned.

#include <kcenon/network/clock.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <unordered_map>
#include <vector>

namespace kcenon::network::internal {

struct timer_id {
    std::uint64_t id{0};
    std::uint32_t generation{0};

    [[nodiscard]] bool valid() const noexcept {
        return id != 0;
    }
    bool operator==(const timer_id&) const noexcept = default;
};

class timer_heap {
public:
    using time_point = clock_source::time_point;
    using duration = clock_source::duration;
    using callback_t = std::function<void()>;

    [[nodiscard]] timer_id schedule(time_point deadline, callback_t cb) {
        const std::uint64_t id = ++next_id_;
        const std::uint32_t gen = 1;
        auto [it, inserted] = records_.emplace(id, record{gen, std::move(cb)});
        (void)inserted;
        try {
            heap_push(heap_node{deadline, id, gen});
        } catch (...) {
            records_.erase(it);
            throw;
        }
        return timer_id{id, gen};
    }

    [[nodiscard]] bool cancel(timer_id tid) noexcept {
        auto it = records_.find(tid.id);
        if (it == records_.end() || it->second.generation != tid.generation) {
            return false;
        }
        records_.erase(it);
        if (records_.empty()) {
            heap_.clear();
        } else if (heap_.size() > 64 && heap_.size() > records_.size() * 2) {
            compact_heap();
        }
        return true;
    }

    [[nodiscard]] timer_id reset(timer_id old_tid, time_point new_deadline, callback_t cb) {
        (void)cancel(old_tid);
        return schedule(new_deadline, std::move(cb));
    }

    [[nodiscard]] std::optional<std::chrono::milliseconds> next_timeout(time_point now) {
        prune_top();
        if (heap_.empty()) {
            return std::nullopt;
        }
        if (heap_.front().deadline <= now) {
            return std::chrono::milliseconds(0);
        }
        auto diff =
            std::chrono::duration_cast<std::chrono::milliseconds>(heap_.front().deadline - now);
        return (diff.count() <= 0) ? std::chrono::milliseconds(1) : diff;
    }

    // Fires all timers with deadline <= now in deterministic deadline/id order.
    std::size_t fire_due(time_point now) {
        std::size_t fired = 0;
        std::vector<callback_t> ready;
        ready.swap(ready_scratch_);
        ready.clear();

        while (!heap_.empty()) {
            prune_top();
            if (heap_.empty() || heap_.front().deadline > now) {
                break;
            }
            heap_node top = heap_pop();
            auto it = records_.find(top.id);
            if (it == records_.end() || it->second.generation != top.generation) {
                continue;
            }
            callback_t cb = std::move(it->second.cb);
            records_.erase(it);
            if (cb) {
                ready.push_back(std::move(cb));
            }
        }

        for (auto& cb : ready) {
            cb();
            ++fired;
        }
        ready.clear();
        ready_scratch_.swap(ready);
        return fired;
    }

    [[nodiscard]] std::size_t active_count() const noexcept {
        return records_.size();
    }

private:
    struct heap_node {
        time_point deadline;
        std::uint64_t id;
        std::uint32_t generation;

        bool operator<(const heap_node& other) const noexcept {
            if (deadline != other.deadline)
                return deadline < other.deadline;
            return id < other.id;
        }
    };

    struct record {
        std::uint32_t generation{0};
        callback_t cb{};
    };

    void heap_push(heap_node n) {
        heap_.push_back(n);
        std::size_t i = heap_.size() - 1;
        while (i > 0) {
            std::size_t p = (i - 1) / 2;
            if (!(heap_[i] < heap_[p]))
                break;
            std::swap(heap_[i], heap_[p]);
            i = p;
        }
    }

    void sift_down(std::size_t i) noexcept {
        const std::size_t n = heap_.size();
        while (true) {
            std::size_t l = 2 * i + 1;
            std::size_t r = 2 * i + 2;
            std::size_t smallest = i;
            if (l < n && heap_[l] < heap_[smallest])
                smallest = l;
            if (r < n && heap_[r] < heap_[smallest])
                smallest = r;
            if (smallest == i)
                break;
            std::swap(heap_[i], heap_[smallest]);
            i = smallest;
        }
    }

    heap_node heap_pop() noexcept {
        heap_node top = heap_.front();
        heap_.front() = heap_.back();
        heap_.pop_back();
        if (!heap_.empty()) {
            sift_down(0);
        }
        return top;
    }

    void prune_top() noexcept {
        while (!heap_.empty()) {
            const auto& top = heap_.front();
            auto it = records_.find(top.id);
            if (it == records_.end() || it->second.generation != top.generation) {
                (void)heap_pop();
            } else {
                break;
            }
        }
    }

    void compact_heap() noexcept {
        auto w = heap_.begin();
        for (const auto& node : heap_) {
            auto it = records_.find(node.id);
            if (it != records_.end() && it->second.generation == node.generation) {
                *w++ = node;
            }
        }
        heap_.erase(w, heap_.end());
        for (std::size_t i = heap_.size() / 2; i-- > 0;) {
            sift_down(i);
        }
    }

    std::uint64_t next_id_{0};
    std::vector<heap_node> heap_;
    std::vector<callback_t> ready_scratch_;
    std::unordered_map<std::uint64_t, record> records_;
};

}  // namespace kcenon::network::internal
