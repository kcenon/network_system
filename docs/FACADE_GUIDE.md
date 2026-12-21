---
doc_id: "NET-GUID-003"
doc_title: "Facade API Guide"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Facade API Guide

> **SSOT**: This document is the single source of truth for the **network_system v1.0.0 Facade API** (`kcenon::network::facade`).

> **Language:** **English**

`network_system` v1.0.0 provides **9 protocol facades** that hide internal event-loop, BIO-pair TLS, and socket details behind value-returning `result<T>` factories, unified interfaces (`i_protocol_server`, `i_protocol_client`, `i_session`), and typed protocol servers/clients.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="./assets/diagrams/nine-protocol-facades-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="./assets/diagrams/nine-protocol-facades.svg">
  <img src="./assets/diagrams/nine-protocol-facades.svg" alt="Nine protocol facades connecting to unified interfaces, typed core servers/clients, transport_security, and execution_env">
</picture>

## Overview of All 9 Facades

| Facade | Header | Security Default | Primary Entry Points |
|---|---|---|---|
| `tcp_facade` | `<kcenon/network/facade/tcp_facade.h>` | Compat `create_*` defaults plaintext; `create_*_secure` requires `transport_security` | `create_server`, `create_client`, `create_server_secure`, `create_client_secure`, `create_connection_pool`, `set_span_receive_callback` |
| `udp_facade` | `<kcenon/network/facade/udp_facade.h>` | Plaintext UDP | `create_server`, `create_client` |
| `http_facade` | `<kcenon/network/facade/http_facade.h>` | Explicit `transport_sec` / `use_tls` | `create_server`, `create_client`, `send_request` (+ `core::http_server`) |
| `websocket_facade` | `<kcenon/network/facade/websocket_facade.h>` | Explicit `transport_sec` / `use_tls` | `create_server`, `create_client` |
| `http2_facade` | `<kcenon/network/facade/http2_facade.h>` | `transport_security::tls_strict()` (ALPN `"h2"`) | `send_request`, `core::http2_server`, `core::http2_client` |
| `grpc_facade` | `<kcenon/network/facade/grpc_facade.h>` | `transport_security::tls_strict()` (ALPN `"h2"`) | `call_unary`, `core::grpc_server`, `core::grpc_client` |
| `quic_facade` | `<kcenon/network/facade/quic_facade.h>` | `transport_security::tls_strict()` | `create_server`, `create_client`, `exchange_multi_stream`, `send_unidirectional` |
| `http3_facade` | `<kcenon/network/facade/http3_facade.h>` | `transport_security::tls_strict()` (ALPN `"h3"`) | `send_request`, `core::http3_server`, `core::http3_client` |
| `dtls_facade` | `<kcenon/network/facade/dtls_facade.h>` | `transport_security::tls_strict()` | `create_server`, `create_client` |

All facades accept optional `execution_env*`, `runtime_metrics*`, and `rate_limited_logger*` parameters for shared loop ownership and lock-free telemetry.

---

## 1. TCP & TLS (`tcp_facade`)

**Header:** `<kcenon/network/facade/tcp_facade.h>`

### Configuration Fields

- `tcp_server_config`: `server_id`, `bind_address` (`"0.0.0.0"`), `port`, `use_ssl`, `security` (`transport_security`), `explicit_security`, `max_connections` (`1024`), `cert_path`, `key_path`, `tls_version`, `max_connections_per_ip`, `read_idle_timeout` (`60s`), `write_stall_timeout` (`30s`), `keep_alive`, `recv_buffer_size`, `send_buffer_size`.
- `tcp_client_config`: `client_id`, `host`, `port`, `use_ssl`, `security`, `explicit_security`, `timeout` (`30s`), `ca_cert_path`, `verify_certificate` (`true`), `auto_start` (`true`), `read_idle_timeout`, `write_stall_timeout`, `keep_alive`.

### Example: TLS Server with Zero-Copy Span Callback & `reload_tls`

```cpp
#include <kcenon/network/facade/tcp_facade.h>

using namespace kcenon::network;

int main() {
    tls_policy_config srv_tls{};
    srv_tls.cert_chain_path = "/path/to/server.crt";
    srv_tls.private_key_path = "/path/to/server.key";

    auto srv_r = facade::tcp_facade::create_server_secure(
        "tls-echo", "127.0.0.1", 0, transport_security::tls_strict(srv_tls));
    if (srv_r.is_err()) return 1;

    auto srv = std::move(srv_r.value());
    (void)facade::tcp_facade::set_span_receive_callback(
        srv, [srv](const std::string& sid, std::span<const std::uint8_t> data) {
            (void)sid;
            (void)data;
        });

    if (auto r = srv->start(8443); r.is_err()) return 1;

    // Zero-downtime certificate rotation:
    (void)srv->reload_tls(srv_tls);
    (void)srv->stop();
    return 0;
}
```

### Connection Pool (`create_connection_pool`)

