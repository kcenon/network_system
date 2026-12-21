---
doc_id: "NET-MIGR-003"
doc_title: "Consumer Migration Guide (`ISS-160`, `ISS-182`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "MIGR"
---

# Consumer Migration Guide (`ISS-160`, `ISS-182`)

- **Issues / WBS**: `ISS-160` (`WBS-4.14`), `ISS-182` (`WBS-5.20`)
- **Traceability**: `REQ-MIG-02`, `REQ-MIG-03`, `REQ-MIG-04`, `REQ-MIG-05`, `REQ-MIG-06`, `REQ-MIG-11`, `ADR-045`, `ADR-046`
- **Target Version**: `kcenon_network` `1.0.0` (`KCENON_NETWORK_GENERATION == 2`)

## 1. Overview of Architectural Changes

The `asio`-free C++20 `kcenon_network` library replaces the legacy `asio`-based `network_system` runtime with a deterministic OS event-loop runtime (`kqueue` on macOS, `epoll` + `eventfd` on Linux, `IOCP` on Windows 10/11+) and an OpenSSL 3.5+ / 4.x memory BIO-pair TLS engine.

Key guarantees:
- **Zero `asio` dependency** in public headers, private sources, and link targets (`TST-BLD-15`).
- **Zero OpenSSL or OS socket headers** leaked through `include/kcenon/network/**` (`TST-BLD-02`, `REQ-API-04`).
- **Coexistence guard (`ADR-045`)**: mixing legacy `network_system` macros (`NETWORK_SYSTEM_VERSION_MAJOR` / `KCENON_NETWORK_SYSTEM_LEGACY_H`) with `<kcenon/network/version.h>` in the same translation unit triggers a compile-time `#error`.
- **0% performance regression baseline** verified by `make bench` (`REQ-PER-01`).

## 2. Build & CMake Package Migration (`ADR-046`)

Replace legacy `find_package(network_system ...)` with:

```cmake
find_package(kcenon_network 1.0.0 CONFIG REQUIRED)

# Link only the targets you use:
target_link_libraries(my_app PRIVATE
    kcenon::network          # Core runtime + TCP/UDP transport
    kcenon::network_tls      # Optional: TLS 1.2/1.3 (OpenSSL 3.5+ / 4.x)
    kcenon::network_facade   # Public tcp_facade, udp_facade, http_facade, websocket_facade
    kcenon::network_http     # Optional: HTTP/1.1 client/parser
    kcenon::network_ws       # Optional: RFC 6455 WebSocket codec/adapter
)
```

- **No-TLS deployments (`K-20`)**: configure with `-DKCENON_NETWORK_ENABLE_TLS=OFF` (or vcpkg `default-features: []`). Calling TLS entry points returns `error_code::operation_not_supported` without linking OpenSSL.
- **vcpkg**: consume the `kcenon-network` port (`vcpkg.json` `version-semver: "1.0.0"`).

## 3. Header & Namespace Migration

| Legacy Include | Replacement Public Header | Notes |
|----------------|---------------------------|-------|
| `<network_system/network_system.h>` | `<kcenon/network/network_system.h>` | Umbrella header (20 standalone public headers verified) |
| Legacy `i_session` / server / client | `<kcenon/network/interfaces/i_session.h>`, `i_protocol_server.h`, `i_protocol_client.h` | Pure interface layer |
| Legacy `tcp_facade` / `udp_facade` | `<kcenon/network/facade/tcp_facade.h>`, `udp_facade.h` | Supports both compat and new `transport_security` options |
| Legacy `http_facade` / `websocket_facade` | `<kcenon/network/facade/http_facade.h>`, `websocket_facade.h` | I/O-free protocol cores + `stream_conn` adapters |
| Legacy concrete classes (`D5`) | `<kcenon/network/compat/legacy_adapters.h>` | `[[deprecated]]` bridge adapters for staged migration |

