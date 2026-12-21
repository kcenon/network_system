---
doc_id: "NET-GUID-020"
doc_title: "Troubleshooting Guide"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Troubleshooting Guide

> **SSOT**: This document is the single source of truth for **network_system v1.0.0 Troubleshooting**.

> **Language:** **English** | [한국어](TROUBLESHOOTING.kr.md)

Diagnostic checklist and resolutions for common build, TLS, protocol, and runtime issues in `network_system` v1.0.0 (`KCENON_NETWORK_GENERATION == 2`).

## 1. Build & Dependency Issues

### `common_system` or `thread_system` Not Found at Configure Time

- **Cause**: `KCENON_NETWORK_STRICT_DEPS` defaults to `ON`, requiring `common_system` and `thread_system` via `find_package`.
- **Fix**:
  - Pass `CMAKE_PREFIX_PATH` pointing to your installed/vcpkg dependencies, **or**
  - Configure a self-contained local build with `-DKCENON_NETWORK_STRICT_DEPS=OFF`.

### OpenSSL Version Too Old / QUIC Symbols Missing

- **Cause**: `KCENON_NETWORK_ENABLE_TLS=ON` requires **OpenSSL `>= 3.5`** for TLS 1.3 BIO-pair operations, QUIC (`SSL_new_stream`), and HTTP/3. Older distro `libssl1.1` / `3.0` releases cannot satisfy native QUIC targets.
- **Fix**: Install OpenSSL `>= 3.5` (for example via Homebrew or vcpkg) and set `-DOPENSSL_ROOT_DIR=...`, or disable TLS targets with `-DKCENON_NETWORK_ENABLE_TLS=OFF`.

### Standalone Header Leaks / Compiler Errors

- **Cause**: Application compiled with `< C++20`, or missing compiler support.
- **Fix**: Ensure CMake `>= 3.24` and a C++20 compiler (GCC 13+, Clang 17+, AppleClang 14+, MSVC 2022+). Verify all 53 headers compile standalone via `make check-headers` (or `python3 -I tools/check_standalone_headers.py`).

## 2. Connection & Binding Issues

### Client `send()` Fails Immediately After `start()`

- **Cause**: `i_protocol_client::start()` initiates TCP/TLS/WS connection establishment asynchronously. Calling `send()` before `set_connected_callback` fires fails with a disconnected error.
- **Fix**: Register `cli->set_connected_callback(...)` (or poll `cli->is_connected()` with a deadline as shown in [`examples/tcp_echo.cpp`](../../examples/tcp_echo.cpp)) before sending.

### Address Already in Use (`port` Binding Error)

- **Cause**: Another process holds the requested port, or a previous test socket is in `TIME_WAIT`.
- **Fix**: Use ephemeral port binding (`port = 0`) in tests and query `srv->bound_port()` after `srv->start(0)` succeeds.

### `operation_not_supported` on TLS / HTTP/2 / gRPC / QUIC / HTTP/3 / DTLS

- **Cause**: The library was built with `-DKCENON_NETWORK_ENABLE_TLS=OFF` (`KCENON_NETWORK_TLS_ENABLED == 0`), where secure factories return `operation_not_supported`.
- **Fix**: Rebuild with `-DKCENON_NETWORK_ENABLE_TLS=ON` and OpenSSL `>= 3.5`.

## 3. TLS, Security Policy & Protocol Issues

### TLS Handshake Fails with Certificate / Hostname / Revocation Errors

- **Cause**: `transport_security::tls_strict()` fails closed (`verify_peer = true`) when the peer certificate is untrusted, SAN mismatches the target host/IP, or `revocation_policy` (`ocsp_staple_required`, `crl_check`) finds missing/revoked credentials.
- **Fix**:
  - Set `tls_policy_config::ca_bundle_path` (or `ca_directory`) for custom CAs.
  - For HTTP/2 (`http2_facade`) and gRPC (`grpc_facade`), ensure TLS ALPN `"h2"` is negotiated; plaintext HTTP/2 (`h2c`) is intentionally excluded (`REQ-SEC-02`).
  - For local diagnostic testing only, you may opt in explicitly with `transport_security::insecure_no_verification()` (increments `runtime_metrics::insecure_no_verification_used`).

### `SSLKEYLOGFILE` Ignored / Rejected

- **Cause**: `tls_policy_config::reject_keylog_env` defaults to `true` to prevent secret key export in production environments.
- **Fix**: Keep `reject_keylog_env = true` in production; only override explicitly during isolated debugging if needed.

## 4. Runtime, Threading & Backpressure Issues

### `execution_env` Destruction Hang or `env_shutting_down` Errors

- **Cause**: `execution_env::~execution_env()` joins event-loop and worker threads; destroying `execution_env` from *inside* one of its own callbacks deadlocks. Meanwhile, handles still referencing a stopped `execution_env` safely fail with `env_shutting_down`.
- **Fix**: Always destroy or call `execution_env::shutdown()` on a user/main thread **after** stopping servers/clients that use `env.handle()`, or check `env_handle::is_on_env_thread()` first.

### Backpressure Rejections (`backpressure_rejections` Increasing)

- **Cause**: Slow consumer sessions or saturated `max_blocking_queue` bounds triggered send-queue limits or `pause_receive()` backpressure.
- **Fix**: Pass a `runtime_metrics` instance to inspect `backpressure_rejections` and `timeouts_fired`, use `set_writability_callback()` to pace writes, or raise `execution_env_options::max_blocking_queue` / `worker_pool_threads`.

## 5. Verification & Diagnostics Commands

```bash
# Run full CTest suite
ctest --test-dir build --output-on-failure

# Run in-tree runtime & protocol benchmarks
make bench

# Run repository CI and header gates
make check-gates && make check-headers && make check-docs
```

## See Also

- [Quick Start](QUICK_START.md)
- [Usage Examples](USAGE_EXAMPLES.md)
- [Architecture](../ARCHITECTURE.md)
- [API Reference](../API_REFERENCE.md)
