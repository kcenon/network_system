// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Example: HTTP/1.1 server and client using core::http_server & facade::http_facade
#include <kcenon/network/core/http_server.h>
#include <kcenon/network/facade/http_facade.h>

#include <cstdio>
#include <string>

int main() {
    using namespace kcenon::network;

    core::http_server::config scfg{};
    scfg.server_id = "example_http_server";
    scfg.bind_address = "127.0.0.1";
    scfg.port = 0;
    core::http_server srv(scfg);
    srv.get("/hello", [](const http::http_request&) {
        http::http_response resp{};
        resp.status_code = 200;
        resp.reason = "OK";
        const std::string body = R"({"message":"Hello from kcenon_network HTTP/1.1!"})";
        resp.set_header("Content-Type", "application/json");
        resp.body.assign(body.begin(), body.end());
        return resp;
    });

    if (auto r = srv.start(0); r.is_err()) {
        std::fprintf(stderr, "Failed to start HTTP server: %s\n", r.error().message.c_str());
        return 1;
    }
    const std::uint16_t port = srv.bound_port();

    facade::http_facade::client_config ccfg{};
    ccfg.host = "127.0.0.1";
    ccfg.port = port;
    ccfg.use_tls = false;

    http::http_request req{};
    req.method = "GET";
    req.target = "/hello";

    auto resp_r = facade::http_facade::send_request(ccfg, req);
    (void)srv.stop();

    if (resp_r.is_err()) {
        std::fprintf(stderr, "HTTP request failed: %s\n", resp_r.error().message.c_str());
        return 1;
    }
    const auto& resp = resp_r.value();
    const std::string body(resp.body.begin(), resp.body.end());
    if (resp.status_code != 200) {
        std::fprintf(stderr, "Unexpected HTTP status: %d\n", resp.status_code);
        return 1;
    }
    std::printf("[EXAMPLE PASS] http_server_client: %d %s\n", resp.status_code, body.c_str());
    return 0;
}
