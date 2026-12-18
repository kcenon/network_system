// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Unit tests for Stage 1 runtime core primitives:
// - slot_table (ISS-111 / TST-CON-08 / ADR-004)
// - timer_heap (ISS-110 / TST-UNIT-01, TST-SIM-02..05 / ADR-007)
// - send_queue (ISS-112 / TST-SIM-07, TST-SIM-08 / ADR-005, ADR-006)
// - rate_limited_logger & metrics (ISS-120, ISS-123 / TST-SIM-32 / ADR-012)
// - crypto_random (ADR-027, ADR-046)

#include <kcenon/network/crypto_random.h>
#include <kcenon/network/observability.h>

#include <array>
#include <cassert>
#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "core/send_queue.h"
#include "core/slot_table.h"
#include "core/timer_heap.h"
#include "fake_clock.h"

using namespace kcenon::network;
using namespace kcenon::network::internal;
using namespace std::chrono_literals;

static void test_slot_table() {
    slot_table<int> tbl;
    auto t1 = tbl.insert(std::make_shared<int>(42));
    assert(tbl.size() == 1);
    assert(*tbl.lookup(t1) == 42);

    // Removing bumps generation and rejects stale token immediately
    assert(tbl.remove(t1));
    assert(tbl.size() == 0);
    assert(tbl.lookup(t1) == nullptr);
    assert(!tbl.remove(t1));  // double remove is safe no-op

    // Deferred reclaim frees slot for reuse with new generation
    assert(tbl.reclaim_deferred() == 1);
    auto t2 = tbl.insert(std::make_shared<int>(99));
    assert(t2.slot == t1.slot);
    assert(t2.generation != t1.generation);
    assert(tbl.lookup(t1) == nullptr);  // stale token still rejected!
    assert(*tbl.lookup(t2) == 99);
}

static void test_timer_heap() {
    test_support::fake_clock clk(0ms);
    timer_heap heap;
    std::vector<int> fired;

    auto id1 = heap.schedule(clk.now() + 30ms, [&]() { fired.push_back(1); });
    (void)heap.schedule(clk.now() + 10ms, [&]() { fired.push_back(2); });
    auto id3 = heap.schedule(clk.now() + 20ms, [&]() { fired.push_back(3); });

    // Cancel id3 deterministically (TST-SIM-03)
    assert(heap.cancel(id3));
    assert(!heap.cancel(id3));

    // Reset id1 to 15ms (TST-SIM-04)
    auto id1_new = heap.reset(id1, clk.now() + 15ms, [&]() { fired.push_back(10); });
    assert(id1_new.valid());

    auto next = heap.next_timeout(clk.now());
    assert(next.has_value() && next->count() == 10);

    clk.advance(10ms);
    assert(heap.fire_due(clk.now()) == 1);
    assert((fired == std::vector<int>{2}));

    clk.advance(25ms);
    assert(heap.fire_due(clk.now()) == 1);
    assert((fired == std::vector<int>{2, 10}));  // id3 cancelled, old id1 replaced
    assert(heap.active_count() == 0);
}

static void test_send_queue() {
    send_queue_limits lim{};
    lim.max_data_bytes = 100;
    lim.high_watermark = 80;
    lim.low_watermark = 30;
    lim.max_control_bytes = 32;

    send_queue q(lim);
    auto r1 = q.enqueue(std::vector<std::uint8_t>(50, 0xAA));
    assert(r1.is_ok() && !r1.value().crossed_high);

    auto r2 = q.enqueue(std::vector<std::uint8_t>(40, 0xBB));
    assert(r2.is_ok() && r2.value().crossed_high);
    assert(q.is_above_high_watermark());

    // Exceeding max_data_bytes returns immediate backpressure_saturated (ADR-006)
    auto r3 = q.enqueue(std::vector<std::uint8_t>(20, 0xCC));
    assert(r3.is_err() && r3.error().code == error_code::backpressure_saturated);

    // Control frame still succeeds under separate K_max budget and preempts data!
    auto rc = q.enqueue(std::vector<std::uint8_t>{0x88, 0x00}, send_priority::control);
    assert(rc.is_ok());
    auto front = q.peek_front();
    assert(front.size() == 2 && front[0] == 0x88);
    (void)q.consume(2);
    assert(q.control_bytes() == 0);

    // Drain data below low watermark
    auto tr1 = q.consume(50);
    assert(!tr1.crossed_low && q.data_bytes() == 40);
    auto tr2 = q.consume(20);
    assert(tr2.crossed_low && !q.is_above_high_watermark());
}

struct capturing_sink final : log_sink {
    std::vector<std::string> messages;
    void write(log_level, std::string_view, std::string_view msg) override {
        messages.emplace_back(msg);
    }
};

static void test_observability_and_rng() {
    test_support::fake_clock clk(1000ms);
    capturing_sink sink;
    runtime_metrics metrics;
    rate_limited_logger logger(&sink, &clk, &metrics, 500ms);

    assert(logger.warn("tls", "first"));
    assert(!logger.warn("tls", "suppressed"));
    assert(metrics.warnings_suppressed.load() == 1);

    clk.advance(500ms);
    assert(logger.warn("tls", "second"));
    assert(sink.messages.size() == 2);

    // OS crypto_random_bytes (non-zero entropy check)
    std::array<std::uint8_t, 32> buf1{};
    std::array<std::uint8_t, 32> buf2{};
    assert(crypto_random_bytes(buf1).is_ok());
    assert(crypto_random_bytes(buf2).is_ok());
    assert(buf1 != buf2);
}

int main() {
    test_slot_table();
    test_timer_heap();
    test_send_queue();
    test_observability_and_rng();
    std::cout << "PASS test_core_primitives: slot_table, timer_heap, send_queue, observability, "
                 "crypto_random\n";
    return 0;
}
