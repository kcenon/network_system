// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

#pragma once

// Deterministic in-memory simulation backend (ADR-011, PV-06, REQ-TST-02, REQ-TST-03)
// Zero OS socket calls; supports deterministic seeded completion ordering & fault injection.

#include <algorithm>
#include <atomic>
#include <deque>
#include <map>
#include <mutex>
#include <random>
#include <vector>

#include "core/io_backend.h"

namespace kcenon::network::test_support {

struct sim_fault_rule {
    kcenon::network::internal::io_op_kind kind{kcenon::network::internal::io_op_kind::recv};
    int err{0};
    std::size_t remaining{0};
};

class sim_backend final : public kcenon::network::internal::io_backend {
public:
    explicit sim_backend(std::uint64_t seed = 0x5EED1234ULL) : rng_(seed) {}

    // Create a connected pair of simulated socket descriptors (fd_a <-> fd_b)
    std::pair<kcenon::network::internal::native_socket_t,
              kcenon::network::internal::native_socket_t>
    create_connected_pair() {
        auto a = next_fd_++;
        auto b = next_fd_++;
        peers_[a] = b;
        peers_[b] = a;
        return {a, b};
    }

    void inject_fault(kcenon::network::internal::io_op_kind kind, int err, std::size_t count = 1) {
        faults_.push_back(sim_fault_rule{kind, err, count});
    }

    void set_max_chunk(std::size_t bytes) noexcept {
        max_chunk_ = bytes;
    }

    kcenon::network::void_result attach(kcenon::network::internal::native_socket_t fd,
                                        kcenon::network::internal::io_token token) override {
        attached_[fd] = token;
        return kcenon::network::ok();
    }

    void detach(kcenon::network::internal::native_socket_t fd,
                kcenon::network::internal::io_token) noexcept override {
        attached_.erase(fd);
        // Cancel any pending ops on this fd
        for (auto it = pending_recvs_.begin(); it != pending_recvs_.end();) {
            if ((*it)->fd == fd) {
                complete_op(*it, kcenon::network::internal::op_state::cancelled,
                            kcenon::network::error_code::cancelled, 0);
                it = pending_recvs_.erase(it);
            } else {
                ++it;
            }
        }
    }

    kcenon::network::void_result submit(kcenon::network::internal::io_op* op) override {
        using namespace kcenon::network::internal;
        if (!op) {
            return kcenon::network::void_result::err(kcenon::network::error_code::invalid_argument,
                                                     "null op");
        }
        // Check injected faults first
        for (auto& f : faults_) {
            if (f.kind == op->kind && f.remaining > 0) {
                --f.remaining;
                complete_op(op, op_state::completed, f.err, 0);
                return kcenon::network::ok();
            }
        }

        if (op->kind == io_op_kind::send) {
            auto peer_it = peers_.find(op->fd);
            if (peer_it == peers_.end()) {
                complete_op(op, op_state::completed, kcenon::network::error_code::connection_closed,
                            0);
                return kcenon::network::ok();
            }
            auto& peer_q = rx_buffers_[peer_it->second];
            std::size_t sent = 0;
            if (op->iov && op->iov_count > 0) {
                std::size_t budget = (max_chunk_ > 0) ? max_chunk_ : static_cast<std::size_t>(-1);
                for (std::size_t i = 0; i < op->iov_count && budget > 0; ++i) {
                    const std::size_t take = std::min(op->iov[i].len, budget);
                    const auto* src = static_cast<const std::uint8_t*>(op->iov[i].buf);
                    peer_q.insert(peer_q.end(), src, src + take);
                    sent += take;
                    if (max_chunk_ > 0) {
                        budget -= take;
                    }
                }
            } else {
                sent = (max_chunk_ > 0 && op->len > max_chunk_) ? max_chunk_ : op->len;
                const auto* src = static_cast<const std::uint8_t*>(op->buf);
                peer_q.insert(peer_q.end(), src, src + sent);
            }
            complete_op(op, op_state::completed, 0, sent);
            try_satisfy_recvs(peer_it->second);
            return kcenon::network::ok();
        }

        if (op->kind == io_op_kind::recv) {
            pending_recvs_.push_back(op);
            try_satisfy_recvs(op->fd);
            return kcenon::network::ok();
        }

        if (op->kind == io_op_kind::connect) {
            complete_op(op, op_state::completed, 0, 0);
            return kcenon::network::ok();
        }

        return kcenon::network::void_result::err(
            kcenon::network::error_code::operation_not_supported, "unsupported sim op");
    }

