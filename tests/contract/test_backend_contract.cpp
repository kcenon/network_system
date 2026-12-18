#if defined(_WIN32)
    #include <iostream>
int main() {
    std::cout << "[SKIP] POSIX socketpair test skipped on Windows (IOCP covered by E2E suites)\n";
    return 0;
}
#else
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Backend contract test suite (ISS-106, ISS-108 / TST-CON-01..04, TST-CON-08)
// Runs the exact same contract assertions against BOTH sim_backend and kqueue_backend!

    #include <fcntl.h>
    #include <sys/socket.h>
    #include <unistd.h>

    #include <cassert>
    #include <cstring>
    #include <iostream>
    #include <thread>
    #include <vector>

    #include "backend/backend_factory.h"
    #include "backend/kqueue_backend.h"
    #include "core/io_backend.h"
    #include "sim_backend.h"

using namespace kcenon::network::internal;

static void run_backend_contract(io_backend& be, native_socket_t fd_a, native_socket_t fd_b,
                                 const char* name) {
    assert(be.attach(fd_a, io_token{1, 1}).is_ok());
    assert(be.attach(fd_b, io_token{2, 1}).is_ok());

    char rx_buf[64]{};
    io_op rx_op{io_token{2, 1}, io_op_kind::recv, fd_b, rx_buf, sizeof(rx_buf)};
    assert(be.submit(&rx_op).is_ok());

    const char payload[] = "contract-echo-payload";
    io_op tx_op{io_token{1, 1}, io_op_kind::send, fd_a, const_cast<char*>(payload),
                sizeof(payload) - 1};
    assert(be.submit(&tx_op).is_ok());

    bool got_send = false;
    bool got_recv = false;
    std::vector<io_completion> out;
    for (int iter = 0; iter < 10 && !(got_send && got_recv); ++iter) {
        out.clear();
        be.wait(std::chrono::milliseconds(50), out);
        for (const auto& c : out) {
            assert(c.err == 0);
            if (c.kind == io_op_kind::send) {
                assert(c.bytes == sizeof(payload) - 1);
                got_send = true;
            } else if (c.kind == io_op_kind::recv) {
                assert(c.bytes == sizeof(payload) - 1);
                assert(std::memcmp(rx_buf, payload, c.bytes) == 0);
                got_recv = true;
            }
        }
    }
    assert(got_send && got_recv);

    // Cancel pending recv yields exactly one cancelled completion
    io_op rx_cancel{io_token{2, 1}, io_op_kind::recv, fd_b, rx_buf, sizeof(rx_buf)};
    assert(be.submit(&rx_cancel).is_ok());
    be.cancel(&rx_cancel);
    be.cancel(&rx_cancel);  // idempotent (REQ-RT-11)

    out.clear();
    be.wait(std::chrono::milliseconds(10), out);
    assert(out.size() == 1 && out[0].err == kcenon::network::error_code::cancelled);

    be.detach(fd_a, io_token{1, 1});
    be.detach(fd_b, io_token{2, 1});
    std::cout << "PASS contract suite on backend: " << name << "\n";
}

int main() {
    // 1. sim_backend
    {
        kcenon::network::test_support::sim_backend sim(12345);
        auto [a, b] = sim.create_connected_pair();
        run_backend_contract(sim, a, b, "sim_backend");
    }

    // 2. Default OS backend via factory (kqueue on macOS / epoll on Linux / iocp on Windows)
    #if defined(__APPLE__) || defined(__linux__)
    {
        auto be = create_default_os_backend();
        assert(be != nullptr);
        assert(!default_os_backend_name().empty());
        int sv[2]{-1, -1};
        assert(::socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
        for (int fd : sv) {
            int fl = ::fcntl(fd, F_GETFL, 0);
            assert(::fcntl(fd, F_SETFL, fl | O_NONBLOCK) == 0);
        }
        run_backend_contract(*be, sv[0], sv[1], std::string(default_os_backend_name()).c_str());
        ::close(sv[0]);
        ::close(sv[1]);

        // Also verify datagram socketpair (TST-CON-07)
        int dsv[2]{-1, -1};
        assert(::socketpair(AF_UNIX, SOCK_DGRAM, 0, dsv) == 0);
        for (int fd : dsv) {
            int fl = ::fcntl(fd, F_GETFL, 0);
            assert(::fcntl(fd, F_SETFL, fl | O_NONBLOCK) == 0);
        }
        assert(be->attach(dsv[0], io_token{10, 1}).is_ok());
        assert(be->attach(dsv[1], io_token{11, 1}).is_ok());
        char dgram_rx[64]{};
        io_op drx{io_token{11, 1}, io_op_kind::dgram_recv, dsv[1], dgram_rx, sizeof(dgram_rx)};
        assert(be->submit(&drx).is_ok());
        const char dmsg[] = "udp-dgram-ok";
        io_op dtx{io_token{10, 1}, io_op_kind::dgram_send, dsv[0], const_cast<char*>(dmsg),
                  sizeof(dmsg) - 1};
        assert(be->submit(&dtx).is_ok());
        bool got_drx = false;
        std::vector<io_completion> dout;
        for (int i = 0; i < 10 && !got_drx; ++i) {
            dout.clear();
            be->wait(std::chrono::milliseconds(50), dout);
            for (const auto& c : dout) {
                if (c.kind == io_op_kind::dgram_recv) {
                    assert(c.err == 0 && c.bytes == sizeof(dmsg) - 1);
                    assert(std::memcmp(dgram_rx, dmsg, c.bytes) == 0);
                    got_drx = true;
                }
            }
        }
        assert(got_drx);
        be->detach(dsv[0], io_token{10, 1});
        be->detach(dsv[1], io_token{11, 1});
        ::close(dsv[0]);
        ::close(dsv[1]);
        std::cout << "PASS datagram contract on backend: " << default_os_backend_name() << "\n";
    }
    #endif
    return 0;
}

#endif