All public symbols live in `kcenon::network::abi` (an `inline namespace abi` inside `kcenon::network`, so `kcenon::network::tcp_facade` resolves seamlessly).

## 4. Behavioral Changes & Action Required

1. **Non-blocking backpressure (`ADR-005`, `ADR-006`)**: `send()` never blocks when the per-connection queue (`max_data_bytes`, default 1 MiB) is full. Handle `error_code::backpressure_saturated` by pausing producers until the low-watermark callback fires.
2. **Write-stall deadline (`WBS-0.17`)**: connections that fail to drain pending writes for 30 seconds (default, configurable, must be > 0) are closed to prevent slow-loris memory exhaustion.
3. **Control-frame budget (`K_max = 64 KiB`)**: WebSocket Pong/Close and TLS alerts use a dedicated control queue so data-plane saturation cannot starve protocol keepalives.
4. **Strict TLS defaults (`ADR-022`, `REQ-SEC-12`)**:
   - `transport_security::mode` defaults to `transport_mode::tls_verified` (full certificate + hostname verification, TLS 1.2+ minimum).
   - Disabling verification requires explicit `transport_mode::insecure_no_verification` (never silent fallback).
   - `SSLKEYLOGFILE` is actively rejected (`error_code::tls_policy_rejected`).
5. **Callback lifetime & `execution_env` (`ADR-004`, `ADR-009`)**:
   - External `stop()` waits via `callback_gate` for active callbacks to finish; zero callbacks fire after close.
   - Never destroy `execution_env` from inside one of its own worker threads (violates `F1` invariant and calls `std::terminate()`).
6. **Excluded protocols (`TST-BLD-18`)**: QUIC, HTTP/2, HTTP/3, and gRPC are out of scope and absent from the public API.

## 5. Per-Consumer Migration Checklist (Epic 6)

| Consumer | CMake Find Line | Key Migration Focus |
|----------|-----------------|---------------------|
| `database_server` | `find_package(kcenon_network CONFIG REQUIRED)` | Replace `tcp_facade` + backpressure handling |
| `messaging_system` | `find_package(kcenon_network CONFIG REQUIRED)` | Migrate `messaging_session` & `i_protocol_server` |
| `common_game_server` | `find_package(kcenon_network CONFIG REQUIRED)` | Migrate TCP/UDP facades + `execution_env` ownership |
| `pacs_bridge` | `find_package(kcenon_network CONFIG REQUIRED)` | Migrate HTTP/1.1 & TLS client (`tls_verified`) |
| `file_trans_system` | `find_package(kcenon_network CONFIG REQUIRED)` | Migrate high-throughput streaming + watermark callbacks |
| `pacs_system` | `find_package(kcenon_network CONFIG REQUIRED)` | Apply SOUP change pack (`pacs-soup-change-pack.md`) + TLS 1.3 |
| `dicom_viewer` | `find_package(kcenon_network CONFIG REQUIRED)` | Migrate `kcenon::network_http` / `kcenon::network_ws` client |
| `monitoring_system` | `find_package(kcenon_network CONFIG REQUIRED)` | Migrate metrics exporter + vcpkg port dependency update |

## 6. Legacy EOL & Deprecation Notice Template (`ISS-182` / `REQ-MIG-11`)

When the first downstream consumer enters Phase 6 migration, publish the following notice in the legacy repository `README.md`, `SECURITY.md`, and legacy vcpkg port:

> **DEPRECATION & EOL NOTICE**: The legacy `asio`-based `network_system` package is deprecated as of `[YYYY-MM-DD]`. Active development and security maintenance have moved to `kcenon_network` `1.0.0` (asio-free C++20 runtime, OpenSSL 3.5+ / 4.x). Critical security fixes for the legacy branch will continue until all 8 downstream consumers complete migration or `[EOL Date, minimum +6 months]`, whichever comes later. See `docs/plan/execution/migration-guide.md` for upgrade instructions.
