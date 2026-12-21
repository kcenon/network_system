---
doc_id: "NET-FEAT-003"
doc_title: "Protocol Support Matrix"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "FEAT"
---

# Protocol Support Matrix (v1.0.0 Zero-Asio)

Authoritative support status for all protocol modules in `network_system` v1.0.0 (`KCENON_NETWORK_GENERATION == 2`).

## Protocol Matrix

| Protocol | Facade / Entry Point | CMake Library | OpenSSL Required | Verification Coverage |
|---|---|---|---|---|
| TCP | `facade::tcp_facade` | `kcenon::network_facade` | No (`plaintext`) | `test_transport_layer`, `test_facade_e2e`, `test_parity_1to1`, `test_resilience` |
| TLS 1.2/1.3 & mTLS | `facade::tcp_facade::create_*_secure`, `transport_security` | `kcenon::network_tls` | Yes (`>= 3.5`) | `test_tls_bio_layer`, `test_tls_stream_integration`, `test_tls_cert_rotation` |
| UDP | `facade::udp_facade` | `kcenon::network_facade` | No | `test_transport_layer`, `test_facade_e2e`, `test_parity_1to1` |
| HTTP/1.1 & HTTPS | `facade::http_facade`, `core::http_server` | `kcenon::network_http` | Only for HTTPS | `test_http_ws_cores`, `test_http_ws_adapters`, `fuzz_corpus_runner` |
| WebSocket & WSS | `facade::websocket_facade` | `kcenon::network_ws` | Only for WSS | `test_http_ws_cores`, `test_http_ws_adapters`, `fuzz_corpus_runner` |
| HTTP/2 (`h2`) | `facade::http2_facade`, `core::http2_server/client` | `kcenon::network_http2` | Yes (ALPN `"h2"`) | `test_protocols_v2`, `fuzz_corpus_runner`, `bench_protocols` |
| gRPC | `facade::grpc_facade`, `core::grpc_server/client` | `kcenon::network_grpc` | Yes (over `h2`) | `test_protocols_v2`, `fuzz_corpus_runner` |
| QUIC | `facade::quic_facade` | `kcenon::network_quic` | Yes (OpenSSL 3.5+ QUIC) | `test_protocols_v2`, `examples/quic_echo.cpp` |
| HTTP/3 | `facade::http3_facade`, `core::http3_server/client` | `kcenon::network_http3` | Yes (over QUIC) | `test_protocols_v2`, `fuzz_corpus_runner` |
| DTLS 1.2+ | `facade::dtls_facade` | `kcenon::network_dtls` | Yes (OpenSSL DTLS) | `test_protocols_v2`, `examples/dtls_echo.cpp` |

## Permanently Excluded Surfaces

- **Plaintext HTTP/2 (`h2c`)**: Excluded by `REQ-SEC-02` and `ADR-028` (enforced by `tools/check_gates.py`).
- **External third-party protocol libraries**: Zero dependencies on Asio, `nghttp2`, `grpc++`, `msquic`, `protobuf`, `zlib`, or `LZ4`.
