---
doc_id: "NET-GUID-030"
doc_title: "Usage Examples"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Usage Examples

> **SSOT**: This document is the single source of truth for **network_system v1.0.0 Usage Examples**.

> **Language:** **English** | [한국어](USAGE_EXAMPLES.kr.md)

All examples below target `network_system` v1.0.0 (`KCENON_NETWORK_GENERATION == 2`). Full buildable programs for all protocols live in [`examples/`](../../examples/).

## 1. Linking Modular CMake Targets

Link only the protocol modules your application needs:

```cmake
cmake_minimum_required(VERSION 3.24)
project(protocol_consumer LANGUAGES CXX)

find_package(network_system 1.0.0 CONFIG REQUIRED)

add_executable(protocol_consumer main.cpp)
target_compile_features(protocol_consumer PRIVATE cxx_std_20)
target_link_libraries(protocol_consumer PRIVATE
    kcenon::network_facade
    kcenon::network_http2
    kcenon::network_grpc
)
```

Or link the umbrella target `kcenon::network_all` (legacy alias `network_system::network_system`).

## 2. Zero-Copy Span Callbacks & Live Certificate Rotation (`tcp_facade`)

```cpp
#include <kcenon/network/facade/tcp_facade.h>

using namespace kcenon::network;

int main() {
    tls_policy_config tls{};
    tls.cert_chain_path = "/etc/certs/server.crt";
    tls.private_key_path = "/etc/certs/server.key";

    auto srv_r = facade::tcp_facade::create_server_secure(
        "tls-srv", "0.0.0.0", 8443, transport_security::tls_strict(tls));
    if (srv_r.is_err()) {
        return 1;
    }
    auto srv = std::move(srv_r.value());

    (void)facade::tcp_facade::set_span_receive_callback(
        srv, [](const std::string& session_id, std::span<const std::uint8_t> bytes) {
            (void)session_id;
            (void)bytes;
        });

    if (srv->start(8443).is_ok()) {
        // Reload server certificates without dropping listening socket
        (void)srv->reload_tls(tls);
        (void)srv->stop();
    }
    return 0;
}
```

## 3. UDP Datagram Echo (`udp_facade`)

```cpp
#include <kcenon/network/facade/udp_facade.h>

using namespace kcenon::network;

auto srv_r = facade::udp_facade::create_server({
    .server_id = "udp-echo",
    .bind_address = "127.0.0.1",
    .port = 0,
    .auto_start = false,
});
```

> Full client/server sample: [`examples/udp_echo.cpp`](../../examples/udp_echo.cpp).

## 4. WebSocket Server & Client (`websocket_facade`)

```cpp
#include <kcenon/network/facade/websocket_facade.h>

using namespace kcenon::network;

facade::websocket_facade::server_config ws_cfg{};
ws_cfg.bind_address = "127.0.0.1";
ws_cfg.port = 0;
ws_cfg.path = "/ws";
auto ws_srv_r = facade::websocket_facade::create_server(ws_cfg);
```

> Full client/server sample: [`examples/websocket_echo.cpp`](../../examples/websocket_echo.cpp).

## 5. Custom Execution Environment & External Thread Pool Integration

`execution_env` owns event-loop threads and an optional lazy blocking worker pool, or delegates blocking work via `external_submit`:

```cpp
#include <kcenon/network/execution_env.h>
#include <kcenon/network/integration/thread_integration.h>

using namespace kcenon::network;

int main() {
    execution_env_options opts{};
    opts.default_loop_threads = 2;
    opts.worker_pool_threads = 4;
    opts.max_blocking_queue = 2048;

    execution_env env(opts);
    auto h = env.handle();

    if (h.is_open()) {
        (void)h.post_blocking([]() {
            // Blocking work offloaded from the I/O event loop
        });
    }

    // Destroy or explicitly shut down execution_env on a user thread
    env.shutdown();
    return 0;
}
```

## 6. Lock-Free Metrics & Rate-Limited Logging

```cpp
#include <kcenon/network/clock.h>
#include <kcenon/network/observability.h>

using namespace kcenon::network;

runtime_metrics metrics{};
// Pass &metrics into facade server/client factories or track counters atomically.
// Example: check metrics.insecure_no_verification_used.load() or backpressure_rejections.load().
```

## 7. `result<T>` Error Handling

All fallible public APIs return `result<T>` / `void_result` (aliasing `kcenon::common::Result<T>` / `VoidResult`):

```cpp
auto r = srv->start(8080);
if (r.is_err()) {
    const auto& err = r.error();
    std::fprintf(stderr, "Error: %s (code: %d)\n", err.message.c_str(), err.code);
    return 1;
}
```

## See Also

- [`examples/`](../../examples/) — Complete executables for TCP, TLS, UDP, HTTP/1.1, WebSocket, HTTP/2, gRPC, QUIC, HTTP/3, and DTLS
- [Facade API Guide](../FACADE_GUIDE.md)
- [Quick Start](QUICK_START.md)
