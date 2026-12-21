---
doc_id: "NET-ADR-023"
doc_title: "ADR-028 Protocol Adoption: HTTP/2, gRPC, QUIC, and HTTP/3 (Zero Additional External Dependencies)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-028 Protocol Adoption: HTTP/2, gRPC, QUIC, and HTTP/3 (Zero Additional External Dependencies)

- Status: Accepted (2026-12-10)
- Supersedes / Extends: `ADR-025` Decision Points J-2 (HTTP/2, gRPC) and J-3 (QUIC, HTTP/3)
- Related: `ADR-020`, `ADR-022`, `ADR-024`, `ADR-025`, `ADR-026`, `ADR-046`

## Context

`ADR-025` deferred HTTP/2, gRPC, QUIC, and HTTP/3 to phased decision points (J-2 and J-3) and barred unimplemented entry points via `TST-BLD-18`. To achieve full 1:1 replacement parity with legacy `network_system` while adding **zero additional third-party dependencies** beyond the already-mandatory OpenSSL 3.5+ / 4.x and the `kcenon` ecosystem (`common_system`, `thread_system`, `kcenon_network`), we now open and resolve J-2 and J-3.

## Decision

1. **HTTP/2 (`kcenon::network_http2`, RFC 9113 + HPACK RFC 7541)**:
   - Implemented as a pure C++20 sans-I/O protocol core layered over `tls_stream_conn` with TLS ALPN `"h2"`.
   - Enforces DoS defenses from day one: `MAX_CONCURRENT_STREAMS`, `RST_STREAM` rate limit (Rapid Reset defense), `CONTINUATION` frame limit, header-list size limit, and per-stream/connection flow-control windows.
   - Plaintext `h2c` remains **excluded** (`REQ-SEC-02`, `TST-BLD-18`).

2. **gRPC (`kcenon::network_grpc`, over HTTP/2)**:
   - Implemented as a pure C++20 sans-I/O framing layer over `kcenon::network_http2` (5-byte length-prefixed framing, `content-type: application/grpc`, `:path: /pkg.Service/Method`, `grpc-status`/`grpc-message` trailers, `grpc-timeout`, unary and streaming RPCs).
   - Zero `grpc++` or `protobuf` library dependency: payloads are byte buffers (`std::vector<std::uint8_t>`) so consumers may plug in `container_system` or Protobuf codecs freely.

3. **QUIC (`kcenon::network_quic`, RFC 9000/9002)**:
   - Built directly on the already-mandatory **OpenSSL 3.5+ / 4.x native QUIC API** (`OSSL_QUIC_client_method`, `OSSL_QUIC_server_method`, `SSL_new_listener`, `SSL_handle_events`, `SSL_get_event_timeout`) driven by `kcenon_network`'s `execution_env` and `event_loop` without adding `ngtcp2`, `quiche`, or `msquic`.
   - Preserves strict TLS 1.3 verification (`transport_security`, DNS/IP SAN verification, mTLS, `SSLKEYLOGFILE` rejection).
   - In No-TLS builds (`KCENON_NETWORK_ENABLE_TLS=OFF`), QUIC entry points cleanly return `error_code::operation_not_supported`.

4. **HTTP/3 (`kcenon::network_http3`, RFC 9114 + QPACK RFC 9204)**:
   - Implemented as a pure C++20 sans-I/O frame & QPACK core layered over `kcenon::network_quic`, reusing public `http::http_request` and `http::http_response`.

5. **Build & Gate Boundaries**:
   - All four protocols are exposed as dedicated optional CMake targets (`kcenon::network_http2`, `kcenon::network_grpc`, `kcenon::network_quic`, `kcenon::network_http3`) while preserving zero OS/OpenSSL header leakage (`TST-BLD-02`) and zero `asio` / raw `std::thread` usage (`TST-BLD-15`).
   - `tools/check_gates.py` (`TST-BLD-18`) continues to reject `h2c` plaintext HTTP/2 symbols in public headers while permitting the ADR-028 adopted protocol headers.

## Satisfied Requirements

| Requirement | Judgment |
|-------------|----------|
| `REQ-SEC-02` | Satisfied (plaintext `h2c` remains excluded; HTTP/2 requires TLS with ALPN `"h2"`) |
| `REQ-PRT-44` | Satisfied (`grpc_facade` enforces bounded `max_message_bytes`) |
| `REQ-BLD-15` | Satisfied (zero additional third-party dependencies beyond OpenSSL 3.5+ / 4.x) |

## Consequences

- Zero new third-party dependencies are introduced to `CMakeLists.txt` or `vcpkg.json`.
- All four protocols inherit `kcenon_network`'s deterministic runtime, backpressure, observability, and TLS verification invariants.
