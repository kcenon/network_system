// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Resilience Test Suite (Wave 1-B):
// Verifies production stability under adversarial / high-stress conditions over real OS loopback:
//   1. Connection storm exceeding max_connections (admission cap + healthy isolation + recovery)
//   2. Per-IP connection cap (max_connections_per_ip enforcement + decrement on close)
//   3. Slowloris / idle connection reaping via read_idle_timeout + active keepalive immunity
//   4. Slow consumer backpressure saturation (-607) + write_stall_timeout + healthy peer isolation
//   5. Abrupt RST / rapid churn storm with FD leak verification (POSIX)

#include <kcenon/network/network_system.h>

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#if !defined(_WIN32)
    #include <arpa/inet.h>
    #include <dirent.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <unistd.h>
#endif

using namespace kcenon::network;
using namespace std::chrono_literals;

namespace {

template <typename Pred>
bool wait_until(Pred&& pred, std::chrono::milliseconds timeout = 5000ms) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        if (pred())
            return true;
        std::this_thread::sleep_for(5ms);
    }
    return pred();
}

#if !defined(_WIN32)
int count_open_fds() {
    #if defined(__APPLE__)
    const char* fd_dir = "/dev/fd";
    #else
    const char* fd_dir = "/proc/self/fd";
    #endif
    DIR* dir = ::opendir(fd_dir);
    if (!dir)
        return -1;
    int count = 0;
    while (struct dirent* ent = ::readdir(dir)) {
        if (ent->d_name[0] == '.')
            continue;
        ++count;
    }
    ::closedir(dir);
    return count;
}

int connect_raw_loopback(std::uint16_t port) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
        return -1;
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        ::close(fd);
        return -1;
    }
    return fd;
}
#endif

// Helper: verify a connected tcp client can roundtrip an echo payload
bool verify_echo(const std::shared_ptr<interfaces::i_protocol_client>& cli,
                 const std::string& payload, std::chrono::milliseconds timeout = 3000ms) {
    if (!wait_until([&]() { return cli->is_connected(); }, timeout))
        return false;

    struct echo_state {
        std::mutex mu;
        std::string rx;
        std::string expected;
        std::atomic<bool> done{false};
    };
    auto state = std::make_shared<echo_state>();
    state->expected = payload;

    cli->set_receive_callback([state](const std::vector<std::uint8_t>& data) {
        std::lock_guard<std::mutex> lk(state->mu);
        state->rx.append(reinterpret_cast<const char*>(data.data()), data.size());
        if (state->rx == state->expected) {
            state->done.store(true, std::memory_order_release);
        }
    });
    auto res = cli->send(std::vector<std::uint8_t>(payload.begin(), payload.end()));
    if (res.is_err()) {
        cli->set_receive_callback(nullptr);
        return false;
    }
    const bool ok =
        wait_until([state]() { return state->done.load(std::memory_order_acquire); }, timeout);
    cli->set_receive_callback(nullptr);
    return ok;
}

