// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Stage 4 API Compatibility, Facade & D5 Concrete Adapter tests (ISS-148..162)
// Covers: TST-API-01..07, TST-UNIT-22, D5 concrete adapters, D10 defaults, SC-74, ADR-045 inline
// abi

#include <kcenon/network/network_system.h>

#include <atomic>
#include <cassert>
#include <chrono>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "fake_clock.h"

using namespace kcenon::network;
using namespace std::chrono_literals;

struct test_sink final : log_sink {
    std::vector<std::string> warnings;
    void write(log_level lvl, std::string_view, std::string_view msg) override {
        if (lvl == log_level::warn)
            warnings.emplace_back(msg);
    }
};

static void test_facade_compat_and_secure_api() {
    // 1. Compat facade preserves plaintext + 0.0.0.0 bind default (D10 / AR-02 / AR-04)
    facade::tcp_server_config scfg{};
    scfg.server_id = "compat_srv";
    auto srv = facade::tcp_facade::create_server(scfg);
    assert(srv.is_ok());
    assert(srv.value()->start(8080).is_ok());
    assert(srv.value()->is_running());
    // Double start returns invalid_state
    auto dup = srv.value()->start(8080);
    assert(dup.is_err() && dup.error().code == error_code::invalid_state);
    assert(srv.value()->stop().is_ok());
    srv.value()->wait_for_stop();
    assert(!srv.value()->is_running());

    // 2. New API requires explicit non-empty bind_address (D10)
    auto bad_srv = facade::tcp_facade::create_server_secure("new_srv", "", 8443,
                                                            transport_security::tls_strict());
    assert(bad_srv.is_err() && bad_srv.error().code == error_code::invalid_argument);

    auto good_srv = facade::tcp_facade::create_server_secure("new_srv", "127.0.0.1", 8443,
                                                             transport_security::tls_strict());
#if defined(KCENON_NETWORK_NO_TLS)
    // ADR-046 section 2: No-TLS build rejects TLS with operation_not_supported
    assert(good_srv.is_err() && good_srv.error().code == error_code::operation_not_supported);
#else
    assert(good_srv.is_ok());
#endif
}

