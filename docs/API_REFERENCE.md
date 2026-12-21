---
doc_id: "NET-API-002"
doc_title: "API Reference"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "API"
---

# API Reference

> **SSOT**: This document is the single source of truth for the **network_system v1.0.0 (Zero-Asio)** public API (`KCENON_NETWORK_GENERATION == 2`).

> **Language:** **English** | [한국어](API_REFERENCE.kr.md)

## Overview

`network_system` v1.0.0 exposes **53 standalone-compilable C++20 headers** (`cmake/public_headers.cmake`) installed under `${CMAKE_INSTALL_INCLUDEDIR}/kcenon/network/...` and organized across **9 protocol facades** and **10 public CMake libraries** (plus the `kcenon::network_all` umbrella target).

All public headers contain **zero** OS socket, OpenSSL, or Asio includes and return `result<T>` / `void_result` (`kcenon::common::Result<T>`) instead of throwing exceptions.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="./assets/diagrams/nine-protocol-facades-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="./assets/diagrams/nine-protocol-facades.svg">
  <img src="./assets/diagrams/nine-protocol-facades.svg" alt="Nine protocol facades connecting to unified interfaces, typed core components, transport_security, and execution_env">
</picture>

## Public Headers (53 Total) & CMake Targets

### CMake Targets (`lib/cmake/network_system/network_system-config.cmake`)

| CMake Target | Scope |
|---|---|
| `kcenon::network` | Core runtime (`event_loop`, `stream_conn`, `datagram_sock`), OS backend (`kqueue`/`epoll`/`IOCP`), `execution_env`, `system_resolver` |
| `kcenon::network_tls` | Optional TLS 1.2/1.3 & mTLS engine (`OpenSSL >= 3.5`; omitted when `-DKCENON_NETWORK_ENABLE_TLS=OFF`) |
| `kcenon::network_http` | HTTP/1.1 parser, `http_client_adapter`, `http_server`, RFC 9110 gzip |
| `kcenon::network_ws` | WebSocket framing & stream adapter, RFC 6455, RFC 7692 `permessage-deflate` |
| `kcenon::network_facade` | `tcp_facade`, `udp_facade`, `http_facade`, `websocket_facade`, `adopt_stream_socket`, `connection_pool` |
| `kcenon::network_http2` | `http2_facade`, `core::http2_server`, `core::http2_client`, HPACK (RFC 7541), TLS ALPN `"h2"` |
| `kcenon::network_grpc` | `grpc_facade`, `core::grpc_server`, `core::grpc_client` (Unary + Streaming, Health, Reflection, LB) |
| `kcenon::network_quic` | `quic_facade` over OpenSSL 3.5+/4.x native QUIC (multi-stream, uni streams, 0-RTT, key update) |
| `kcenon::network_http3` | `http3_facade`, `core::http3_server`, `core::http3_client`, QPACK (RFC 9204), RFC 9220 Extended CONNECT |
| `kcenon::network_dtls` | `dtls_facade` (DTLS 1.2+ single-socket multi-peer demux + HMAC-SHA256 stateless cookies) |
| `kcenon::network_all` | Umbrella INTERFACE target linking all 10 targets (legacy alias `network_system::network_system`) |

### Header Groups (`<kcenon/network/...>`)

| Group | Headers |
|---|---|
| Top-level / Core (14) | `version.h`, `export.h`, `fwd.h`, `result.h`, `clock.h`, `observability.h`, `crypto_random.h`, `resolver.h`, `execution_env.h`, `transport_security.h`, `adopt.h`, `tcp_client.h`, `tcp_server.h`, `network_system.h` |
| Types & Integration (2) | `types/result.h`, `integration/thread_integration.h` |
| Interfaces (5) | `interfaces/i_network_component.h`, `interfaces/connection_observer.h`, `interfaces/i_session.h`, `interfaces/i_protocol_server.h`, `interfaces/i_protocol_client.h` |
| Facades (9) | `facade/tcp_facade.h`, `facade/udp_facade.h`, `facade/http_facade.h`, `facade/websocket_facade.h`, `facade/http2_facade.h`, `facade/grpc_facade.h`, `facade/quic_facade.h`, `facade/http3_facade.h`, `facade/dtls_facade.h` |
| Protocol Types (5) | `http/http_types.h`, `http2/http2_types.h`, `grpc/grpc_gzip.h`, `grpc/grpc_types.h`, `http3/http3_types.h` |
| Core Components (12) | `core/connection_pool.h`, `core/http_server.h`, `core/http_client.h`, `core/messaging_server.h`, `core/messaging_client.h`, `core/secure_messaging_client.h`, `core/messaging_udp_server.h`, `core/messaging_udp_client.h`, `core/messaging_ws_server.h`, `core/messaging_ws_client.h`, `core/messaging_quic_server.h`, `core/messaging_quic_client.h` |
| Session, Compat & Experimental (6) | `session/session.h`, `session/messaging_session.h`, `session/quic_session.h`, `detail/session/messaging_session.h`, `compat/legacy_adapters.h`, `experimental/quic_server.h` |

## Runtime Environment & Security Primitives

### `execution_env` & `env_handle` (`<kcenon/network/execution_env.h>`)

