// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Example: TLS 1.3 TCP echo server and client using facade::tcp_facade
#include <kcenon/network/facade/tcp_facade.h>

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

    const auto certs = kcenon_examples::generate_localhost_cert("tls");
    const auto srv_pol = kcenon_examples::make_server_policy(certs);
    const auto cli_pol = kcenon_examples::make_client_policy(certs);

    facade::tcp_facade tcp;

    facade::tcp_facade::server_config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.port = 0;
    scfg.security = transport_security::tls_strict(srv_pol);
    auto srv_r = tcp.create_server(scfg);
    if (srv_r.is_err()) {
        std::fprintf(stderr, "Failed to create TLS server: %s\n", srv_r.error().message.c_str());
        return 1;
    }
    auto srv = std::move(srv_r.value());

    std::mutex mu;
    std::shared_ptr<interfaces::i_session> active_session;
    srv->set_connection_callback([&](std::shared_ptr<interfaces::i_session> s) {
        std::lock_guard<std::mutex> lock(mu);
        active_session = std::move(s);
    });
    srv->set_receive_callback([&](const std::string&, const std::vector<std::uint8_t>& data) {
        std::lock_guard<std::mutex> lock(mu);
        if (active_session) {
            (void)active_session->send(data);
        }
    });

    if (auto r = srv->start(0); r.is_err()) {
        std::fprintf(stderr, "Failed to start TLS server: %s\n", r.error().message.c_str());
        return 1;
    }
    const std::uint16_t port = srv->bound_port();

    facade::tcp_facade::client_config ccfg{};
    ccfg.host = "127.0.0.1";
    ccfg.port = port;
    ccfg.security = transport_security::tls_strict(cli_pol);
    auto cli_r = tcp.create_client(ccfg);
    if (cli_r.is_err()) {
        std::fprintf(stderr, "Failed to create TLS client: %s\n", cli_r.error().message.c_str());
        return 1;
    }
    auto cli = std::move(cli_r.value());

    std::atomic<bool> connected{false};
    std::atomic<bool> done{false};
    std::string reply;
    cli->set_connected_callback([&]() { connected.store(true); });
    cli->set_receive_callback([&](const std::vector<std::uint8_t>& data) {
        reply.assign(data.begin(), data.end());
        done.store(true);
    });

    if (auto r = cli->start("127.0.0.1", port); r.is_err()) {
        std::fprintf(stderr, "Failed to connect TLS client: %s\n", r.error().message.c_str());
        return 1;
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!connected.load() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    if (!connected.load()) {
        std::fprintf(stderr, "TLS handshake timed out\n");
        return 1;
    }

    const std::string msg = "Hello over TLS 1.3 from kcenon_network!";
    (void)cli->send(std::vector<std::uint8_t>(msg.begin(), msg.end()));

    while (!done.load() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    (void)cli->stop();
    (void)srv->stop();

    if (!done.load() || reply != msg) {
        std::fprintf(stderr, "TLS echo mismatch\n");
        return 1;
    }
    std::printf("[EXAMPLE PASS] tls_echo: \"%s\"\n", reply.c_str());
    return 0;
}
