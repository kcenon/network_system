---
doc_id: "NET-API-003"
doc_title: "API Quick Reference -- network_system"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "API"
---

# API Quick Reference -- network_system (v1.0.0 Zero-Asio)

Cheat-sheet for the `network_system` v1.0.0 C++20 API (`KCENON_NETWORK_GENERATION == 2`).
For full reference see [API_REFERENCE.md](API_REFERENCE.md) and [FACADE_GUIDE.md](FACADE_GUIDE.md).

---

## CMake Consumption

```cmake
find_package(network_system 1.0.0 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE kcenon::network_all)
```

---

## 9 Protocol Facades

All facades reside in `kcenon::network::facade` and return `result<std::shared_ptr<...>>` or typed responses without throwing exceptions.

### TCP & TLS

```cpp
#include <kcenon/network/facade/tcp_facade.h>
using namespace kcenon::network;

facade::tcp_facade tcp;
auto srv = tcp.create_server({
    .bind_address = "127.0.0.1",
    .port = 8080,
    .security = transport_security::plaintext(),
});

auto cli = tcp.create_client({
    .host = "127.0.0.1",
    .port = 8080,
    .security = transport_security::tls_strict({.ca_bundle_path = "/path/to/ca.pem"}),
});
```

Zero-copy receive view on the loop thread:

```cpp
(void)facade::tcp_facade::set_span_receive_callback(
    session, [](std::span<const std::uint8_t> data) { /* borrowed view */ });
```

### UDP

```cpp
#include <kcenon/network/facade/udp_facade.h>

facade::udp_facade udp;
auto srv = udp.create_server({.port = 5555, .bind_address = "127.0.0.1"});
auto cli = udp.create_client({.host = "127.0.0.1", .port = 5555});
```

### HTTP/1.1 & HTTPS

```cpp
#include <kcenon/network/core/http_server.h>
#include <kcenon/network/facade/http_facade.h>

core::http_server srv({.bind_address = "127.0.0.1", .transport_sec = transport_security::plaintext()});
srv.get("/health", [](const http::http_request&) { return http::http_response::ok("ok"); });
(void)srv.start(8080);

auto resp = facade::http_facade::send_request(
    {.host = "127.0.0.1", .port = 8080, .transport_sec = transport_security::plaintext()},
    {.method = "GET", .target = "/health"});
```

### WebSocket & WSS

```cpp
#include <kcenon/network/facade/websocket_facade.h>

facade::websocket_facade ws;
auto srv = ws.create_server({
    .port = 9090,
    .bind_address = "127.0.0.1",
    .path = "/ws",
    .transport_sec = transport_security::plaintext(),
    .explicit_security = true,
});
```

### HTTP/2 (`h2` over TLS)

```cpp
#include <kcenon/network/facade/http2_facade.h>

core::http2_server h2({.bind_address = "127.0.0.1", .security = transport_security::tls_strict(srv_pol)});
h2.post("/echo", [](const http2::h2_request& r) {
    return http2::h2_response{.resp = http::http_response::ok(r.req.body_string())};
});
```

### gRPC over HTTP/2

```cpp
#include <kcenon/network/facade/grpc_facade.h>

core::grpc_server grpc({.bind_address = "127.0.0.1", .security = transport_security::tls_strict(srv_pol)});
grpc.register_unary("/pkg.Echo/Ping", [](const grpc::grpc_request& req) {
    return grpc::grpc_response{.payload = req.payload};
});
```

### QUIC & HTTP/3

```cpp
#include <kcenon/network/facade/quic_facade.h>
#include <kcenon/network/facade/http3_facade.h>

auto q_srv = facade::quic_facade::create_server({
    .bind_address = "127.0.0.1", .security = transport_security::tls_strict(srv_pol)});

core::http3_server h3({.bind_address = "127.0.0.1", .security = transport_security::tls_strict(srv_pol)});
```

### DTLS 1.2+

```cpp
#include <kcenon/network/facade/dtls_facade.h>

auto d_srv = facade::dtls_facade::create_server({
    .bind_address = "127.0.0.1",
    .security = transport_security::tls_strict(srv_pol),
    .require_cookie_exchange = true,
});
```

---

## Hot-Reload Server TLS & Custom `execution_env`

```cpp
auto reload_r = server->reload_tls(updated_tls_policy_config);

kcenon::network::execution_env env({.default_loop_threads = 2, .worker_pool_threads = 4});
auto cli = facade::tcp_facade::create_client(cfg, nullptr, nullptr, &env);
```
