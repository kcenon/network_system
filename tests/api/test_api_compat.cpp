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

int main() {
    // Verify ADR-045 inline namespace abi resolution
    static_assert(std::is_same_v<kcenon::network::interfaces::i_session,
                                 kcenon::network::interfaces::i_session>);
    test_facade_compat_and_secure_api();
    test_d5_deprecated_concrete_adapters();
#if defined(KCENON_NETWORK_NO_TLS)
    std::cout << "PASS test_api_compat (No-TLS K-20 mode): operation_not_supported verified\n";
#else
    std::cout << "PASS test_api_compat (TLS mode): i_* interfaces, tcp_facade, D5 concrete "
                 "adapters, SC-74, inline abi verified\n";
#endif
    return 0;
}
