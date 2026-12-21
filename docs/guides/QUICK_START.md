---
doc_id: "NET-GUID-018"
doc_title: "Quick Start Guide"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Quick Start Guide

> **SSOT**: This document is the single source of truth for **network_system v1.0.0 Quick Start**.

> **Language:** **English** | [한국어](QUICK_START.kr.md)

Get started with `network_system` v1.0.0 (`KCENON_NETWORK_GENERATION == 2`, Zero-Asio) in a few minutes.

## 1. Prerequisites

- **C++20 compiler**: GCC 13+, Clang 17+, AppleClang 14+, or MSVC 2022+
- **CMake**: `>= 3.24`
- **Ecosystem dependencies**: `common_system` + `thread_system` (when `KCENON_NETWORK_STRICT_DEPS=ON`, default), or pass `-DKCENON_NETWORK_STRICT_DEPS=OFF` for a self-contained local build
- **TLS (optional, default `ON`)**: OpenSSL `>= 3.5` (or pass `-DKCENON_NETWORK_ENABLE_TLS=OFF` for plaintext TCP/UDP/HTTP1/WS + sans-I/O codecs)

## 2. Build and Install

```bash
# Standalone build + unit tests + runnable examples
cmake -S . -B build \
  -DKCENON_NETWORK_STRICT_DEPS=OFF \
  -DKCENON_NETWORK_BUILD_EXAMPLES=ON \
  -DCMAKE_INSTALL_PREFIX=/usr/local
cmake --build build -j
ctest --test-dir build --output-on-failure
cmake --install build
```

## 3. Consumer `CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.24)
project(my_network_app LANGUAGES CXX)

find_package(network_system 1.0.0 CONFIG REQUIRED)

add_executable(my_network_app main.cpp)
target_compile_features(my_network_app PRIVATE cxx_std_20)
target_link_libraries(my_network_app PRIVATE kcenon::network_all)
```

For minimal footprints (TCP/UDP/HTTP1/WebSocket), link `kcenon::network_facade` instead of `kcenon::network_all`.

## 4. Minimal TCP Echo Server & Client (`tcp_facade`)

All `facade::` factories return `result<T>` (`kcenon::common::Result<T>`), and plaintext transport requires an explicit `transport_security::plaintext()` opt-in:

```cpp
#include <kcenon/network/facade/tcp_facade.h>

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

    facade::tcp_facade tcp;

    facade::tcp_facade::server_config scfg{};
    scfg.bind_address = "127.0.0.1";
    scfg.port = 0;  // ephemeral port
    scfg.security = transport_security::plaintext();
    auto srv_r = tcp.create_server(scfg);
    if (srv_r.is_err()) {
        std::fprintf(stderr, "Server error: %s\n", srv_r.error().message.c_str());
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
        return 1;
    }

    facade::tcp_facade::client_config ccfg{};
    ccfg.host = "127.0.0.1";
    ccfg.port = srv->bound_port();
    ccfg.security = transport_security::plaintext();
    auto cli_r = tcp.create_client(ccfg);
    if (cli_r.is_err()) {
        return 1;
    }
    auto cli = std::move(cli_r.value());

    std::atomic<bool> connected{false};
    cli->set_connected_callback([&]() { connected.store(true); });
    if (auto r = cli->start("127.0.0.1", srv->bound_port()); r.is_err()) {
        return 1;
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (!connected.load() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    const std::string msg = "Hello from kcenon_network!";
    (void)cli->send(std::vector<std::uint8_t>(msg.begin(), msg.end()));

    (void)cli->stop();
    (void)srv->stop();
    return 0;
}
```

> See the complete executable program in [`examples/tcp_echo.cpp`](../../examples/tcp_echo.cpp).

## 5. Switching to TLS 1.3 (`transport_security::tls_strict`)

```cpp
tls_policy_config srv_pol{};
srv_pol.cert_chain_path = "/path/to/server.crt";
srv_pol.private_key_path = "/path/to/server.key";
scfg.security = transport_security::tls_strict(srv_pol);

tls_policy_config cli_pol{};
cli_pol.ca_bundle_path = "/path/to/ca.crt";
ccfg.security = transport_security::tls_strict(cli_pol);
```

> See [`examples/tls_echo.cpp`](../../examples/tls_echo.cpp) for a runnable self-signed localhost TLS 1.3 sample.

## 6. Minimal HTTP/1.1 Server & Request

```cpp
#include <kcenon/network/core/http_server.h>
#include <kcenon/network/facade/http_facade.h>

using namespace kcenon::network;

core::http_server srv({.server_id = "api", .bind_address = "127.0.0.1", .port = 0});
srv.get("/hello", [](const http::http_request&) {
    http::http_response resp{};
    resp.status_code = 200;
    resp.reason = "OK";
    const std::string body = R"({"status":"ok"})";
    resp.set_header("Content-Type", "application/json");
    resp.body.assign(body.begin(), body.end());
    return resp;
});
```

> See [`examples/http_server_client.cpp`](../../examples/http_server_client.cpp).

## Next Steps

- [Usage Examples](USAGE_EXAMPLES.md) — UDP, WebSocket, `execution_env`, observability, modular CMake targets
- [Facade API Guide](../FACADE_GUIDE.md) — All 9 protocol facades (TCP through HTTP/3 and DTLS)
- [API Reference](../API_REFERENCE.md) — Public header inventory (53 headers) and interfaces
- [Architecture](../ARCHITECTURE.md) — Zero-Asio event loop and BIO-pair TLS pipeline
- [Troubleshooting](TROUBLESHOOTING.md) — Common build, TLS, and runtime diagnostics
