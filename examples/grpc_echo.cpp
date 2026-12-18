// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Example: gRPC over HTTP/2 server and client with Unary RPC, Health/Check, and ServerReflection
#include <kcenon/network/facade/grpc_facade.h>

#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#include "tls_cert_helper.h"

int main() {
    using namespace kcenon::network;
    using namespace std::chrono_literals;

    const auto certs = kcenon_examples::generate_localhost_cert("grpc");
    const auto srv_pol = kcenon_examples::make_server_policy(certs);
    const auto cli_pol = kcenon_examples::make_client_policy(certs);

    core::grpc_server::config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.security = transport_security::tls_strict(srv_pol);

    core::grpc_server srv(scfg);
    srv.enable_health_service();
    srv.enable_reflection_service();
    srv.set_service_health("echo.EchoService", grpc::grpc_health_status::serving);
    srv.register_unary("/echo.EchoService/Echo", [](const grpc::grpc_request& req) {
        grpc::grpc_response resp{};
        const std::string body = "grpc:" + std::string(req.payload.begin(), req.payload.end());
        resp.payload.assign(body.begin(), body.end());
        resp.status = {grpc::grpc_status_code::ok, ""};
        return resp;
    });

    if (auto r = srv.start(0); r.is_err()) {
        std::fprintf(stderr, "Failed to start gRPC server: %s\n", r.error().message.c_str());
        return 1;
    }
    const std::uint16_t port = srv.bound_port();

    facade::grpc_facade::client_config ccfg{};
    ccfg.host = "127.0.0.1";
    ccfg.port = port;
    ccfg.security = transport_security::tls_strict(cli_pol);
    ccfg.timeout = 5000ms;

    core::grpc_client cli(ccfg);
    if (auto r = cli.connect("127.0.0.1", port); r.is_err()) {
        std::fprintf(stderr, "Failed to connect gRPC client: %s\n", r.error().message.c_str());
        (void)srv.stop();
        return 1;
    }

    const std::string payload = "Hello gRPC!";
    auto reply = cli.call_unary("/echo.EchoService/Echo",
                                std::vector<std::uint8_t>(payload.begin(), payload.end()));
    auto health = cli.check_health("echo.EchoService");
    auto svcs = cli.list_services();

    (void)cli.disconnect();
    (void)srv.stop();
    srv.wait_for_stop();

    if (reply.is_err() || !reply.value().status.ok() || health.is_err() ||
        health.value() != grpc::grpc_health_status::serving || svcs.is_err()) {
        std::fprintf(stderr, "gRPC call failed\n");
        return 1;
    }

    const std::string reply_str(reply.value().payload.begin(), reply.value().payload.end());
    std::printf("[EXAMPLE PASS] grpc_echo: \"%s\" (health=SERVING, services=%zu)\n",
                reply_str.c_str(), svcs.value().size());
    return 0;
}
