---
doc_id: "NET-MIGR-001"
doc_title: "Migration Guide: Legacy network_system (v1) to kcenon_network (v2)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "MIGR"
---

# Migration Guide: Legacy `network_system` (v1) to `kcenon_network` (v2)

> **Language:** **English** | [한국어](MIGRATION.kr.md)

This guide summarizes how to migrate downstream C++20 projects from legacy
`kcenon/network_system` (Asio-based v1) to `kcenon_network` v1.0.0
(`KCENON_NETWORK_GENERATION == 2`, zero-Asio native OS event loop + OpenSSL 3.5+/4.x).

## 1. Build System & CMake Targets

### CMake `find_package`

```cmake
find_package(network_system 1.0.0 CONFIG REQUIRED)

# Option A: Link the umbrella target (kcenon::network_all or legacy alias network_system::network_system)
target_link_libraries(my_app PRIVATE kcenon::network_all)
# or: target_link_libraries(my_app PRIVATE network_system::network_system)

# Option B: Link granular targets
target_link_libraries(my_app PRIVATE
    kcenon::network_facade
    kcenon::network_http2
    kcenon::network_grpc
    kcenon::network_quic
    kcenon::network_http3
    kcenon::network_dtls
)
```

### `pkg-config`

```bash
c++ -std=c++20 main.cpp $(pkg-config --cflags --libs network_system)
```

### No-TLS Builds

To build without OpenSSL (TCP, UDP, HTTP/1.1, WebSocket, and sans-I/O codecs):

```bash
cmake -S . -B build/no-tls -DKCENON_NETWORK_ENABLE_TLS=OFF
```

## 2. Header & Namespace Mapping

All 53 public headers are standalone-compilable and contain **zero** OS socket,
OpenSSL, or Asio headers (`REQ-API-04`, `TST-BLD-02`).

| Legacy v1 Component | v2 Public Header | Notes |
|---|---|---|
| Umbrella include | `<kcenon/network/network_system.h>` | Includes core types, interfaces, and facades |
| TCP client / server | `<kcenon/network/facade/tcp_facade.h>` | `facade::tcp_facade` + `core::messaging_client` / `core::messaging_server` |
| TLS / mTLS | `<kcenon/network/transport_security.h>` | `transport_security::tls_strict(tls_policy_config)`, CRL revocation checks, OCSP stapling |
| UDP client / server | `<kcenon/network/facade/udp_facade.h>` | `facade::udp_facade` + `core::messaging_udp_client` / `core::messaging_udp_server` |
| HTTP/1.1 | `<kcenon/network/facade/http_facade.h>` | `core::http_server`, `core::http_client`, `facade::http_facade`, RFC 9110 gzip |
| WebSocket / WSS | `<kcenon/network/facade/websocket_facade.h>` | `facade::websocket_facade` + `core::messaging_ws_client` / `core::messaging_ws_server`, RFC 7692 `permessage-deflate` |
| HTTP/2 (`h2`) | `<kcenon/network/facade/http2_facade.h>` | TLS-only ALPN `"h2"`, RFC 9218 extensible priorities, RFC 8441 Extended CONNECT, `core::http2_server`, `core::http2_client` |
| gRPC | `<kcenon/network/facade/grpc_facade.h>` | Unary + streaming, interceptors, `Health/Check+Watch`, `ServerReflection v1/v1alpha` (`file_containing_symbol`), `round_robin` / `pick_first` health-aware LB |
| QUIC | `<kcenon/network/facade/quic_facade.h>` | OpenSSL 3.5+/4.x native QUIC, multi-stream, unidirectional streams, session resumption, key update, `RESET_STREAM` |
| HTTP/3 | `<kcenon/network/facade/http3_facade.h>` | RFC 9114 + RFC 9204 QPACK static & dynamic table, RFC 9218 `PRIORITY_UPDATE`, RFC 9220 Extended CONNECT (`connect-udp`, `webtransport`, `websocket`) |
| DTLS 1.2+ | `<kcenon/network/facade/dtls_facade.h>` | Single-socket multi-peer demux + HMAC-SHA256 stateless cookies |
| Legacy concrete adapters | `<kcenon/network/compat/legacy_adapters.h>` | Compatibility wrappers for v1 concrete class names |

## 3. Key Behavioral Differences

1. **Zero Asio Dependency**: v2 replaces `asio::io_context` with native OS
   backends (`kqueue` on macOS/BSD, `epoll` on Linux, `IOCP` on Windows) behind
   `execution_env`. Remove any direct `<asio.hpp>` includes from application code.
2. **Explicit Transport Security (`REQ-SEC-01`)**: Servers and clients default
   to `transport_security::tls_strict()`. Plaintext connections must explicitly
   opt in via `transport_security::plaintext()`.
3. **Plaintext HTTP/2 (`h2c`) Excluded (`REQ-SEC-02`, `ADR-028`)**: HTTP/2 and
   gRPC require TLS 1.2+ with ALPN `"h2"`.
4. **Async Client Connect**: `tcp_facade` client `start()` initiates connection
   asynchronously; await `set_connected_callback` before calling `send()`.
5. **Generation Guard**: Check `#if KCENON_NETWORK_GENERATION >= 2` when
   maintaining dual-generation codebases.
