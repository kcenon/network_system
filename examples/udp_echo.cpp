// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Example: UDP datagram echo server and client using facade::udp_facade
#include <kcenon/network/facade/udp_facade.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

int main() {
    using namespace kcenon::network;

    facade::udp_facade::server_config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.port = 0;
    scfg.auto_start = false;
    auto srv_r = facade::udp_facade::create_server(scfg);
    if (srv_r.is_err()) {
        std::fprintf(stderr, "Failed to create UDP server: %s\n", srv_r.error().message.c_str());
        return 1;
    }
    auto srv = std::move(srv_r.value());

    std::mutex mu;
    std::shared_ptr<interfaces::i_session> peer;
    srv->set_connection_callback([&](std::shared_ptr<interfaces::i_session> s) {
        std::lock_guard<std::mutex> lock(mu);
        peer = std::move(s);
    });
    srv->set_receive_callback([&](const std::string&, const std::vector<std::uint8_t>& data) {
        std::lock_guard<std::mutex> lock(mu);
        if (peer) {
            (void)peer->send(data);
        }
    });

    if (auto r = srv->start(0); r.is_err()) {
        std::fprintf(stderr, "Failed to start UDP server: %s\n", r.error().message.c_str());
        return 1;
    }
    const std::uint16_t port = srv->bound_port();

    facade::udp_facade::client_config ccfg{};
    ccfg.host = "127.0.0.1";
    ccfg.port = port;
    ccfg.auto_start = false;
    auto cli_r = facade::udp_facade::create_client(ccfg);
    if (cli_r.is_err()) {
        std::fprintf(stderr, "Failed to create UDP client: %s\n", cli_r.error().message.c_str());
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
        std::fprintf(stderr, "Failed to start UDP client: %s\n", r.error().message.c_str());
        return 1;
    }

    const std::string msg = "Hello from kcenon_network UDP!";
    (void)cli->send(std::vector<std::uint8_t>(msg.begin(), msg.end()));

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (!done.load() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    (void)cli->stop();
    (void)srv->stop();

    if (!done.load() || reply != msg) {
        std::fprintf(stderr, "UDP echo mismatch\n");
        return 1;
    }
    std::printf("[EXAMPLE PASS] udp_echo: \"%s\"\n", reply.c_str());
    return 0;
}
