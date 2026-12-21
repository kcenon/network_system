---
doc_id: "NET-GUID-038"
doc_title: "Upstream PR Proposal: Five New Network Error Constants in `common_system` (`ISS-018`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Upstream PR Proposal: Five New Network Error Constants in `common_system` (`ISS-018`)

- **Issue / WBS**: `ISS-018` (`WBS-0.14`)
- **Traceability**: `ADR-048`, `ASM-33`, `RISK-12`, `api-compatibility.md` §3.1
- **Target Repository**: `kcenon/common_system`
- **Status**: Ready for upstream submission

## 1. Motivation

`kcenon_network` (`kcenon/network_system`) delegates its `result<T>` / `void_result` / `error_info` vocabulary directly to `kcenon::common::Result<T>` (`<kcenon/common/patterns/result.h>`). To report non-blocking backpressure saturation, re-entrant callback-context deadlocks, execution environment teardown, disabled optional features (e.g., No-TLS `K-20` builds), and missing secure-transport support without inventing ad-hoc strings or reusing unrelated error codes, five canonical constants in the `-600` network error range are requested in `common_system`.

## 2. Proposed Constants (`-600` Range)

| Proposed `common_system` Constant | Proposed Value | Local Alias in `include/kcenon/network/result.h` | Semantics & Trigger Condition |
|-----------------------------------|----------------|--------------------------------------------------|-------------------------------|
| `operation_not_supported` | `-602` | `error_code::operation_not_supported` | Operation disabled at build or platform level (e.g., calling TLS APIs in a `KCENON_NETWORK_NO_TLS` / `K-20` build) |
| `send_queue_full` | `-607` | `error_code::backpressure_saturated` | Per-connection data send queue (`max_data_bytes`) or control-frame budget (`K_max`) is saturated; non-blocking `send()` returns immediately |
| `execution_environment_shut_down` | `-608` | `error_code::env_shutting_down` | `execution_env::shutdown()` has been initiated or completed; no new event-loop workers or connections may be spawned (`ADR-009`) |
| `secure_transport_unavailable` | `-616` | *(maps to `operation_not_supported` until upstream merge)* | Secure transport (`tls_verified` / `insecure_no_verification`) requested when `kcenon_network_tls` is unavailable or OpenSSL initialization failed (`V2-B-09`) |
| `wait_in_callback_context` | `-617` | *(maps to `invalid_state` until upstream merge)* | Caller invoked a blocking wait/stop from inside an active event-loop callback thread where waiting would self-deadlock (`ADR-004` / `callback_gate`) |

## 3. Backward Compatibility & Rollout Plan

1. Adding five new `inline constexpr int` constants in `kcenon::common::error_codes::network` is strictly additive and preserves ABI/API compatibility for all existing `common_system` consumers.
2. Once merged into `common_system`, `include/kcenon/network/result.h` will alias `kcenon::network::error_code::*` directly to the upstream `common_system` constants (under `#if __has_include(<kcenon/common/patterns/result.h>)`) with `static_assert` checks verifying exact numeric equality.
3. No `network_system` consumer needs code changes if it compares against `kcenon::network::error_code::*`.