// ---------------------------------------------------------------------------
// 1. Connection storm exceeding max_connections
// ---------------------------------------------------------------------------
void test_connection_storm_max_connections() {
    constexpr std::uint16_t k_port = 19601;
    constexpr std::size_t k_cap = 4;
    constexpr int k_storm_clients = 12;

    execution_env env(execution_env_options{1, 2, 64});
    runtime_metrics srv_metrics{};

    facade::tcp_server_config scfg{};
    scfg.server_id = "resilience_max_conn_srv";
    scfg.bind_address = "127.0.0.1";
    scfg.port = k_port;
    scfg.max_connections = k_cap;
    scfg.max_connections_per_ip = 0;  // unlimited per IP
    scfg.read_idle_timeout = 10000ms;
    scfg.write_stall_timeout = 5000ms;

    auto srv_res = facade::tcp_facade::create_server(scfg, &srv_metrics, nullptr, &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());

    std::atomic<int> active{0};
    std::atomic<int> max_observed{0};
    srv->set_connection_callback([&](std::shared_ptr<interfaces::i_session> sess) {
        int cur = active.fetch_add(1, std::memory_order_acq_rel) + 1;
        int prev = max_observed.load(std::memory_order_relaxed);
        while (cur > prev && !max_observed.compare_exchange_weak(prev, cur)) {
        }
        sess->set_receive_callback(
            [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
    });
    srv->set_disconnection_callback(
        [&](std::string_view) { active.fetch_sub(1, std::memory_order_acq_rel); });

    assert(srv->start(k_port).is_ok());

    // Fill server to exact capacity with healthy clients
    std::vector<std::shared_ptr<interfaces::i_protocol_client>> healthy;
    for (std::size_t i = 0; i < k_cap; ++i) {
        auto cres = facade::tcp_facade::create_client_secure("healthy_" + std::to_string(i),
                                                             transport_security::plaintext(),
                                                             nullptr, nullptr, &env);
        assert(cres.is_ok());
        auto cli = std::move(cres.value());
        assert(cli->start("127.0.0.1", k_port).is_ok());
        healthy.push_back(std::move(cli));
    }

    assert(wait_until(
        [&]() { return active.load(std::memory_order_acquire) == static_cast<int>(k_cap); }));
    for (std::size_t i = 0; i < k_cap; ++i) {
        assert(verify_echo(healthy[i], "pre-storm-" + std::to_string(i)));
    }

    // Launch storm exceeding max_connections
    std::vector<std::shared_ptr<interfaces::i_protocol_client>> storm;
    for (int i = 0; i < k_storm_clients; ++i) {
        auto cres = facade::tcp_facade::create_client_secure(
            "storm_" + std::to_string(i), transport_security::plaintext(), nullptr, nullptr, &env);
        assert(cres.is_ok());
        auto cli = std::move(cres.value());
        (void)cli->start("127.0.0.1", k_port);
        storm.push_back(std::move(cli));
    }

    std::this_thread::sleep_for(150ms);

    // Server must never exceed max_connections
    assert(max_observed.load(std::memory_order_acquire) <= static_cast<int>(k_cap));
    assert(active.load(std::memory_order_acquire) == static_cast<int>(k_cap));

    // Existing healthy clients must remain completely unaffected
    for (std::size_t i = 0; i < k_cap; ++i) {
        assert(verify_echo(healthy[i], "during-storm-" + std::to_string(i)));
    }

    for (auto& c : storm) {
        (void)c->stop();
    }
    for (auto& c : healthy) {
        assert(c->stop().is_ok());
    }
    assert(wait_until([&]() { return active.load(std::memory_order_acquire) == 0; }));

    // Recovery: a fresh client must be admitted and echo cleanly after storm subsides
    auto rec_res = facade::tcp_facade::create_client_secure(
        "recovery_cli", transport_security::plaintext(), nullptr, nullptr, &env);
    assert(rec_res.is_ok());
    auto rec_cli = std::move(rec_res.value());
    assert(rec_cli->start("127.0.0.1", k_port).is_ok());
    assert(wait_until([&]() { return rec_cli->is_connected(); }));
    assert(verify_echo(rec_cli, "post-storm-recovery-ok"));

    assert(rec_cli->stop().is_ok());
    assert(srv->stop().is_ok());
    assert(srv_metrics.connections_accepted.load(std::memory_order_relaxed) >= k_cap + 1);
    std::cout << "[PASS] test_connection_storm_max_connections\n";
}

// ---------------------------------------------------------------------------
// 2. Per-IP connection cap (max_connections_per_ip)
// ---------------------------------------------------------------------------
void test_per_ip_connection_limit() {
    constexpr std::uint16_t k_port = 19602;
    constexpr std::size_t k_per_ip_cap = 3;

    execution_env env(execution_env_options{1, 2, 64});
    runtime_metrics srv_metrics{};

    facade::tcp_server_config scfg{};
    scfg.server_id = "resilience_per_ip_srv";
    scfg.bind_address = "127.0.0.1";
    scfg.port = k_port;
    scfg.max_connections = 16;
    scfg.max_connections_per_ip = k_per_ip_cap;
    scfg.read_idle_timeout = 10000ms;
    scfg.write_stall_timeout = 5000ms;

    auto srv_res = facade::tcp_facade::create_server(scfg, &srv_metrics, nullptr, &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());

    std::atomic<int> active{0};
    std::atomic<int> max_observed{0};
    srv->set_connection_callback([&](std::shared_ptr<interfaces::i_session> sess) {
        int cur = active.fetch_add(1, std::memory_order_acq_rel) + 1;
        int prev = max_observed.load(std::memory_order_relaxed);
        while (cur > prev && !max_observed.compare_exchange_weak(prev, cur)) {
        }
        sess->set_receive_callback(
            [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
    });
    srv->set_disconnection_callback(
        [&](std::string_view) { active.fetch_sub(1, std::memory_order_acq_rel); });

    assert(srv->start(k_port).is_ok());

    std::vector<std::shared_ptr<interfaces::i_protocol_client>> clients;
    for (std::size_t i = 0; i < k_per_ip_cap; ++i) {
        auto cres = facade::tcp_facade::create_client_secure(
            "per_ip_" + std::to_string(i), transport_security::plaintext(), nullptr, nullptr, &env);
        assert(cres.is_ok());
        auto cli = std::move(cres.value());
        assert(cli->start("127.0.0.1", k_port).is_ok());
        clients.push_back(std::move(cli));
    }

    assert(wait_until([&]() {
        return active.load(std::memory_order_acquire) == static_cast<int>(k_per_ip_cap);
    }));

    // Excess connections from the same IP (127.0.0.1) must be rejected
    std::vector<std::shared_ptr<interfaces::i_protocol_client>> excess;
    for (int i = 0; i < 4; ++i) {
        auto cres = facade::tcp_facade::create_client_secure("per_ip_excess_" + std::to_string(i),
                                                             transport_security::plaintext(),
                                                             nullptr, nullptr, &env);
        assert(cres.is_ok());
        auto cli = std::move(cres.value());
        (void)cli->start("127.0.0.1", k_port);
        excess.push_back(std::move(cli));
    }

    std::this_thread::sleep_for(150ms);
    assert(max_observed.load(std::memory_order_acquire) <= static_cast<int>(k_per_ip_cap));
    assert(active.load(std::memory_order_acquire) == static_cast<int>(k_per_ip_cap));

    for (auto& c : excess) {
        (void)c->stop();
    }

    // Close one admitted client -> per-IP counter must decrement and allow a replacement
    assert(clients.back()->stop().is_ok());
    clients.pop_back();
    assert(wait_until([&]() {
        return active.load(std::memory_order_acquire) == static_cast<int>(k_per_ip_cap - 1);
    }));

    auto repl_res = facade::tcp_facade::create_client_secure(
        "per_ip_replacement", transport_security::plaintext(), nullptr, nullptr, &env);
    assert(repl_res.is_ok());
    auto repl = std::move(repl_res.value());
    assert(repl->start("127.0.0.1", k_port).is_ok());
    assert(wait_until([&]() {
        return active.load(std::memory_order_acquire) == static_cast<int>(k_per_ip_cap);
    }));
    assert(verify_echo(repl, "per-ip-slot-reclaimed"));

    assert(repl->stop().is_ok());
    for (auto& c : clients) {
        assert(c->stop().is_ok());
    }
    assert(srv->stop().is_ok());
    std::cout << "[PASS] test_per_ip_connection_limit\n";
}

// ---------------------------------------------------------------------------
// 3. Slowloris / read_idle_timeout reaping vs active keepalive
// ---------------------------------------------------------------------------
void test_slowloris_read_idle_timeout() {
    constexpr std::uint16_t k_port = 19603;

    execution_env env(execution_env_options{1, 2, 64});
    runtime_metrics srv_metrics{};

    facade::tcp_server_config scfg{};
    scfg.server_id = "resilience_slowloris_srv";
    scfg.bind_address = "127.0.0.1";
    scfg.port = k_port;
    scfg.max_connections = 16;
    scfg.read_idle_timeout = 500ms;
    scfg.write_stall_timeout = 5000ms;

    auto srv_res = facade::tcp_facade::create_server(scfg, &srv_metrics, nullptr, &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());

    std::atomic<int> active{0};
    std::atomic<int> disconnects{0};
    srv->set_connection_callback([&](std::shared_ptr<interfaces::i_session> sess) {
        active.fetch_add(1, std::memory_order_acq_rel);
        sess->set_receive_callback(
            [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
    });
    srv->set_disconnection_callback([&](std::string_view) {
        active.fetch_sub(1, std::memory_order_acq_rel);
        disconnects.fetch_add(1, std::memory_order_acq_rel);
    });

    assert(srv->start(k_port).is_ok());

    // Client A: Slowloris (connects and sends nothing)
    auto idle_res = facade::tcp_facade::create_client_secure(
        "slowloris_idle", transport_security::plaintext(), nullptr, nullptr, &env);
    assert(idle_res.is_ok());
    auto idle_cli = std::move(idle_res.value());
    assert(idle_cli->start("127.0.0.1", k_port).is_ok());

    // Client B: Active (sends periodic pings faster than read_idle_timeout)
    auto act_res = facade::tcp_facade::create_client_secure(
        "active_keepalive", transport_security::plaintext(), nullptr, nullptr, &env);
    assert(act_res.is_ok());
    auto act_cli = std::move(act_res.value());
    assert(act_cli->start("127.0.0.1", k_port).is_ok());

    assert(wait_until(
        [&]() { return active.load(std::memory_order_acquire) == 2 && act_cli->is_connected(); }));

    // Keep active client alive past read_idle_timeout while idle client stalls
    for (int i = 0; i < 8; ++i) {
        assert(verify_echo(act_cli, "ping-" + std::to_string(i), 2000ms));
        std::this_thread::sleep_for(100ms);
    }

    // Idle client must have been reaped by read_idle_timeout; active client must still be up
    assert(wait_until([&]() { return disconnects.load(std::memory_order_acquire) >= 1; }, 2000ms));
    assert(active.load(std::memory_order_acquire) == 1);
    assert(srv_metrics.timeouts_fired.load(std::memory_order_relaxed) >= 1);
    assert(srv_metrics.connections_closed.load(std::memory_order_relaxed) >= 1);
    assert(verify_echo(act_cli, "still-alive-after-reap"));

    (void)idle_cli->stop();
    assert(act_cli->stop().is_ok());
    assert(srv->stop().is_ok());
    std::cout << "[PASS] test_slowloris_read_idle_timeout\n";
}

// ---------------------------------------------------------------------------
// 4. Slow consumer backpressure (-607) + write_stall_timeout + isolation
// ---------------------------------------------------------------------------
void test_slow_consumer_backpressure_and_write_stall() {
#if defined(_WIN32)
    std::cout << "[SKIP] test_slow_consumer_backpressure_and_write_stall (POSIX raw socket)\n";
#else
    constexpr std::uint16_t k_port = 19604;

    execution_env env(execution_env_options{1, 2, 64});
    runtime_metrics srv_metrics{};

    facade::tcp_server_config scfg{};
    scfg.server_id = "resilience_bp_srv";
    scfg.bind_address = "127.0.0.1";
    scfg.port = k_port;
    scfg.max_connections = 16;
    scfg.read_idle_timeout = 10000ms;
    scfg.write_stall_timeout = 200ms;
    scfg.send_buffer_size = 8192;

    auto srv_res = facade::tcp_facade::create_server(scfg, &srv_metrics, nullptr, &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());

    std::atomic<bool> slow_session_saturated{false};
    std::atomic<int> server_disconnects{0};

    srv->set_connection_callback([&](std::shared_ptr<interfaces::i_session> sess) {
        sess->set_receive_callback(
            [sess, &slow_session_saturated](const std::vector<std::uint8_t>& data) {
                if (!data.empty() && data[0] == 'F') {
                    // Flood the non-reading peer until send_queue saturates (-607)
                    std::vector<std::uint8_t> chunk(64 * 1024, 0x5A);
                    for (int i = 0; i < 256; ++i) {
                        auto r = sess->send(chunk);
                        if (r.is_err() && r.error().code == error_code::backpressure_saturated) {
                            slow_session_saturated.store(true, std::memory_order_release);
                            break;
                        }
                    }
                } else {
                    (void)sess->send(data);
                }
            });
    });
    srv->set_disconnection_callback(
        [&](std::string_view) { server_disconnects.fetch_add(1, std::memory_order_acq_rel); });

    assert(srv->start(k_port).is_ok());

    // Slow consumer: raw socket with tiny recv buffer that never calls recv()
    int slow_fd = connect_raw_loopback(k_port);
    assert(slow_fd >= 0);
    int small_rcv = 4096;
    (void)::setsockopt(slow_fd, SOL_SOCKET, SO_RCVBUF, &small_rcv, sizeof(small_rcv));

    // Healthy peer connected in parallel
    auto healthy_res = facade::tcp_facade::create_client_secure(
        "bp_healthy_cli", transport_security::plaintext(), nullptr, nullptr, &env);
    assert(healthy_res.is_ok());
    auto healthy_cli = std::move(healthy_res.value());
    assert(healthy_cli->start("127.0.0.1", k_port).is_ok());
    assert(wait_until([&]() { return healthy_cli->is_connected(); }));

    // Trigger flood on slow consumer
    const char trigger = 'F';
    assert(::send(slow_fd, &trigger, 1, 0) == 1);

    // Wait for saturation and/or write_stall_timeout disconnection
    assert(wait_until([&]() { return server_disconnects.load(std::memory_order_acquire) >= 1; },
                      3000ms));

    // Either backpressure saturation or write_stall_timeout (typically both) must have fired
    const bool bp_hit = slow_session_saturated.load(std::memory_order_acquire) ||
                        srv_metrics.backpressure_rejections.load(std::memory_order_relaxed) >= 1;
    const bool timeout_hit = srv_metrics.timeouts_fired.load(std::memory_order_relaxed) >= 1;
    assert(bp_hit || timeout_hit);
    assert(srv_metrics.connections_closed.load(std::memory_order_relaxed) >= 1);

    // Healthy peer must remain responsive throughout and after slow consumer eviction
    assert(verify_echo(healthy_cli, "healthy-unaffected-by-slow-consumer"));

    ::close(slow_fd);
    assert(healthy_cli->stop().is_ok());
    assert(srv->stop().is_ok());
    std::cout << "[PASS] test_slow_consumer_backpressure_and_write_stall (bp=" << bp_hit
              << ", timeout=" << timeout_hit << ")\n";
#endif
}

// ---------------------------------------------------------------------------
// 5. Abrupt RST / rapid connection churn storm + FD leak check
// ---------------------------------------------------------------------------
void test_abrupt_rst_storm_fd_cleanup() {
    constexpr std::uint16_t k_port = 19605;
    constexpr int k_churn_count = 40;

    execution_env env(execution_env_options{1, 2, 64});
    runtime_metrics srv_metrics{};

    facade::tcp_server_config scfg{};
    scfg.server_id = "resilience_rst_srv";
    scfg.bind_address = "127.0.0.1";
    scfg.port = k_port;
    scfg.max_connections = 64;
    scfg.read_idle_timeout = 2000ms;
    scfg.write_stall_timeout = 2000ms;

    auto srv_res = facade::tcp_facade::create_server(scfg, &srv_metrics, nullptr, &env);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());

    std::atomic<int> active{0};
    srv->set_connection_callback([&](std::shared_ptr<interfaces::i_session> sess) {
        active.fetch_add(1, std::memory_order_acq_rel);
        sess->set_receive_callback(
            [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
    });
    srv->set_disconnection_callback(
        [&](std::string_view) { active.fetch_sub(1, std::memory_order_acq_rel); });

    assert(srv->start(k_port).is_ok());

#if !defined(_WIN32)
    const int baseline_fds = count_open_fds();
    for (int i = 0; i < k_churn_count; ++i) {
        int fd = connect_raw_loopback(k_port);
        if (fd < 0)
            continue;
        linger lg{};
        lg.l_onoff = 1;
        lg.l_linger = 0;  // Force TCP RST on close
        (void)::setsockopt(fd, SOL_SOCKET, SO_LINGER, &lg, sizeof(lg));
        if ((i % 2) == 0) {
            const char b = 'X';
            (void)::send(fd, &b, 1, 0);
        }
        ::close(fd);
    }
#else
    for (int i = 0; i < k_churn_count; ++i) {
        auto cres = facade::tcp_facade::create_client_secure(
            "rst_" + std::to_string(i), transport_security::plaintext(), nullptr, nullptr, &env);
        assert(cres.is_ok());
        auto cli = std::move(cres.value());
        (void)cli->start("127.0.0.1", k_port);
        (void)cli->stop();
    }
#endif

    // All abrupt connections must be reaped cleanly
    assert(wait_until([&]() { return active.load(std::memory_order_acquire) == 0; }, 5000ms));

#if !defined(_WIN32)
    if (baseline_fds > 0) {
        const int after_fds = count_open_fds();
        // Allow tiny tolerance (+4) for transient event-loop pipe/kqueue descriptors
        assert(after_fds <= baseline_fds + 4);
    }
#endif

    // Verify server is still healthy after RST storm
    auto probe_res = facade::tcp_facade::create_client_secure(
        "post_rst_probe", transport_security::plaintext(), nullptr, nullptr, &env);
    assert(probe_res.is_ok());
    auto probe = std::move(probe_res.value());
    assert(probe->start("127.0.0.1", k_port).is_ok());
    assert(wait_until([&]() { return probe->is_connected(); }));
    assert(verify_echo(probe, "post-rst-storm-healthy"));

    assert(probe->stop().is_ok());
    assert(srv->stop().is_ok());
    std::cout << "[PASS] test_abrupt_rst_storm_fd_cleanup\n";
}

}  // namespace

int main() {
    test_connection_storm_max_connections();
    test_per_ip_connection_limit();
    test_slowloris_read_idle_timeout();
    test_slow_consumer_backpressure_and_write_stall();
    test_abrupt_rst_storm_fd_cleanup();
    std::cout << "[PASS] All resilience tests passed (5/5)\n";
    return 0;
}