    void cancel(kcenon::network::internal::io_op* op) noexcept override {
        using namespace kcenon::network::internal;
        if (!op)
            return;
        auto it = std::find(pending_recvs_.begin(), pending_recvs_.end(), op);
        if (it != pending_recvs_.end()) {
            pending_recvs_.erase(it);
        }
        complete_op(op, op_state::cancelled, kcenon::network::error_code::cancelled, 0);
    }

    std::size_t wait(std::chrono::milliseconds,
                     std::vector<kcenon::network::internal::io_completion>& out) override {
        woken_.store(false, std::memory_order_release);
        if (ready_.empty()) {
            return 0;
        }
        // Deterministic seeded shuffle when multiple completions are ready (REQ-TST-03)
        if (ready_.size() > 1 && shuffle_completions_) {
            std::shuffle(ready_.begin(), ready_.end(), rng_);
        }
        const std::size_t count = ready_.size();
        out.insert(out.end(), ready_.begin(), ready_.end());
        ready_.clear();
        return count;
    }

    void wake() noexcept override {
        woken_.store(true, std::memory_order_release);
        wake_count_.fetch_add(1, std::memory_order_relaxed);
    }

    [[nodiscard]] std::size_t wake_count() const noexcept {
        return wake_count_.load(std::memory_order_relaxed);
    }

    void set_shuffle(bool enable) noexcept {
        shuffle_completions_ = enable;
    }

private:
    void try_satisfy_recvs(kcenon::network::internal::native_socket_t fd) {
        using namespace kcenon::network::internal;
        auto& q = rx_buffers_[fd];
        for (auto it = pending_recvs_.begin(); it != pending_recvs_.end() && !q.empty();) {
            io_op* op = *it;
            if (op->fd != fd) {
                ++it;
                continue;
            }
            const std::size_t n = std::min(op->len, q.size());
            auto* dst = static_cast<std::uint8_t*>(op->buf);
            for (std::size_t i = 0; i < n; ++i) {
                dst[i] = q.front();
                q.pop_front();
            }
            complete_op(op, op_state::completed, 0, n);
            it = pending_recvs_.erase(it);
        }
    }

    void complete_op(kcenon::network::internal::io_op* op, kcenon::network::internal::op_state st,
                     int err, std::size_t bytes) {
        if (!op->try_finish(st)) {
            return;  // Exactly-once completion invariant (REQ-RT-11)
        }
        kcenon::network::internal::io_completion c{};
        c.token = op->token;
        c.kind = op->kind;
        c.err = err;
        c.bytes = bytes;
        c.op_ptr = op;
        ready_.push_back(c);
    }

    std::mt19937_64 rng_;
    bool shuffle_completions_{true};
    std::size_t max_chunk_{0};
    kcenon::network::internal::native_socket_t next_fd_{100};
    std::map<kcenon::network::internal::native_socket_t, kcenon::network::internal::io_token>
        attached_;
    std::map<kcenon::network::internal::native_socket_t, kcenon::network::internal::native_socket_t>
        peers_;
    std::map<kcenon::network::internal::native_socket_t, std::deque<std::uint8_t>> rx_buffers_;
    std::vector<kcenon::network::internal::io_op*> pending_recvs_;
    std::vector<kcenon::network::internal::io_completion> ready_;
    std::vector<sim_fault_rule> faults_;
    std::atomic<bool> woken_{false};
    std::atomic<std::size_t> wake_count_{0};
};

}  // namespace kcenon::network::test_support
