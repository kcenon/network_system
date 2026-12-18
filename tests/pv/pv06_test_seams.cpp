// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// PV-06 (ISS-033 / WBS-0.29): Test seams prototype (sim_backend, seeded determinism, fault
// injection, exactly-once completion).
#include <cassert>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include "sim_backend.h"

static std::vector<std::uint32_t> run_seeded_scenario(std::uint64_t seed) {
    using namespace kcenon::network::internal;
    kcenon::network::test_support::sim_backend sim(seed);
    auto [a1, b1] = sim.create_connected_pair();
    auto [a2, b2] = sim.create_connected_pair();
    auto [a3, b3] = sim.create_connected_pair();

    assert(sim.attach(a1, io_token{1, 1}).is_ok());
    assert(sim.attach(a2, io_token{2, 1}).is_ok());
    assert(sim.attach(a3, io_token{3, 1}).is_ok());

    const char* msg = "hello";
    io_op s1{io_token{1, 1}, io_op_kind::send, a1, const_cast<char*>(msg), 5};
    io_op s2{io_token{2, 1}, io_op_kind::send, a2, const_cast<char*>(msg), 5};
    io_op s3{io_token{3, 1}, io_op_kind::send, a3, const_cast<char*>(msg), 5};

    assert(sim.submit(&s1).is_ok());
    assert(sim.submit(&s2).is_ok());
    assert(sim.submit(&s3).is_ok());

    std::vector<io_completion> out;
    sim.wait(std::chrono::milliseconds(0), out);
    assert(out.size() == 3);

    std::vector<std::uint32_t> order;
    for (const auto& c : out) {
        order.push_back(c.token.slot);
    }
    return order;
}

int main() {
    using namespace kcenon::network::internal;

    // 1. Seed reproducibility (REQ-TST-03)
    auto r1 = run_seeded_scenario(0xDEADBEEFULL);
    auto r2 = run_seeded_scenario(0xDEADBEEFULL);
    assert(r1 == r2);

    // 2. Partial send/recv + cancellation + exactly-once completion (REQ-RT-11)
    kcenon::network::test_support::sim_backend sim(42);
    sim.set_max_chunk(3);
    auto [a, b] = sim.create_connected_pair();
    assert(sim.attach(a, io_token{10, 1}).is_ok());
    assert(sim.attach(b, io_token{11, 1}).is_ok());

    char rx_buf[16]{};
    io_op rx_op{io_token{11, 1}, io_op_kind::recv, b, rx_buf, sizeof(rx_buf)};
    assert(sim.submit(&rx_op).is_ok());

    const char payload[] = "abcdef";
    io_op tx_op{io_token{10, 1}, io_op_kind::send, a, const_cast<char*>(payload), 6};
    assert(sim.submit(&tx_op).is_ok());

    // Attempting to cancel an already completed op must NOT produce a duplicate completion
    sim.cancel(&rx_op);

    std::vector<io_completion> out;
    sim.wait(std::chrono::milliseconds(0), out);
    assert(out.size() == 2);  // 1 send + 1 recv, NO duplicate cancel completion
    assert(std::memcmp(rx_buf, "abc", 3) == 0);

    // 3. Fault injection (REQ-RT-19)
    sim.inject_fault(io_op_kind::send, kcenon::network::error_code::io_error, 1);
    io_op fault_tx{io_token{10, 1}, io_op_kind::send, a, const_cast<char*>(payload), 6};
    assert(sim.submit(&fault_tx).is_ok());
    out.clear();
    sim.wait(std::chrono::milliseconds(0), out);
    assert(out.size() == 1);
    assert(out[0].err == kcenon::network::error_code::io_error);

    std::cout << "PASS PV-06: sim_backend seeded determinism, partial transfer, exactly-once CAS, "
                 "fault injection\n";
    return 0;
}
