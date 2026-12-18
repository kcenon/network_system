// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Example: OpenSSL native QUIC echo server and client (bidirectional + unidirectional streams)
#include <kcenon/network/facade/quic_facade.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "tls_cert_helper.h"

int main() {
    using namespace kcenon::network;
    using namespace std::chrono_literals;

    const auto certs = kcenon_examples::generate_localhost_cert("quic");
    const auto srv_pol = kcenon_examples::make_server_policy(certs);
    const auto cli_pol = kcenon_examples::make_client_policy(certs);

    std::atomic<int> uni_count{0};
    facade::quic_facade::server_config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.security = transport_security::tls_strict(srv_pol);
    scfg.on_unidirectional_data = [&](const std::string&, std::vector<std::uint8_t>) {
        uni_count.fetch_add(1, std::memory_order_relaxed);
    };

    auto srv_r = facade::quic_facade::create_server(scfg);
    if (srv_r.is_err()) {
        std::fprintf(stderr, "Failed to create QUIC server: %s\n", srv_r.error().message.c_str());
        return 1;
    }
    auto srv = std::move(srv_r.value());
    srv->set_connection_callback([](std::shared_ptr<interfaces::i_session> sess) {
        sess->set_receive_callback(
            [sess](const std::vector<std::uint8_t>& data) { (void)sess->send(data); });
    });

    if (auto r = srv->start(0); r.is_err()) {
        std::fprintf(stderr, "Failed to start QUIC server: %s\n", r.error().message.c_str());
        return 1;
    }
    const std::uint16_t port = srv->bound_port();

    facade::quic_facade::client_config ccfg{};
    ccfg.client_id = "example-quic-cli";
    ccfg.host = "127.0.0.1";
    ccfg.port = port;
    ccfg.security = transport_security::tls_strict(cli_pol);
    ccfg.timeout = 5000ms;

    auto cli_r = facade::quic_facade::create_client(ccfg);
    if (cli_r.is_err()) {
        std::fprintf(stderr, "Failed to create QUIC client: %s\n", cli_r.error().message.c_str());
        (void)srv->stop();
        return 1;
    }
    auto cli = std::move(cli_r.value());

    std::atomic<bool> done{false};
    std::string reply;
    cli->set_receive_callback([&](const std::vector<std::uint8_t>& data) {
        reply.assign(data.begin(), data.end());
        done.store(true);
    });

    if (auto r = cli->start("127.0.0.1", port); r.is_err()) {
        std::fprintf(stderr, "Failed to start QUIC client: %s\n", r.error().message.c_str());
        (void)srv->stop();
        return 1;
    }

    const auto deadline = std::chrono::steady_clock::now() + 5s;
    while (!cli->is_connected() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(5ms);
    }

    const std::string msg = "Hello over QUIC!";
    (void)cli->send(std::vector<std::uint8_t>(msg.begin(), msg.end()));
    while (!done.load() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(5ms);
    }
    (void)cli->stop();

    const std::string uni_msg = "quic-unidirectional-event";
    (void)facade::quic_facade::send_unidirectional(
        ccfg, {std::vector<std::uint8_t>(uni_msg.begin(), uni_msg.end())});
    while (uni_count.load(std::memory_order_relaxed) < 1 &&
           std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(5ms);
    }

    (void)srv->stop();

    if (!done.load() || reply != msg || uni_count.load() < 1) {
        std::fprintf(stderr, "QUIC echo failed\n");
        return 1;
    }
    std::printf("[EXAMPLE PASS] quic_echo: \"%s\" (uni_received=%d)\n", reply.c_str(),
                uni_count.load());
    return 0;
}
