// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// Copyright (c) 2024, 🍀☀🌕🌥 🌊
// See the LICENSE file in the project root for full license information.

// Example: HTTP/2 over TLS (ALPN "h2") server and persistent client
#include <kcenon/network/facade/http2_facade.h>

#include <chrono>
#include <cstdio>
#include <string>

#include "tls_cert_helper.h"

int main() {
    using namespace kcenon::network;
    using namespace std::chrono_literals;

    const auto certs = kcenon_examples::generate_localhost_cert("h2");
    const auto srv_pol = kcenon_examples::make_server_policy(certs);
    const auto cli_pol = kcenon_examples::make_client_policy(certs);

    core::http2_server::config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.security = transport_security::tls_strict(srv_pol);

    core::http2_server srv(scfg);
    srv.post("/h2/echo", [](const http2::h2_request& h2req) {
        http2::h2_response h2resp{};
        h2resp.resp = http::http_response::ok("h2:" + h2req.req.body_string(), "text/plain");
        h2resp.resp.set_header("x-protocol", "h2");
        return h2resp;
    });

    if (auto r = srv.start(0); r.is_err()) {
        std::fprintf(stderr, "Failed to start HTTP/2 server: %s\n", r.error().message.c_str());
        return 1;
    }
    const std::uint16_t port = srv.bound_port();

    facade::http2_facade::client_config ccfg{};
    ccfg.host = "127.0.0.1";
    ccfg.port = port;
    ccfg.security = transport_security::tls_strict(cli_pol);
    ccfg.timeout = 5000ms;

    core::http2_client cli(ccfg);
    if (auto r = cli.connect("127.0.0.1", port); r.is_err()) {
        std::fprintf(stderr, "Failed to connect HTTP/2 client: %s\n", r.error().message.c_str());
        (void)srv.stop();
        return 1;
    }

    http::http_request req{};
    req.method = "POST";
    req.target = "/h2/echo";
    req.set_body("Hello HTTP/2!");

    auto resp = cli.send(req);
    (void)cli.disconnect();
    (void)srv.stop();
    srv.wait_for_stop();

    if (resp.is_err() || resp.value().resp.status_code != 200 ||
        resp.value().resp.body_string() != "h2:Hello HTTP/2!") {
        std::fprintf(stderr, "HTTP/2 request failed\n");
        return 1;
    }

    std::printf("[EXAMPLE PASS] http2_server_client: %u \"%s\"\n",
                static_cast<unsigned>(resp.value().resp.status_code),
                resp.value().resp.body_string().c_str());
    return 0;
}
