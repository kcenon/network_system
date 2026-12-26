// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Downstream find_package(kcenon_network CONFIG REQUIRED) consumer verification (TST-BLD-02)
#include <kcenon/network/facade/tcp_facade.h>
#include <kcenon/network/grpc/grpc_types.h>
#include <kcenon/network/http3/http3_types.h>
#include <kcenon/network/network_system.h>
#include <kcenon/network/version.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

static inline void consumer_require(bool ok, const char* expr) {
    if (!ok) {
        std::fprintf(stderr, "consumer check failed: %s\n", expr);
        std::abort();
    }
}

int main() {
    using namespace kcenon::network;
    static_assert(KCENON_NETWORK_GENERATION == 2);
    static_assert(KCENON_NETWORK_VERSION_MAJOR == 2);

    // 1. Verify gRPC & HTTP/3 header-only codecs from installed headers
    const std::string payload = "consumer-ok";
    auto gframe = grpc::encode_grpc_frame(std::span<const std::uint8_t>(
        reinterpret_cast<const std::uint8_t*>(payload.data()), payload.size()));
    consumer_require(gframe.is_ok(), "encode_grpc_frame");
    auto gdec = grpc::decode_grpc_frame(gframe.value());
    consumer_require(gdec.is_ok() && gdec.value().size() == payload.size(), "decode_grpc_frame");

    http3::h3_message h3{};
    h3.headers = {{":method", "GET"}, {":path", "/"}, {":scheme", "https"}};
    h3.body.assign(payload.begin(), payload.end());
    auto h3wire = http3::encode_h3_message(h3);
    auto h3dec = http3::decode_h3_message(h3wire);
    consumer_require(h3dec.is_ok() && h3dec.value().body.size() == payload.size(),
                     "decode_h3_message");

    // 2. Verify live TCP loopback through installed kcenon::network_all libraries
    facade::tcp_facade tcp;
    facade::tcp_facade::server_config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.port = 0;
    scfg.security = transport_security::plaintext();
    auto srv_r = tcp.create_server(scfg);
    consumer_require(srv_r.is_ok(), "create_server");
    auto srv = std::move(srv_r.value());
    std::shared_ptr<interfaces::i_session> active_session;
    srv->set_connection_callback(
        [&active_session](std::shared_ptr<interfaces::i_session> s) { active_session = s; });
    srv->set_receive_callback(
        [&active_session](const std::string&, const std::vector<std::uint8_t>& d) {
            if (active_session) {
                (void)active_session->send(d);
            }
        });
    consumer_require(srv->start(0).is_ok(), "srv->start");
    const std::uint16_t port = srv->bound_port();
    consumer_require(port != 0, "bound_port");

    facade::tcp_facade::client_config ccfg{};
    ccfg.host = "127.0.0.1";
    ccfg.port = port;
    ccfg.security = transport_security::plaintext();
    auto cli_r = tcp.create_client(ccfg);
    consumer_require(cli_r.is_ok(), "create_client");
    auto cli = std::move(cli_r.value());

    std::atomic<bool> connected{false};
    std::atomic<bool> got_reply{false};
    cli->set_connected_callback([&]() { connected.store(true); });
    cli->set_receive_callback([&](const std::vector<std::uint8_t>& d) {
        if (std::string(d.begin(), d.end()) == payload) {
            got_reply.store(true);
        }
    });
    consumer_require(cli->start("127.0.0.1", port).is_ok(), "cli->start");

    const auto conn_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (!connected.load() && std::chrono::steady_clock::now() < conn_deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    consumer_require(connected.load(), "connected");
    consumer_require(cli->send(std::vector<std::uint8_t>(payload.begin(), payload.end())).is_ok(),
                     "cli->send");

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (!got_reply.load() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    consumer_require(got_reply.load(), "got_reply");

    (void)cli->stop();
    (void)srv->stop();

    const auto ver = library_version();
    std::printf("[PASS] find_package consumer integration (kcenon_network %d.%d.%d, gen %d)\n",
                ver.major, ver.minor, ver.patch, ver.generation);
    return 0;
}