```cpp
auto pool_r = facade::tcp_facade::create_connection_pool({
    .host = "127.0.0.1",
    .port = 8080,
    .pool_size = 8,
    .security = transport_security::plaintext(),
    .explicit_security = true,
});
if (pool_r.is_ok()) {
    auto pool = std::move(pool_r.value());
    if (auto conn_r = pool->acquire(); conn_r.is_ok()) {
        auto conn = std::move(conn_r.value());
        // use conn ...
        pool->release(std::move(conn));
    }
}
```

---

## 2. UDP (`udp_facade`)

**Header:** `<kcenon/network/facade/udp_facade.h>`

Supports bounded datagrams (`max_datagram_size` default `65507`), `broadcast`, `multicast_group`, `max_peers` (`4096`), and `peer_idle_timeout` (`60s`).

```cpp
#include <kcenon/network/facade/udp_facade.h>

auto srv_r = kcenon::network::facade::udp_facade::create_server({
    .port = 9999,
    .bind_address = "127.0.0.1",
    .server_id = "udp-echo",
});
```

---

## 3. HTTP/1.1 & HTTPS (`http_facade` & `core::http_server`)

**Headers:** `<kcenon/network/facade/http_facade.h>`, `<kcenon/network/core/http_server.h>`

- Supports RFC 9110 gzip compression (`enable_gzip`, `enable_gzip_compression`, `gzip_min_bytes`) implemented in-tree with zero external compression libraries.
- `http_facade::send_request(cfg, http_request)` returns `result<http::http_response>`.
- `core::http_server` adds route handlers (`route()`, `get()`, `post()`, `put()`, `del()`, `patch()`).

---

## 4. WebSocket & WSS (`websocket_facade`)

**Header:** `<kcenon/network/facade/websocket_facade.h>`

- RFC 6455 framing, automatic Ping/Pong keepalive (`ping_interval`), subprotocol negotiation (`subprotocols`), and RFC 7692 `permessage-deflate` (`enable_permessage_deflate`, `deflate_min_bytes`) with an in-tree RFC 1951 codec.

---

## 5. HTTP/2 over TLS (`http2_facade`, `core::http2_server`, `core::http2_client`)

**Header:** `<kcenon/network/facade/http2_facade.h>`

- Plaintext HTTP/2 (`h2c`) is excluded by security policy (`REQ-SEC-02`); TLS with ALPN `"h2"` is enforced.
- Includes RFC 7541 HPACK (static/dynamic + Huffman), RFC 9218 priorities, RFC 8441 Extended CONNECT, and `h2_limits` (`max_rst_stream_per_conn`, `max_continuation_frames`).

---

## 6. gRPC over HTTP/2 (`grpc_facade`, `core::grpc_server`, `core::grpc_client`)

**Header:** `<kcenon/network/facade/grpc_facade.h>`

- Zero `grpc++` or `protobuf` dependencies; uses in-tree 5-byte LPM framing over `kcenon::network_http2` + RFC 1952 gzip.
- `core::grpc_server`: `register_unary`, `register_server_streaming`, `register_client_streaming`, `register_bidi_streaming`, `add_interceptor`, `enable_health_service`, `enable_reflection_service`.
- `core::grpc_client`: Persistent multiplexed channel, `connect_endpoints`, `call_unary`, `call_server_streaming`, `call_client_streaming`, `call_bidi_streaming`, `check_health`, `watch_health`, `list_services`, `round_robin`/`pick_first` LB.

---

## 7. QUIC (`quic_facade`)

**Header:** `<kcenon/network/facade/quic_facade.h>`

- Built directly on OpenSSL 3.5+/4.x native QUIC (`SSL_new_stream`, `SSL_STREAM_FLAG_UNI`).
- Supports `create_server`, `create_client`, `exchange_multi_stream`, `send_unidirectional`, `resume_session_ticket`, `early_data` (0-RTT), `on_session_ticket`, `on_handshake_complete`, and `on_early_data_status`.

---

## 8. HTTP/3 (`http3_facade`, `core::http3_server`, `core::http3_client`)

**Header:** `<kcenon/network/facade/http3_facade.h>`

- Implements RFC 9114 HTTP/3 over OpenSSL QUIC, RFC 9204 QPACK static & dynamic tables, RFC 9218 `PRIORITY_UPDATE`, and RFC 9220 Extended CONNECT (`connect_protocol`, `extended_connect`).

---

## 9. DTLS 1.2+ (`dtls_facade`)

**Header:** `<kcenon/network/facade/dtls_facade.h>`

- Single-socket multi-peer demultiplexing over `datagram_sock` with HMAC-SHA256 stateless cookie exchange (`require_cookie_exchange = true`, `max_sessions = 1024`, `max_datagram_size = 16384`).

## See Also

- [API Reference](./API_REFERENCE.md)
- [Facade API Concise Overview](./facades/README.md)
- [Architecture](./ARCHITECTURE.md)
- [Runnable Examples](../examples/) (`tcp_echo.cpp`, `tls_echo.cpp`, `udp_echo.cpp`, `http_server_client.cpp`, `websocket_echo.cpp`, `http2_server_client.cpp`, `grpc_echo.cpp`, `quic_echo.cpp`, `http3_server_client.cpp`, `dtls_echo.cpp`)
