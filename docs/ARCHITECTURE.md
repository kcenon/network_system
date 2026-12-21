---
doc_id: "NET-ARCH-002"
doc_title: "Network System Architecture"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# Network System Architecture

> **SSOT**: This document is the single source of truth for the **network_system v1.0.0 (Zero-Asio)** architecture (`KCENON_NETWORK_GENERATION == 2`).

> **Language:** **English** | [한국어](ARCHITECTURE.kr.md)

> **Cross-reference**:
> [API Reference](./API_REFERENCE.md) · [Facade Guide](./FACADE_GUIDE.md) · [Ecosystem Integration](./ECOSYSTEM.md) · [Migration Guide](./MIGRATION.md) · [SOUP Register](./SOUP.md) · [Performance Baseline](./performance/BASELINE.md)

## Overview

`network_system` v1.0.0 is an **Asio-free C++20 asynchronous networking library** built directly over native operating system event multiplexing (`kqueue` on macOS/BSD, `epoll` on Linux, `IOCP` on Windows 10/11+) and OpenSSL 3.5+ / 4.x.

Key architectural invariants:

- **Zero external protocol or I/O dependencies**: Only [`common_system`](https://github.com/kcenon/common_system) (`Result<T>`, `VoidResult`, `error_info`) and [`thread_system`](https://github.com/kcenon/thread_system) (`thread_pool` integration via `execution_env`) are required when `KCENON_NETWORK_STRICT_DEPS=ON` (default). There are **no** dependencies on Asio, `nghttp2`, `grpc++`, `msquic`, `protobuf`, `zlib`, `LZ4`, `container_system`, `logger_system`, or `monitoring_system`.
- **Optional TLS**: OpenSSL `>= 3.5` (3.5 LTS or 4.x) is required only when `KCENON_NETWORK_ENABLE_TLS=ON` (default). Building with `-DKCENON_NETWORK_ENABLE_TLS=OFF` retains TCP, UDP, HTTP/1.1, WebSocket, and sans-I/O codecs with zero OpenSSL dependency.
- **Public header purity**: All **53 public headers** (`cmake/public_headers.cmake`) installed under `${CMAKE_INSTALL_INCLUDEDIR}/kcenon/network/...` compile standalone and expose zero OS socket, OpenSSL, or Asio includes.
- **9 facades & 10 modular libraries**: Protocol facades (`tcp`, `udp`, `http`, `websocket`, `http2`, `grpc`, `quic`, `http3`, `dtls`) backed by 10 public CMake libraries plus umbrella target `kcenon::network_all` (exported via `lib/cmake/network_system/network_system-config.cmake`).

## Ecosystem Position

`network_system` sits at **Tier 4 (Networking)** in the 14-repository kcenon ecosystem:

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="./assets/diagrams/ecosystem-self-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="./assets/diagrams/ecosystem-self.svg">
  <img src="./assets/diagrams/ecosystem-self.svg" alt="kcenon 14-repository ecosystem topology highlighting network_system">
</picture>

## Layered Architecture

Higher layers depend only on lower abstractions; the runtime core (`kcenon_network_core`) has zero compile-time dependency on OS socket APIs, OpenSSL, or `thread_system`.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="./assets/diagrams/zero-asio-layered-architecture-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="./assets/diagrams/zero-asio-layered-architecture.svg">
  <img src="./assets/diagrams/zero-asio-layered-architecture.svg" alt="network_system v1.0.0 Zero-Asio layered architecture">
</picture>

### 1. OS Multiplexing Backends (`kcenon_network_backend_os`)

- **macOS / BSD**: `kqueue_backend` using edge-triggered `EV_CLEAR` events and `EVFILT_USER` cross-thread wakeup.
- **Linux**: `epoll_backend` using edge-triggered `EPOLLET` and `eventfd(EFD_CLOEXEC)` cross-thread wakeup.
- **Windows 10/11+**: `iocp_backend` using I/O Completion Ports (`AcceptEx`, `ConnectEx`, `PostQueuedCompletionStatus`).
- **Platform socket helper (`socket_ops`)**: Enforces `NONBLOCK`, `CLOEXEC`, `SIGPIPE` suppression (`MSG_NOSIGNAL` / `SO_NOSIGPIPE`), `EINTR` retry, and `SO_ERROR` connect verification.

### 2. Runtime Core (`kcenon_network_core`)

- **5-phase `event_loop`**: (1) fire due timers from `timer_heap` using `clock_source`, (2) wait on `io_backend`, (3) drain cross-thread posted tasks, (4) dispatch completions via `callback_gate`, and (5) run deferred notifications and reclaim slots in `slot_table` (generation tokens prevent stale callback ABA hazards).
- **Transport primitives**:
  - `stream_conn`: Single outbound `send_queue` (bounded data reservation `B <= C` plus separate control budget `K <= K_max`), 17 KiB receive buffer delivering borrowed `std::span<const std::uint8_t>` views, and write-stall / read-idle deadlines.
  - `datagram_sock`: Bounded UDP datagram transport supporting broadcast, multicast, and multi-peer DTLS demux.
  - `listener`: Bounded accept admission (`max_connections`, per-IP caps, `EMFILE` pause/retry).
- **OS CSPRNG**: `crypto_random_bytes()` wraps OS entropy APIs with zero OpenSSL dependency so `KCENON_NETWORK_ENABLE_TLS=OFF` builds share identical security properties.

### 3. Integration Layer & `execution_env` (`kcenon_network_integration`)

- **`execution_env` & `env_handle`**: Threads are owned exclusively by `execution_env` (dedicated event-loop threads, lazy blocking worker pool, and reaper thread). No raw `std::thread` or `std::jthread` exists anywhere else in `include/` or `src/`.
- **Safe non-owning handles**: Components connect via `std::shared_ptr<env_link>` (`env_handle`). Late operations after `execution_env::shutdown()` observe closed link state cleanly without dangling pointers.
- **External pool injection**: `execution_env_options::external_submit` accepts an external executor such as `kcenon::thread::thread_pool` without coupling core I/O hot paths to thread-pool queueing.
- **Name resolution & observability**: `system_resolver` dispatches `getaddrinfo` onto the blocking worker pool behind `bounded_resolver` concurrency caps (`max_in_flight`); `runtime_metrics` and `rate_limited_logger` provide lock-free counters and token-bucket warning throttling.

### 4. TLS Transform Layer (`kcenon::network_tls`)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="./assets/diagrams/tls-zero-copy-pipeline-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="./assets/diagrams/tls-zero-copy-pipeline.svg">
  <img src="./assets/diagrams/tls-zero-copy-pipeline.svg" alt="TLS memory-BIO pipeline, borrowed span receive path, and zero-downtime reload_tls rotation">
</picture>

- **`tls_bio_engine`**: Drives OpenSSL 3.5+/4.x through an in-memory BIO pair (`SSL_write_ex` / `SSL_read_ex`), keeping `src/transport/` completely OpenSSL-free.
- **`tls_stream_conn`**: Integrates `tls_bio_engine` with `stream_conn`, enforces handshake deadlines, and distinguishes clean `close_notify` shutdown from peer truncation.
- **`tls_context_store`**: Compiles `transport_security` (`tls_strict`, `plaintext`, `insecure_no_verification`) into immutable `tls_context_snapshot` instances. `i_protocol_server::reload_tls()` builds and validates a fresh `SSL_CTX` off-lock and atomically swaps the `std::shared_ptr<const tls_context_snapshot>`, rotating certificates with zero dropped active connections.
- **Security hardening**: Rejects `SSLKEYLOGFILE` in release configurations (`reject_keylog_env`), zeroes sensitive buffers via `secure_buffer`, and supports CRL revocation (`crl_check`, `crl_check_all`) plus OCSP stapling.

### 5. Sans-I/O Protocol Cores & Modular Stack

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="./assets/diagrams/protocol-stack-http2-quic-dtls-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="./assets/diagrams/protocol-stack-http2-quic-dtls.svg">
  <img src="./assets/diagrams/protocol-stack-http2-quic-dtls.svg" alt="Zero-Asio protocol stack for HTTP/2, gRPC, QUIC, HTTP/3, and DTLS">
</picture>

All protocol parsers, serializers, and compression codecs are implemented in-tree in C++20 with zero external protocol dependencies:

| Protocol | CMake Target | Core Implementation & Capabilities |
|---|---|---|
| Core Runtime + `execution_env` | `kcenon::network` | `event_loop`, `kqueue`/`epoll`/`IOCP`, `stream_conn`, `datagram_sock`, `listener`, `adopt_stream_socket` |
| TLS 1.2/1.3 & mTLS | `kcenon::network_tls` | `tls_bio_engine`, `tls_context_store` (`reload_tls`), CRL, OCSP stapling |
| HTTP/1.1 & HTTPS | `kcenon::network_http` | `http1_parser`, `http_client_adapter`, `http_server`, chunked transfer, RFC 9110 gzip |
| WebSocket & WSS | `kcenon::network_ws` | `ws_frame`, `ws_stream_adapter`, RFC 6455 subprotocols, RFC 7692 `permessage-deflate` |
| Core Facades | `kcenon::network_facade` | `tcp_facade`, `udp_facade`, `http_facade`, `websocket_facade`, `connection_pool` |
| HTTP/2 | `kcenon::network_http2` | `h2_connection`, `hpack` (RFC 7541 + Huffman), TLS-only ALPN `"h2"` (`h2c` excluded), RFC 9218 priorities, RFC 8441 Extended CONNECT |
| gRPC | `kcenon::network_grpc` | `grpc_facade`, `grpc_server`/`grpc_client`, Unary & Server/Client/Bidi streaming, RFC 1952 gzip, interceptors, `Health/Check+Watch`, `ServerReflection v1/v1alpha`, `round_robin`/`pick_first` LB |
| QUIC | `kcenon::network_quic` | `quic_facade` over OpenSSL 3.5+/4.x native QUIC (`SSL_new_stream`, `SSL_STREAM_FLAG_UNI`), TLS 1.3 resumption, 0-RTT, 1-RTT key update, `RESET_STREAM` |
| HTTP/3 | `kcenon::network_http3` | `http3_facade`, `http3_server`/`http3_client`, RFC 9114 framing, RFC 9204 QPACK static/dynamic + Huffman, RFC 9218 `PRIORITY_UPDATE`, RFC 9220 Extended CONNECT |
| DTLS 1.2+ | `kcenon::network_dtls` | `dtls_facade`, single-socket multi-peer demux, HMAC-SHA256 stateless cookie exchange |
| All Protocols Umbrella | `kcenon::network_all` | Links all protocol facades and modular targets (legacy alias `network_system::network_system`) |

## Build & Package Layout

- **Public Headers**: 53 headers listed in `cmake/public_headers.cmake`, installed under `${CMAKE_INSTALL_INCLUDEDIR}/kcenon/network/`.
- **CMake Config Export**: `lib/cmake/network_system/network_system-config.cmake` and `network_system-targets.cmake` exporting targets under `kcenon::*` plus legacy compatibility aliases (`network_system::network_system`, `NetworkSystem::network-all`).
- **pkg-config**: `lib/pkgconfig/network_system.pc`.
- **Design & Verification Suite**: Detailed ADRs (`ADR-001` through `ADR-050`), requirements, threat model, and traceability matrix live under [`docs/design/plan/charter/scope.md`](./design/plan/charter/scope.md).
