// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Generational slot table (ISS-111 / WBS-1.8 / ADR-004 section 2)
// Rejects stale events using (slot, generation) tokens; supports deferred reclamation.

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "core/io_backend.h"

namespace kcenon::network::internal {

template <typename T>
class slot_table {
public:
    struct entry {
        std::uint32_t generation{1};
        std::shared_ptr<T> value{};
        bool alive{false};
    };

    [[nodiscard]] io_token insert(std::shared_ptr<T> val) {
        std::uint32_t idx = 0;
        if (!free_list_.empty()) {
            idx = free_list_.back();
            free_list_.pop_back();
        } else {
            idx = static_cast<std::uint32_t>(entries_.size());
            entries_.push_back(entry{1, nullptr, false});
        }
        auto& e = entries_[idx];
        e.value = std::move(val);
        e.alive = true;
        ++live_count_;
        return io_token{idx, e.generation};
    }

    [[nodiscard]] std::shared_ptr<T> lookup(io_token token) const noexcept {
        if (token.slot >= entries_.size()) {
            return nullptr;
        }
        const auto& e = entries_[token.slot];
        if (!e.alive || e.generation != token.generation) {
            return nullptr;
        }
        return e.value;
    }

    // Marks slot dead immediately (bumping generation to reject stale completions)
    // and queues index for deferred reclamation at end of loop iteration (ADR-004).
    bool remove(io_token token) {
        if (token.slot >= entries_.size()) {
            return false;
        }
        auto& e = entries_[token.slot];
        if (!e.alive || e.generation != token.generation) {
            return false;
        }
        if (pending_reclaim_.size() == pending_reclaim_.capacity()) {
            pending_reclaim_.reserve(pending_reclaim_.empty()
                                         ? 16U
                                         : (pending_reclaim_.capacity() * 2U));
        }
        e.alive = false;
        e.generation = (e.generation == 0xFFFFFFFFU) ? 1U : (e.generation + 1U);
        pending_reclaim_.push_back({token.slot, std::move(e.value)});
        --live_count_;
        return true;
    }

    // Called at phase 5 of the event loop to release owned shared_ptrs & recycle slots.
    std::size_t reclaim_deferred() {
        if (pending_reclaim_.empty()) {
            return 0;
        }
        const std::size_t n = pending_reclaim_.size();
        for (auto& item : pending_reclaim_) {
            free_list_.push_back(item.first);
            item.second.reset();
        }
        pending_reclaim_.clear();
        return n;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return live_count_;
    }
    [[nodiscard]] std::size_t capacity() const noexcept {
        return entries_.size();
    }

private:
    std::vector<entry> entries_;
    std::vector<std::uint32_t> free_list_;
    std::vector<std::pair<std::uint32_t, std::shared_ptr<T>>> pending_reclaim_;
    std::size_t live_count_{0};
};

}  // namespace kcenon::network::internal