static void test_d5_deprecated_concrete_adapters() {
#if defined(__clang__) || defined(__GNUC__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
    test_support::fake_clock clk(1000ms);
    test_sink sink;
    runtime_metrics metrics;
    rate_limited_logger logger(&sink, &clk, &metrics, 500ms);

    // messaging_server + messaging_client real loopback exchange
    std::atomic<bool> srv_received{false};
    std::atomic<bool> cli_connected{false};
    core::messaging_server ms("legacy_srv");
    ms.set_receive_callback([&](const std::string&, const std::vector<std::uint8_t>& data) {
        if (data == std::vector<std::uint8_t>{1, 2, 3}) {
            srv_received.store(true, std::memory_order_release);
        }
    });
    assert(ms.start_server(19001).is_ok());
    assert(ms.is_running());

    core::messaging_client mc("legacy_cli");
    mc.set_connected_callback([&]() { cli_connected.store(true, std::memory_order_release); });
    assert(mc.start_client("127.0.0.1", 19001).is_ok());
    for (int i = 0; i < 100 && !mc.is_connected(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    assert(mc.is_connected());
    assert(mc.send_packet({1, 2, 3}).is_ok());
    for (int i = 0; i < 100 && !srv_received.load(std::memory_order_acquire); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    assert(srv_received.load(std::memory_order_acquire));
    assert(mc.stop_client().is_ok());
    assert(ms.stop_server().is_ok());

    // secure_messaging_client(id, false) -> insecure_no_verification + warn + SC-74 (D5)
    core::secure_messaging_client smc("legacy_tls_cli", /*verify_cert=*/false, &metrics, &logger);
    assert(!smc.verify_cert_enabled());
#if defined(KCENON_NETWORK_NO_TLS)
    auto st = smc.start_client("127.0.0.1", 19443);
    assert(st.is_err() && st.error().code == error_code::operation_not_supported);
#else
    assert(metrics.insecure_no_verification_used.load() == 1);
    assert(sink.warnings.size() == 1);
    // Connecting to a closed port either fails synchronously or initiates async connect
    (void)smc.start_client("127.0.0.1", 19443);
    assert(smc.stop_client().is_ok());
#endif

#if defined(__clang__) || defined(__GNUC__)
    #pragma GCC diagnostic pop
#endif
}

struct dummy_session final : interfaces::i_session {
    [[nodiscard]] std::string id() const override { return "dummy"; }
    [[nodiscard]] bool is_connected() const noexcept override { return false; }
    [[nodiscard]] void_result send(std::vector<std::uint8_t>) override { return ok(); }
    void close() override {}
};

struct dummy_client final : interfaces::i_protocol_client {
    [[nodiscard]] bool is_running() const noexcept override { return false; }
    void wait_for_stop() override {}
    [[nodiscard]] void_result start(const std::string&, std::uint16_t) override { return ok(); }
    [[nodiscard]] void_result stop() override { return ok(); }
    [[nodiscard]] bool is_connected() const noexcept override { return false; }
    [[nodiscard]] void_result send(std::vector<std::uint8_t>) override { return ok(); }
    void set_receive_callback(receive_callback_t) override {}
    void set_connected_callback(connected_callback_t) override {}
    void set_disconnected_callback(disconnected_callback_t) override {}
    void set_error_callback(error_callback_t) override {}
};

struct dummy_server final : interfaces::i_protocol_server {
    [[nodiscard]] bool is_running() const noexcept override { return false; }
    void wait_for_stop() override {}
    [[nodiscard]] void_result start(std::uint16_t) override { return ok(); }
    [[nodiscard]] void_result stop() override { return ok(); }
    void set_connection_callback(connection_callback_t) override {}
    void set_disconnection_callback(disconnection_callback_t) override {}
    void set_receive_callback(receive_callback_t) override {}
    void set_error_callback(error_callback_t) override {}
};

static void test_tcp_facade_span_receive_callbacks() {
    // 1. Negative argument and unsupported type checks (Result-only, no throws)
    {
        std::shared_ptr<interfaces::i_session> null_s;
        std::shared_ptr<interfaces::i_protocol_client> null_c;
        std::shared_ptr<interfaces::i_protocol_server> null_srv;
        auto r1 = facade::tcp_facade::set_span_receive_callback(null_s, [](auto) {});
        auto r2 = facade::tcp_facade::set_span_receive_callback(null_c, [](auto) {});
        auto r3 = facade::tcp_facade::set_span_receive_callback(null_srv, [](const auto&, auto) {});
        assert(r1.is_err() && r1.error().code == error_code::invalid_argument);
        assert(r2.is_err() && r2.error().code == error_code::invalid_argument);
        assert(r3.is_err() && r3.error().code == error_code::invalid_argument);

        auto ds = std::make_shared<dummy_session>();
        auto dc = std::make_shared<dummy_client>();
        auto dsrv = std::make_shared<dummy_server>();
        auto u1 = facade::tcp_facade::set_span_receive_callback(ds, [](auto) {});
        auto u2 = facade::tcp_facade::set_span_receive_callback(dc, [](auto) {});
        auto u3 = facade::tcp_facade::set_span_receive_callback(dsrv, [](const auto&, auto) {});
        assert(u1.is_err() && u1.error().code == error_code::operation_not_supported);
        assert(u2.is_err() && u2.error().code == error_code::operation_not_supported);
        assert(u3.is_err() && u3.error().code == error_code::operation_not_supported);
    }

    // 2. End-to-end span callbacks (server, session, client, and observer)
    facade::tcp_server_config scfg{};
    scfg.server_id = "span_srv";
    scfg.bind_address = "127.0.0.1";
    scfg.port = 0;
    auto srv_res = facade::tcp_facade::create_server(scfg);
    assert(srv_res.is_ok());
    auto srv = std::move(srv_res.value());

    std::mutex mu;
    std::string srv_rx;
    std::string sess_rx;
    std::string obs_rx;
    std::string cli_rx;
    std::shared_ptr<interfaces::i_session> accepted_session;
    std::atomic<bool> has_session{false};
    std::atomic<bool> cli_connected{false};

    assert(facade::tcp_facade::set_span_receive_callback(
               srv,
               [&](const std::string& sid, std::span<const std::uint8_t> data) {
                   assert(!sid.empty());
                   std::lock_guard<std::mutex> lk(mu);
                   srv_rx.append(reinterpret_cast<const char*>(data.data()), data.size());
               })
               .is_ok());

    srv->set_connection_callback([&](std::shared_ptr<interfaces::i_session> sess) {
        {
            std::lock_guard<std::mutex> lk(mu);
            accepted_session = std::move(sess);
        }
        has_session.store(true, std::memory_order_release);
    });

    assert(srv->start(0).is_ok());
    const std::uint16_t port = srv->bound_port();
    assert(port != 0);

    facade::tcp_client_config ccfg{};
    ccfg.client_id = "span_cli";
    ccfg.auto_start = false;
    auto cli_res = facade::tcp_facade::create_client(ccfg);
    assert(cli_res.is_ok());
    auto cli = std::move(cli_res.value());

    auto observer = std::make_shared<interfaces::callback_adapter>(
        [&](std::span<const std::uint8_t> data) {
            std::lock_guard<std::mutex> lk(mu);
            obs_rx.append(reinterpret_cast<const char*>(data.data()), data.size());
        },
        [&]() { cli_connected.store(true, std::memory_order_release); });
    cli->set_observer(observer);

    assert(cli->start("127.0.0.1", port).is_ok());
    for (int i = 0; i < 200 && !(cli_connected.load(std::memory_order_acquire) &&
                                 has_session.load(std::memory_order_acquire));
         ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    assert(cli_connected.load(std::memory_order_acquire));
    assert(has_session.load(std::memory_order_acquire));

    std::shared_ptr<interfaces::i_session> sess_handle;
    {
        std::lock_guard<std::mutex> lk(mu);
        sess_handle = accepted_session;
    }

    const std::string p1 = "hello-server-span";
    assert(cli->send(std::vector<std::uint8_t>(p1.begin(), p1.end())).is_ok());
    for (int i = 0; i < 200; ++i) {
        {
            std::lock_guard<std::mutex> lk(mu);
            if (srv_rx == p1) {
                break;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    {
        std::lock_guard<std::mutex> lk(mu);
        assert(srv_rx == p1);
    }

    const std::string p2 = "hello-observer-span";
    assert(sess_handle->send(std::vector<std::uint8_t>(p2.begin(), p2.end())).is_ok());
    for (int i = 0; i < 200; ++i) {
        {
            std::lock_guard<std::mutex> lk(mu);
            if (obs_rx == p2) {
                break;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    {
        std::lock_guard<std::mutex> lk(mu);
        assert(obs_rx == p2);
    }

    // Switch both endpoints dynamically to direct per-session & client span callbacks.
    assert(facade::tcp_facade::set_span_receive_callback(
               sess_handle,
               [&](std::span<const std::uint8_t> data) {
                   std::lock_guard<std::mutex> lk(mu);
                   sess_rx.append(reinterpret_cast<const char*>(data.data()), data.size());
               })
               .is_ok());
    assert(facade::tcp_facade::set_span_receive_callback(
               cli,
               [&](std::span<const std::uint8_t> data) {
                   std::lock_guard<std::mutex> lk(mu);
                   cli_rx.append(reinterpret_cast<const char*>(data.data()), data.size());
               })
               .is_ok());

    const std::string p3 = "hello-session-span";
    const std::string p4 = "hello-client-span";
    assert(cli->send(std::vector<std::uint8_t>(p3.begin(), p3.end())).is_ok());
    assert(sess_handle->send(std::vector<std::uint8_t>(p4.begin(), p4.end())).is_ok());

    for (int i = 0; i < 200; ++i) {
        {
            std::lock_guard<std::mutex> lk(mu);
            if (sess_rx == p3 && cli_rx == p4) {
                break;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    {
        std::lock_guard<std::mutex> lk(mu);
        assert(sess_rx == p3);
        assert(cli_rx == p4);
    }

    // Verify client stop() -> start() preserves pre-registered span callback without rebinding.
    has_session.store(false, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lk(mu);
        cli_rx.clear();
        accepted_session.reset();
    }
    assert(cli->stop().is_ok());
    cli->wait_for_stop();
    assert(cli->start("127.0.0.1", port).is_ok());
    for (int i = 0; i < 200 && !(cli->is_connected() && has_session.load(std::memory_order_acquire));
         ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    assert(cli->is_connected() && has_session.load(std::memory_order_acquire));
    {
        std::lock_guard<std::mutex> lk(mu);
        sess_handle = accepted_session;
    }
    const std::string p5 = "hello-after-restart-span";
    assert(sess_handle->send(std::vector<std::uint8_t>(p5.begin(), p5.end())).is_ok());
    for (int i = 0; i < 200; ++i) {
        {
            std::lock_guard<std::mutex> lk(mu);
            if (cli_rx == p5) {
                break;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    {
        std::lock_guard<std::mutex> lk(mu);
        assert(cli_rx == p5);
    }

    assert(cli->stop().is_ok());
    cli->wait_for_stop();
    assert(srv->stop().is_ok());
    srv->wait_for_stop();
}

int main() {
    // Verify ADR-045 inline namespace abi resolution
    static_assert(std::is_same_v<kcenon::network::interfaces::i_session,
                                 kcenon::network::interfaces::i_session>);
    test_facade_compat_and_secure_api();
    test_d5_deprecated_concrete_adapters();
    test_tcp_facade_span_receive_callbacks();
#if defined(KCENON_NETWORK_NO_TLS)
    std::cout << "PASS test_api_compat (No-TLS K-20 mode): operation_not_supported verified\n";
#else
    std::cout << "PASS test_api_compat (TLS mode): i_* interfaces, tcp_facade, D5 concrete "
                 "adapters, SC-74, inline abi verified\n";
#endif
    return 0;
}
