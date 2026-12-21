---
doc_id: "NET-FEAT-002"
doc_title: "Network System Features"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "FEAT"
---

# Network System Features

> **SSOT**: This document summarizes all capabilities shipped in `network_system` v1.0.0 (`KCENON_NETWORK_GENERATION == 2`, Zero-Asio).

> **Language:** **English** | [한국어](FEATURES.kr.md)

## Core Architecture & Dependencies

- **Zero-Asio native OS backends**: `kqueue` (`EV_CLEAR` on macOS/BSD), `epoll` (`EPOLLET` on Linux), and `IOCP` (`AcceptEx` / `ConnectEx` on Windows 10/11+).
- **Minimal ecosystem footprint**: Requires only `common_system` and `thread_system` when `KCENON_NETWORK_STRICT_DEPS=ON` (and supports `-DKCENON_NETWORK_STRICT_DEPS=OFF` standalone local builds). Zero dependencies on Asio, `nghttp2`, `grpc++`, `msquic`, `protobuf`, `zlib`, `LZ4`, `container_system`, `logger_system`, or `monitoring_system`.
- **Optional OpenSSL 3.5+ / 4.x**: TLS support is enabled by default (`KCENON_NETWORK_ENABLE_TLS=ON`) and can be disabled (`-DKCENON_NETWORK_ENABLE_TLS=OFF`) for zero-OpenSSL TCP, UDP, HTTP/1.1, WebSocket, and sans-I/O codec builds.
- **Modular CMake targets**: 10 public libraries (`network`, `network_tls`, `network_http`, `network_ws`, `network_facade`, `network_http2`, `network_grpc`, `network_quic`, `network_http3`, `network_dtls`) plus umbrella `kcenon::network_all` and 53 standalone public headers.

## Supported Protocols (9 Facades)

| Protocol | Capabilities |
|---|---|
| **TCP & TLS 1.2/1.3 / mTLS** | `tcp_facade`, `create_connection_pool`, borrowed-span `set_span_receive_callback`, CRL &链 verification, OCSP stapling, zero-downtime `reload_tls()`, `adopt_stream_socket()` for external file descriptors |
| **UDP** | `udp_facade`, bounded datagram queues, broadcast, multicast group membership, per-peer idle expiry |
| **DTLS 1.2+** | `dtls_facade`, single-socket multi-peer demux, HMAC-SHA256 stateless cookie exchange (amplification defense) |
| **HTTP/1.1 & HTTPS** | `http_facade` + `core::http_server`, route registration (`GET`/`POST`/`PUT`/`DELETE`/`PATCH`), chunked transfer, keep-alive, in-tree RFC 9110 gzip compression/decompression |
| **WebSocket & WSS** | `websocket_facade`, RFC 6455 framing/UTF-8 validation, automatic ping/pong keepalive, subprotocol negotiation, in-tree RFC 7692 `permessage-deflate` |
| **HTTP/2 (`h2`)** | `http2_facade` + `core::http2_server` / `http2_client`, TLS ALPN `"h2"` (`h2c` excluded), RFC 7541 HPACK static/dynamic + Huffman, flow control, trailers, RFC 9218 priorities, RFC 8441 Extended CONNECT, Rapid Reset & CONTINUATION flood protection |
| **gRPC** | `grpc_facade` + `core::grpc_server` / `grpc_client`, Unary and Server/Client/Bidi streaming, in-tree RFC 1952 gzip, interceptors, `Health/Check+Watch`, `ServerReflection v1/v1alpha`, `round_robin` / `pick_first` health-aware LB |
| **QUIC** | `quic_facade` over OpenSSL 3.5+/4.x native QUIC, multi-stream (`SSL_new_stream`), unidirectional streams (`SSL_STREAM_FLAG_UNI`), TLS 1.3 session ticket resumption & 0-RTT early data, 1-RTT key update, `RESET_STREAM` |
| **HTTP/3** | `http3_facade` + `core::http3_server` / `http3_client`, RFC 9114 framing, RFC 9204 QPACK static & dynamic tables, RFC 9218 `PRIORITY_UPDATE`, RFC 9220 Extended CONNECT (`connect-udp`, `webtransport`, `websocket`) |

## Runtime, Security & Observability

- **`execution_env` thread ownership**: Dedicated event-loop threads, lazy blocking worker pool, reaper thread, and `external_submit` injection for `thread_system::thread_pool`.
- **Bounded backpressure & deadlines**: Per-connection send reservation (`B <= C`), separate control budget (`K <= K_max`), read-idle / write-stall / handshake / close-wait deadlines, and `EMFILE` accept backoff.
- **Explicit security defaults**: `transport_security::tls_strict()` enforces hostname + peer cert verification; `SSLKEYLOGFILE` is blocked in release; `secure_buffer` wipes key material; `crypto_random_bytes()` uses OS CSPRNG.
- **Telemetry**: Lock-free `runtime_metrics` counters and token-bucket `rate_limited_logger`.