- `execution_env(execution_env_options opts = {})`: Owns event-loop threads (`default_loop_threads`), lazy blocking worker pool (`worker_pool_threads`, bounded queue `max_blocking_queue`), and optional external thread pool hook (`external_submit`). Must be destroyed on a user thread (`shutdown()`).
- `env_handle`: Non-owning handle obtained via `execution_env::handle()` exposing `is_open()`, `is_on_env_thread()`, `spawn_loop_worker()`, `post_blocking()`, and `defer_reap()`.

### `transport_security` & `secure_buffer` (`<kcenon/network/transport_security.h>`)

- Factory constructors:
  - `transport_security::tls_strict(tls_policy_config cfg = {})`: Verifies peer certificates and hostname/IP (`verify_peer = true`), defaults to `tls_profile::messaging_tls13` (or `standard_tls12`), supports `revocation_policy` (`none`, `ocsp_staple_required`, `crl_check`, `crl_check_all`, `crl_and_ocsp_staple_required`), ALPN lists, and `reject_keylog_env = true`.
  - `transport_security::plaintext()`: Explicit opt-in to unencrypted transport.
  - `transport_security::insecure_no_verification(tls_policy_config cfg = {})`: Disables certificate verification with warning log + `runtime_metrics::insecure_no_verification_used` counter increment.
- `secure_buffer`: Move-only byte buffer that zeroes storage on destruction (`wipe()`).

### `adopt_stream_socket()` (`<kcenon/network/adopt.h>`)

Adopts an already-connected POSIX fd or Windows `SOCKET` (`std::intptr_t`) into a managed `std::shared_ptr<interfaces::i_session>` using `transport_security` and `adopt_options`.

### `result<T>` & `void_result` (`<kcenon/network/result.h>`)

Aliases `kcenon::common::Result<T>` and `kcenon::common::VoidResult` (`is_ok()`, `is_err()`, `value()`, `error()`).

## Unified Interfaces

- **`interfaces::i_network_component`** (`interfaces/i_network_component.h`): `is_running()`, `wait_for_stop()`, `try_wait_for_stop()`.
- **`interfaces::i_protocol_server`** (`interfaces/i_protocol_server.h`): `start(port)`, `stop()`, `reload_tls(new_policy)`, `connection_count()`, `bound_port()`, `bound_endpoint()`, `set_connection_callback()`, `set_disconnection_callback()`, `set_receive_callback()`, `set_error_callback()`.
- **`interfaces::i_protocol_client`** (`interfaces/i_protocol_client.h`): `start(host, port)`, `stop()`, `is_connected()`, `send(data)`, `close()`, `set_writability_callback()`, `set_receive_callback()`, `set_connected_callback()`, `set_disconnected_callback()`, `set_error_callback()`, `set_observer()`.
- **`interfaces::i_session`** (`interfaces/i_session.h`): `id()`, `is_connected()`, `send(data)`, `close()`, `abort()`, `pause_receive()`, `resume_receive()`, callback setters.

## Protocol Facades (`kcenon::network::facade`)

All 9 facades are detailed with configuration fields and runnable code in the [Facade API Guide](./FACADE_GUIDE.md):

| Facade | Header | Key Methods & Typed Core Classes |
|---|---|---|
| `tcp_facade` | `facade/tcp_facade.h` | `create_server()`, `create_client()`, `create_server_secure()`, `create_client_secure()`, `create_connection_pool()`, `set_span_receive_callback()` |
| `udp_facade` | `facade/udp_facade.h` | `create_server()`, `create_client()` (broadcast, multicast_group, peer idle timeout) |
| `http_facade` | `facade/http_facade.h` | `create_server()`, `create_client()`, `send_request()`, plus `core::http_server` (`route`, `get`, `post`, `put`, `del`, `patch`) |
| `websocket_facade` | `facade/websocket_facade.h` | `create_server()`, `create_client()` (RFC 6455 subprotocols, RFC 7692 `permessage-deflate`) |
| `http2_facade` | `facade/http2_facade.h` | `send_request()`, plus `core::http2_server` & `core::http2_client` (TLS ALPN `"h2"` required) |
| `grpc_facade` | `facade/grpc_facade.h` | `call_unary()`, plus `core::grpc_server` & `core::grpc_client` (Unary, Server/Client/Bidi streaming, interceptors, `Health`, `ServerReflection`, `round_robin`/`pick_first` LB) |
| `quic_facade` | `facade/quic_facade.h` | `create_server()`, `create_client()`, `exchange_multi_stream()`, `send_unidirectional()` |
| `http3_facade` | `facade/http3_facade.h` | `send_request()`, plus `core::http3_server` & `core::http3_client` (QPACK static/dynamic, `connect_protocol()` / `extended_connect()`) |
| `dtls_facade` | `facade/dtls_facade.h` | `create_server()`, `create_client()` (`require_cookie_exchange`, multi-peer demux) |

## Legacy Compatibility (`compat/legacy_adapters.h`)

Deprecated v0.x concrete adapters (`core::messaging_server`, `core::messaging_client`, `core::secure_messaging_client`, etc.) delegate directly to the v1.0.0 facades and `transport_security`. For new code, prefer `kcenon::network::facade::*` and `kcenon::network::core::http*_server/client` / `grpc_server/client`. See [MIGRATION.md](./MIGRATION.md).
