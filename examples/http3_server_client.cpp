// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Example: HTTP/3 over QUIC (RFC 9114 + QPACK) server and persistent client
#include <kcenon/network/facade/http3_facade.h>

#include <chrono>
#include <cstdio>
#include <string>

#include "tls_cert_helper.h"

int main() {
    using namespace kcenon::network;
    using namespace std::chrono_literals;

    const auto certs = kcenon_examples::generate_localhost_cert("h3");
    const auto srv_pol = kcenon_examples::make_server_policy(certs);
    const auto cli_pol = kcenon_examples::make_client_policy(certs);

    core::http3_server::config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.security = transport_security::tls_strict(srv_pol);

    core::http3_server srv(scfg);
    srv.post("/h3/echo", [](const http::http_request& req) {
        auto resp = http::http_response::ok("h3:" + req.body_string(), "text/plain");
        resp.set_header("x-protocol", "h3");
        return resp;
    });

    if (auto r = srv.start(0); r.is_err()) {
        std::fprintf(stderr, "Failed to start HTTP/3 server: %s\n", r.error().message.c_str());
        return 1;
    }
    const std::uint16_t port = srv.bound_port();

    facade::http3_facade::client_config ccfg{};
    ccfg.host = "127.0.0.1";
    ccfg.port = port;
    ccfg.security = transport_security::tls_strict(cli_pol);
    ccfg.timeout = 5000ms;

    core::http3_client cli(ccfg);
    if (auto r = cli.connect("127.0.0.1", port); r.is_err()) {
        std::fprintf(stderr, "Failed to connect HTTP/3 client: %s\n", r.error().message.c_str());
        (void)srv.stop();
        return 1;
    }

    http::http_request req{};
    req.method = "POST";
    req.target = "/h3/echo";
    req.set_header("x-tenant", "kcenon");
    req.set_body("Hello HTTP/3!");

    auto resp = cli.send(req);
    (void)cli.disconnect();
    (void)srv.stop();
    srv.wait_for_stop();

    if (resp.is_err() || resp.value().status_code != 200 ||
        resp.value().body_string() != "h3:Hello HTTP/3!") {
        std::fprintf(stderr, "HTTP/3 request failed\n");
        return 1;
    }

    std::printf("[EXAMPLE PASS] http3_server_client: %u \"%s\"\n",
                static_cast<unsigned>(resp.value().status_code),
                resp.value().body_string().c_str());
    return 0;
}
