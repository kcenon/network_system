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

// Transport layer integration tests (ISS-110, 112, 117, 118, 151)
// Exercises stream_conn, listener, datagram_sock, and udp_facade over real OS backend + event_loop.

    #include <fcntl.h>
    #include <kcenon/network/facade/udp_facade.h>
    #include <sys/socket.h>
    #include <unistd.h>

    #include <array>
    #include <cassert>
    #include <cstring>
    #include <iostream>
    #include <string>
    #include <vector>

    #include "backend/backend_factory.h"
    #include "core/event_loop.h"
    #include "fake_clock.h"
    #include "sim_backend.h"
    #include "transport/datagram_sock.h"
    #include "transport/listener.h"
    #include "transport/stream_conn.h"

using namespace kcenon::network;
using namespace kcenon::network::internal;
using namespace kcenon::network::test_support;

static void test_stream_conn_real_os_roundtrip() {
    auto be = create_default_os_backend();
    assert(be != nullptr);
    fake_clock clk;
    event_loop loop(be.get(), &clk);
    runtime_metrics metrics;

    int sv[2]{-1, -1};
    assert(::socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
    for (int fd : sv) {
        int fl = ::fcntl(fd, F_GETFL, 0);
        assert(::fcntl(fd, F_SETFL, fl | O_NONBLOCK) == 0);
    }

    // REQ-SEC-12: reject 0 queue limit or 0 timeout
    {
        stream_conn_config bad{};
        bad.queue_limits.max_data_bytes = 0;
        assert(stream_conn::create(be.get(), &loop, sv[0], io_token{99, 1}, bad).is_err());

        stream_conn_config bad_tm{};
        bad_tm.write_stall_timeout = std::chrono::milliseconds(0);
        assert(stream_conn::create(be.get(), &loop, sv[0], io_token{99, 1}, bad_tm).is_err());
    }

    stream_conn_config cfg{};
    auto c1_res = stream_conn::create(be.get(), &loop, sv[0], io_token{1, 1}, cfg, &metrics);
    auto c2_res = stream_conn::create(be.get(), &loop, sv[1], io_token{2, 1}, cfg, &metrics);
    assert(c1_res.is_ok() && c2_res.is_ok());
    auto c1 = std::move(c1_res.value());
    auto c2 = std::move(c2_res.value());

    loop.set_completion_handler([&](const io_completion& c) {
        if (c.token == c1->token())
            c1->on_completion(c);
        else if (c.token == c2->token())
            c2->on_completion(c);
    });

    std::string received;
    c2->set_recv_callback([&](const std::uint8_t* data, std::size_t n) {
        received.append(reinterpret_cast<const char*>(data), n);
    });
    assert(c2->start_read().is_ok());

    const std::string msg = "hello-stream-conn-over-kqueue";
    std::vector<std::uint8_t> payload(msg.begin(), msg.end());
    assert(c1->send(std::move(payload)).is_ok());

    for (int i = 0; i < 10 && received.size() < msg.size(); ++i) {
        loop.run_once(std::chrono::milliseconds(20));
    }
    assert(received == msg);
    assert(metrics.bytes_sent.load() == msg.size());
    assert(metrics.bytes_received.load() == msg.size());

    c1->close();
    c2->close();
    ::close(sv[0]);
    ::close(sv[1]);
}

static void test_stream_conn_backpressure_and_write_stall() {
    sim_backend sim(777);
    fake_clock clk;
    event_loop loop(&sim, &clk);
    auto [fd_a, fd_b] = sim.create_connected_pair();

    stream_conn_config cfg{};
    cfg.queue_limits.max_data_bytes = 64;
    cfg.queue_limits.high_watermark = 32;
    cfg.queue_limits.low_watermark = 16;
    cfg.queue_limits.max_control_bytes = 32;
    cfg.write_stall_timeout = std::chrono::seconds(30);

    auto c_res = stream_conn::create(&sim, &loop, fd_a, io_token{10, 1}, cfg);
    assert(c_res.is_ok());
    auto conn = std::move(c_res.value());

    bool closed_by_timeout = false;
    conn->set_close_callback([&](int err) {
        if (err == error_code::timed_out)
            closed_by_timeout = true;
    });

    // Queue data up to cap without draining completions -> triggers write stall after 30s
    assert(conn->send(std::vector<std::uint8_t>(48, 0xAA)).is_ok());
    auto sat = conn->send(std::vector<std::uint8_t>(32, 0xBB));
    assert(sat.is_err() && sat.error().code == error_code::backpressure_saturated);

    // Control priority still succeeds under data saturation (ADR-006)
    assert(conn->send(std::vector<std::uint8_t>(8, 0x01), send_priority::control).is_ok());

    // Advance clock past 30s write_stall_timeout (WBS-0.17)
    clk.advance(std::chrono::seconds(31));
    loop.run_once(std::chrono::milliseconds(0));
    assert(closed_by_timeout && conn->is_closed());
}

static void test_listener_cap_and_datagram_sock() {
    auto be = create_default_os_backend();
    assert(be != nullptr);
    fake_clock clk;
    event_loop loop(be.get(), &clk);
    runtime_metrics metrics;

    // Listener rejects max_connections == 0 (REQ-SEC-12)
    sim_backend sim(888);
    {
        listener_config bad{0};
        assert(listener::create(&sim, 42, io_token{5, 1}, bad).is_err());
    }
    {
        listener_config cfg{2};
        auto l_res = listener::create(&sim, 42, io_token{5, 1}, cfg, &metrics);
        assert(l_res.is_ok());
        auto& l = *l_res.value();
        assert(l.try_admit_connection());
        assert(l.try_admit_connection());
        assert(!l.try_admit_connection());  // capped at 2
        assert(l.active_connections() == 2);
        assert(l.rejected_connections() == 1);
        l.notify_connection_closed();
        assert(l.try_admit_connection());
        assert(l.active_connections() == 2);
    }

    // Datagram socket over real AF_UNIX SOCK_DGRAM + OS backend
    int dsv[2]{-1, -1};
    assert(::socketpair(AF_UNIX, SOCK_DGRAM, 0, dsv) == 0);
    for (int fd : dsv) {
        int fl = ::fcntl(fd, F_GETFL, 0);
        assert(::fcntl(fd, F_SETFL, fl | O_NONBLOCK) == 0);
    }

    auto ds1_res = datagram_sock::create(be.get(), dsv[0], io_token{20, 1});
    auto ds2_res = datagram_sock::create(be.get(), dsv[1], io_token{21, 1});
    assert(ds1_res.is_ok() && ds2_res.is_ok());
    auto ds1 = std::move(ds1_res.value());
    auto ds2 = std::move(ds2_res.value());

    loop.set_completion_handler([&](const io_completion& c) {
        if (c.token == io_token{20, 1})
            ds1->on_completion(c);
        else if (c.token == io_token{21, 1})
            ds2->on_completion(c);
    });

    std::string rx_dgram;
    ds2->set_recv_callback([&](const std::uint8_t* p, std::size_t n) {
        rx_dgram.assign(reinterpret_cast<const char*>(p), n);
    });
    assert(ds2->start_read().is_ok());

    const std::string dmsg = "datagram-transport-ok";
    assert(ds1->send_datagram(std::vector<std::uint8_t>(dmsg.begin(), dmsg.end())).is_ok());
    for (int i = 0; i < 10 && rx_dgram.empty(); ++i) {
        loop.run_once(std::chrono::milliseconds(20));
    }
    assert(rx_dgram == dmsg);

    ds1->close();
    ds2->close();
    ::close(dsv[0]);
    ::close(dsv[1]);

    // Public udp_facade validation (ISS-151)
    {
        facade::udp_facade::server_config bad_s{};
        bad_s.max_datagram_size = 0;
        assert(facade::udp_facade::create_server(bad_s).is_err());

        facade::udp_facade::server_config good_s{};
        good_s.port = 9001;
        auto srv = facade::udp_facade::create_server(good_s);
        assert(srv.is_ok());
        assert(srv.value()->start(9001).is_ok());
        assert(srv.value()->is_running());
        assert(srv.value()->stop().is_ok());

        facade::udp_facade::client_config good_c{};
        good_c.host = "127.0.0.1";
        good_c.port = 9001;
        auto cli = facade::udp_facade::create_client(good_c);
        assert(cli.is_ok());
        assert(cli.value()->start("127.0.0.1", 9001).is_ok());
        assert(cli.value()->send({'p', 'i', 'n', 'g'}).is_ok());
        assert(cli.value()->stop().is_ok());
    }
}

static void test_stream_conn_partial_write_control_preemption_and_lazy_timeouts() {
    sim_backend sim(991);
    sim.set_max_chunk(5);
    fake_clock clk(std::chrono::milliseconds(1000));
    event_loop loop(&sim, &clk);
    auto [fd_a, fd_b] = sim.create_connected_pair();

    stream_conn_config cfg_a{};
    cfg_a.write_stall_timeout = std::chrono::seconds(30);
    cfg_a.read_idle_timeout = std::chrono::seconds(10);

    stream_conn_config cfg_b{};
    cfg_b.write_stall_timeout = std::chrono::seconds(30);
    cfg_b.read_idle_timeout = std::chrono::seconds(10);

    auto ra = stream_conn::create(&sim, &loop, fd_a, io_token{30, 1}, cfg_a);
    auto rb = stream_conn::create(&sim, &loop, fd_b, io_token{31, 1}, cfg_b);
    assert(ra.is_ok() && rb.is_ok());
    auto ca = std::move(ra.value());
    auto cb = std::move(rb.value());

    std::string rx_b;
    int cb_close_err = 0;
    cb->set_recv_callback([&](const std::uint8_t* p, std::size_t n) {
        rx_b.append(reinterpret_cast<const char*>(p), n);
    });
    cb->set_close_callback([&](int err) { cb_close_err = err; });

    loop.set_completion_handler([&](const io_completion& c) {
        if (c.token == ca->token()) {
            ca->on_completion(c);
        } else if (c.token == cb->token()) {
            cb->on_completion(c);
        }
    });
    assert(cb->start_read().is_ok());

    // Start 16-byte data write; sim writes first 5 bytes ("01234") synchronously.
    const std::string data_msg = "0123456789ABCDEF";
    assert(ca->send(std::vector<std::uint8_t>(data_msg.begin(), data_msg.end())).is_ok());

    // Enqueue control frame while the partial data write completion is pending.
    const std::string ctrl_msg = "CTRL";
    assert(ca->send(std::vector<std::uint8_t>(ctrl_msg.begin(), ctrl_msg.end()),
                    send_priority::control)
               .is_ok());

    for (int i = 0; i < 16 && rx_b.size() < data_msg.size() + ctrl_msg.size(); ++i) {
        loop.run_once(std::chrono::milliseconds(0));
    }
    // First 5-byte in-flight data slice completed, then control frame preempted remaining data.
    assert(rx_b == "01234CTRL56789ABCDEF");
    assert(ca->queued_data_bytes() == 0 && ca->queued_control_bytes() == 0);

    // Lazy idle timeout: activity at +6s keeps connection alive past initial 10s mark.
    clk.advance(std::chrono::seconds(6));
    assert(ca->send(std::vector<std::uint8_t>{'X'}).is_ok());
    for (int i = 0; i < 4 && rx_b.back() != 'X'; ++i) {
        loop.run_once(std::chrono::milliseconds(0));
    }
    assert(rx_b.back() == 'X');

    clk.advance(std::chrono::seconds(6));  // 12s since start, 6s since last read
    loop.run_once(std::chrono::milliseconds(0));
    assert(!cb->is_closed());

    // Now advance past 10s with no reads -> lazy timer fires and closes connection.
    clk.advance(std::chrono::seconds(5));
    for (int i = 0; i < 4 && !cb->is_closed(); ++i) {
        loop.run_once(std::chrono::milliseconds(0));
    }
    assert(cb->is_closed() && cb_close_err == error_code::timed_out);
    ca->close();
}

static void test_stream_conn_multichunk_scatter_and_backend_fairness() {
    auto be = create_default_os_backend();
    assert(be != nullptr);
    fake_clock clk;
    event_loop loop(be.get(), &clk);

    int sv[2]{-1, -1};
    assert(::socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
    for (int fd : sv) {
        int fl = ::fcntl(fd, F_GETFL, 0);
        assert(::fcntl(fd, F_SETFL, fl | O_NONBLOCK) == 0);
    }

    auto ra = stream_conn::create(be.get(), &loop, sv[0], io_token{40, 1});
    auto rb = stream_conn::create(be.get(), &loop, sv[1], io_token{41, 1});
    assert(ra.is_ok() && rb.is_ok());
    auto ca = std::move(ra.value());
    auto cb = std::move(rb.value());

    std::string received;
    cb->set_recv_callback([&](const std::uint8_t* p, std::size_t n) {
        received.append(reinterpret_cast<const char*>(p), n);
    });
    loop.set_completion_handler([&](const io_completion& c) {
        if (c.token == ca->token()) {
            ca->on_completion(c);
        } else if (c.token == cb->token()) {
            cb->on_completion(c);
        }
    });
    assert(cb->start_read().is_ok());

    // Submit initial chunk + 7 queued chunks so subsequent flush uses scatter-gather writev.
    std::string expected;
    for (int i = 0; i < 8; ++i) {
        std::string part = "[chunk-" + std::to_string(i) + "]";
        expected += part;
        assert(ca->send(std::vector<std::uint8_t>(part.begin(), part.end())).is_ok());
    }
    for (int i = 0; i < 20 && received.size() < expected.size(); ++i) {
        loop.run_once(std::chrono::milliseconds(10));
    }
    assert(received == expected);

    // Backend immediate_ready_ non-starvation check: arm OS recv while flooding immediate sends.
    ca->close();
    cb->close();
    ::close(sv[0]);
    ::close(sv[1]);

    int fds[2]{-1, -1};
    assert(::socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
    for (int fd : fds) {
        int fl = ::fcntl(fd, F_GETFL, 0);
        assert(::fcntl(fd, F_SETFL, fl | O_NONBLOCK) == 0);
    }
    assert(be->attach(fds[0], io_token{50, 1}).is_ok());
    assert(be->attach(fds[1], io_token{51, 1}).is_ok());

    std::array<char, 64> rx_buf{};
    io_op rx_op{io_token{51, 1}, io_op_kind::recv, fds[1], rx_buf.data(), rx_buf.size()};
    assert(be->submit(&rx_op).is_ok());

    const char ping[5] = "ping";
    std::vector<io_op> tx_ops(16);
    std::size_t tx_done = 0;
    bool rx_done = false;
    auto submit_tx = [&](std::size_t idx) {
        tx_ops[idx].reset(io_token{50, 1}, io_op_kind::send, fds[0]);
        tx_ops[idx].buf = const_cast<char*>(ping);
        tx_ops[idx].len = 4;
        assert(be->submit(&tx_ops[idx]).is_ok());
    };
    submit_tx(0);

    std::vector<io_completion> batch;
    for (int round = 0; round < 20 && !rx_done; ++round) {
        batch.clear();
        (void)be->wait(std::chrono::milliseconds(10), batch);
        for (const auto& c : batch) {
            if (c.token == io_token{51, 1} && c.kind == io_op_kind::recv) {
                rx_done = true;
            } else if (c.token == io_token{50, 1} && c.kind == io_op_kind::send) {
                ++tx_done;
                if (tx_done < tx_ops.size()) {
                    submit_tx(tx_done);
                }
            }
        }
    }
    assert(rx_done);
    be->detach(fds[0], io_token{50, 1});
    be->detach(fds[1], io_token{51, 1});
    ::close(fds[0]);
    ::close(fds[1]);
}

int main() {
    test_stream_conn_real_os_roundtrip();
    test_stream_conn_backpressure_and_write_stall();
    test_listener_cap_and_datagram_sock();
    test_stream_conn_partial_write_control_preemption_and_lazy_timeouts();
    test_stream_conn_multichunk_scatter_and_backend_fairness();
    std::cout << "PASS test_transport_layer: stream_conn, write_stall(30s), backpressure, listener "
                 "cap, datagram_sock, udp_facade\n";
    return 0;
}

#endif
