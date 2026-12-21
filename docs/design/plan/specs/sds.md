---
doc_id: "NET-GUID-058"
doc_title: "Software Design Specification (SDS): `network_system`"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Software Design Specification (SDS): `network_system`

> **Document Status**: Proposed (2026-12-07). Consolidates the three design documents in [`plan/architecture/`](../architecture/README.md) ([`runtime-architecture.md`](../architecture/runtime-architecture.md), [`tls-and-protocols.md`](../architecture/tls-and-protocols.md), [`api-compatibility.md`](../architecture/api-compatibility.md)) and 31 ADRs (`ADR-001`–`012`, `020`–`027`, `040`–`050`) into an implementation-oriented software design specification.
> **Normative Relationship**: Each individual ADR file is the normative source for its design decision, and all ADRs are currently in **Status: Proposed** (Judgment J11). Adoption requires reviewer approval and passing the corresponding pre-verifications (`PV-01`–`PV-52`).

---

## 1. System Architecture Overview

### 1.1 Layer and Build Target Structure

![Core runtime layer diagram](../assets/diagrams/runtime-layers.svg)

To enforce dependency direction and testability, the design is partitioned into five build target groups (none of which depends on `asio`).

| Target Group | Primary Components | Dependencies | Installed |
|---|---|---|---|
| **Runtime Core** | `runtime`, `loop`, `stream_conn`, `datagram_sock`, `listener`, `slot_table`, `timer_heap`, `send_queue`, `dispatcher`, `clock_source`/`resolver`/`execution_env` seams | C++20 standard library, `common_system` result/error types (no `thread_system` dependency) | Private (internal linkage) |
| **OS Backend & Sockets** | `epoll_backend`, `kqueue_backend`, `iocp_backend`, `sockops`, default `sys_api` implementation, OS `crypto_random` translation unit | OS native APIs (`epoll`/`kqueue`/Winsock·IOCP) | Private |
| **TLS & Protocols** | `stream_tls_transform`, `policy_compiler`, `ossl_compat`, `secret_bytes`, I/O-free pure `http1`/`ws` cores (separate target), protocol adapters | Core: 0 dependencies / TLS: OpenSSL 3.5+ (excluded when TLS is disabled in `N` builds) | Public headers + library |
| **Integration & Public API** | `execution_environment` (`thread_system` `thread_base` worker + `thread_pool`), `common_system` `ILogger`/`IExecutor` adapters, `facade/*`, `interfaces/*` | `thread_system`, `common_system` | Public headers + library |
| **Test Support** | `sim_backend`, `sys_api` fault-injection decorator, `fake_clock`, `fake_resolver`, test `crypto_random` translation unit, bad-implementation switches `S-1`–`S-19` | Test-only | **Installation prohibited** (`TST-BLD-18`) |

### 1.2 `thread_system` Integration Boundary (ADR-009, D9 Confirmed)

> **2026-12-07 D9 Confirmed**: A design investigation into extending `thread_system` itself with I/O multiplexing, timers, and a serial executor (`ADR-009` Option (f)) runs first in Phase 0. Once the upstream extension investigation completes, this boundary table will be updated to reflect the upstream extension architecture; if upstream extension proves infeasible or is rejected, the initial design below (Option (d)) applies as the fallback.

- The roles delegated to `thread_system` are limited to two: **thread container** (`thread_base`-derived loop worker) and **blocking task pool** (`thread_pool` for name resolution and offloading).
- The event loop, per-connection serialization, timers, backpressure, cancellation, shutdown, reaper mechanism, and cross-thread post queue are implemented directly in this module.
- The runtime core holds only a non-owning reference to the narrow `execution_env` seam (via a link object); if `PV-09` fails, the seam implementation can be swapped for a `std::thread`-based execution environment in a single place.

---

## 2. Core Runtime Detailed Design (`ADR-001`–`012`)

### 2.1 Event Loop and Threading Model (`ADR-001`, `ADR-002`)

![Five phases of a single loop iteration](../assets/diagrams/runtime-loop-cycle.svg)

- **Loop Execution Model**: The default configuration is a single loop (`N=1`, Open Question 6 confirmed). Caller-driven modes (`run_once(time_limit)`, `run_until_idle()`) spawn zero threads.
- **Connection Affinity and Serialization**: Every connection (`stream_conn`, `datagram_sock`) is pinned to a single `loop` at creation. `send`/`close` calls from user threads enter the `post_queue` and execute serially on that loop thread.
- **Completion Emulation on Readiness Backends (`ADR-001`)**: To unify `epoll`/`kqueue` readiness notifications with the `IOCP` completion interface, per-fd readiness flags (`R`/`W`) and a per-connection fairness budget are maintained: clear the flag on `EAGAIN`, retry inside `sockops` on `EINTR`, and append to the tail of `ready_list` when the budget is exhausted.

![Thread responsibilities for events on a single connection](../assets/diagrams/runtime-thread-sequence.svg)

### 2.2 Connection State Machine, Lifetime, and Late-Event Defense (`ADR-004`, `ADR-005`)

![stream_conn state machine](../assets/diagrams/runtime-stream-conn-states.svg)

- **Generation-Numbered Slot Table (`slot_table`)**: On connection teardown, cleanup runs under the resource owner and increments the slot's generation counter. Late OS events or completion packets carrying a mismatched `(slot_index, generation)` token are discarded immediately (`TST-FLT-07`).
- **Exactly-Once Completion (`op_table`)**: Each pending operation object uses `CAS(pending -> completed)` so that even under races among cancellation, shutdown, and I/O completion, its internal handler runs exactly once. On Windows IOCP, the operation object holds shared ownership of the connection's internal state to prevent memory reclamation before pending `WSARecv`/`WSASend` completions arrive.
- **Single Write Path and Buffer Ownership (`ADR-005`, `ADR-006`)**:
  - Send: Copies or moves caller buffers into the connection's sole `send_queue`; only the loop's single drain function writes to the socket (eliminating overlapping writes by construction).
  - Receive: Passes a borrowed view (`std::span<const std::byte>`) of the loop-owned `recv_buffer` to callbacks (the compatibility layer copies into `std::vector` where required).
  - Backpressure: When queued send bytes exceed the cap (default 1 MiB, provisional), the new API returns a limit error immediately while keeping the connection open; the compatibility path applies the reject-and-close policy (`ADR-044`).

![Flow of operation completion results](../assets/diagrams/runtime-completion-flow.svg)

### 2.3 Timers, Name Resolution, Shutdown, and Cancellation (`ADR-003`, `ADR-007`, `ADR-008`)

- **Timers and Connection Deadlines (`ADR-007`)**: Uses a min-heap (`timer_heap`) driven by a monotonic clock (injectable via `clock_source`), managing all five per-connection deadlines (connect, read idle, write stall, overall idle, close wait) through a single heap timer.
- **Name Resolution (`ADR-008`)**: Executes `getaddrinfo` asynchronously on the blocking worker pool; when the queue cap (1024, provisional) is exceeded, returns a resource-exhausted error immediately (`SC-32`). Because OS resolution calls cannot be cancelled, execution-environment destruction waits for in-flight resolutions to finish (`RISK-03`).
- **Thread Classification and `stop()` Rules (`ADR-003`)**:
  - **Inner threads** (loop thread, inside callbacks, inside `run_once`): `stop()`/`close()` never block and return immediately. `try_wait_for_stop()` returns `wait_in_callback_context`.
  - **Outer threads** (user threads, pool workers, reaper thread): `stop()` closes the gate (`seq_cst`) and waits until all loops perform partial stop, cancel pending operations, and finish in-flight callbacks (`outstanding_work_count == 0`).
  - **User threads**: Execution-environment destruction is permitted only on user threads. Violations are diagnosed as `F1` (destruction outside a user thread), `F2` (static-duration object), or `F3` (reaper cycle), followed by `std::terminate`.

![Close and stop() call flow](../assets/diagrams/runtime-stop-flow.svg)

---

## 3. TLS Transform Layer and Cryptographic Policy Detailed Design (`ADR-020`–`022`, `027`)

![TLS and protocol layer diagram](../assets/diagrams/tls-protocol-layers.svg)

### 3.1 BIO Pair-Based `stream_tls_transform` (`ADR-020`)

![Byte pipeline through the TLS transform layer](../assets/diagrams/tls-byte-pipeline.svg)

- **Socket Isolation**: The TLS layer never touches socket fds directly; it couples to the runtime `stream_conn` receive view and send queue through a 17 KiB input/output BIO pair and a `pump` loop.
- **Reserved Enqueue vs. Control Enqueue**: User `send(m)` checks the reserved size $r(m) = f(m) + e(f(m))$ (accounting for framing and encryption expansion) once at the top of the send lock. TLS-originated output (handshakes, alerts, KeyUpdate, `close_notify`) is accounted separately under the control enqueue budget ($K \le K_{\max}$).
- **OpenSSL Invariants**: The `tls_call` wrapper clears the thread error queue before every call (`REQ-TLS-06`), pins the in-flight write slice across `WANT_WRITE` retries until completion (`REQ-TLS-04`), and halts all further calls on an `SSL*` once it enters the `failed` state after a fatal error (`REQ-TLS-09`).

![TLS transform layer state machine](../assets/diagrams/tls-state-machine.svg)

### 3.2 Shutdown Procedure and Handshake Timeout Cleanup (`ADR-020`, `REQ-TLS-10`, `14`)

- **`SSL_shutdown` Branching**: Return `1` (bidirectional complete) -> shutdown complete; `0` (unidirectional sent; calling `SSL_get_error` is prohibited) -> drain `close_notify` and wait for `ZERO_RETURN` via `SSL_read_ex`; `< 0` -> retry on `WANT_READ`/`WANT_WRITE` or transition to `failed`.
- **Handshake Timeout**: On deadline expiration, the loop thread cleans up in strict order: increment slot generation -> deregister from backend and CAS-cancel pending operations -> free `SSL`/BIO -> close fd -> deliver error/close notification. This prevents Use-After-Free on late ciphertext arrival.

![Cleanup and late ciphertext defense after handshake timeout](../assets/diagrams/tls-handshake-timeout.svg)

### 3.3 Single Policy Compiler, `ossl_compat`, Secrets, and Randomness (`ADR-021`, `022`, `027`)

![TLS policy-to-context compilation pipeline](../assets/diagrams/tls-policy-to-context.svg)

- **`policy_compiler`**: The sole entry point that accepts immutable value types `tls_client_policy`/`tls_server_policy` and configures `SSL_CTX`. API differences across OpenSSL 3.5 / 4.0 / 4.1 are isolated inside `ossl_compat` (`ADR-021`).
- **Four-Layer Secure-Name Defense (`REQ-SEC-01`)**: Single URL scheme table (`https`/`wss` -> TLS mandatory), rejection of `connect(url, transport_security)` mismatches, distinct `secure_*` types (`static_assert(!is_same_v<secure_ws_client, ws_client>)`), and removal of plaintext fallback when `use_ssl=true` in the compatibility facade.
- **Secrets and Randomness (`ADR-027`, Judgment J3)**: Secret material is held in non-copyable, non-loggable `secret_bytes` that zeroes memory on destruction. OS cryptographic randomness (`crypto_random`) is isolated in a single translation unit; fault injection is performed solely by substituting that translation unit at link time in test builds.

---

## 4. Protocol Core, Adapters, and Control Effectiveness Design (`ADR-023`–`026`)

### 4.1 I/O-Free Pure Protocol Cores (`ADR-024`, `ADR-026`)

![Protocol core and adapter boundary](../assets/diagrams/protocol-core-adapter.svg)

- **Structural Separation**: `http1_request_parser`, `http1_response_parser`, `http1_serializer`, `ws_handshake`, `ws_frame_codec`, `ws_utf8`, `ws_message_assembler`, and `ws_close` have no sockets, threads, clocks, global state, or exceptions; they accept `core.feed(bytes, now)` and return `{events, output_bytes, action}`. Unit tests (`UNIT`) and fuzz harnesses (`FUZ`) invoke these exact cores directly.
- **Five Limit Check Points (`L1`–`L5`)**:
  - `L1`: Length/count field decoding (integer overflow check before allocation), `L2`: Cumulative bytes, `L3`: Header/item count, `L4`: Control frame (Ping) rate, `L5`: Decompression output cap (`J-1`).
- **Error-to-Close Path**: On core rejection, the adapter transitions immediately to `send_then_close(bytes, reason)` (sending HTTP 400/413/414/431 or WS Close 1002/1007/1009, then closing gracefully while discarding subsequent input) or `close_now(reason)` (runtime `abort`, linger 0).

![Path from protocol core rejection to connection close](../assets/diagrams/protocol-error-to-close.svg)

### 4.2 Preventing "Defined-Only, Non-Enforced Controls" (`ADR-023`)

![Enforcement architecture for security controls SC-nn](../assets/diagrams/tls-control-enforcement.svg)

Using the machine-readable control table (`SC-01`–`SC-89`) in the security plan as the single source of truth, configuration fields (`control: SC-nn`), enforcement sites (`CONTROL_POINT(SC-nn, predicate)`), test tags (`SC-nn`), and public documentation references are linked and verified in CI on every PR and nightly run via three jobs: **cross-check, mutation, and config-effect**.

---

## 5. Public API, Compatibility Layer, and Packaging Design (`ADR-040`–`050`)

### 5.1 Namespace, Install Tree, and Error Taxonomy (`ADR-045`, `046`, `048`)

![Public namespace structure](../assets/diagrams/api-namespace-tree.svg)

![Installed artifact tree](../assets/diagrams/api-install-tree.svg)

- **Coexistence with Legacy Module**: A new install root (`include/kcenon_network/`), `inline namespace abi`, and a new CMake package name (`kcenon_network`) allow coexistence with legacy `network_system` in the same build tree and executable (`TST-API-07`).
- **Four Error Categories (`ADR-048`, Judgments J4–J6)**: Asynchronous error notifications map onto four `std::error_category` domains (`network.runtime`, `network.tls`, `network.http1`, `network.websocket`) and a shared `error_kind`. Synchronous `Result`-only errors (`invalid_policy`, `invalid_field`, `no_trust_anchors`, `keylog_environment`, `library_version_mismatch`, etc.) are never exposed in asynchronous categories.

### 5.2 Legacy Creation Path and Reaper Thread (`ADR-041`, D11)

![Legacy creation path vs. runtime-injected path](../assets/diagrams/api-legacy-vs-runtime-env.svg)

- Legacy calls without a runtime argument (`create_client(cfg)`) create a component-owned execution environment `X` (1–3 threads).
- If the last handle is released on a thread belonging to another execution environment `Y`, `Y`'s reaper thread asynchronously takes over the destruction of `X`. Reaper cycles trigger `F3` and self-callback drops trigger `F1`, terminating the process after diagnostics (`ADR-041` Clause 3). The reaper mechanism is retained only if `PV-14` passes.

![ADR-041 last-handle drop branching for per-component execution environments](../assets/diagrams/adr-041-legacy-handle-drop.svg)

---

## 6. Pre-Verifications (`PV-01`–`PV-52`) and ADR Adoption Criteria

Irreversible design decisions transition from `Proposed` to `Accepted` only after passing Phase 0 pre-verifications (45 active PVs plus 3 reserved for Phase J) before implementation begins ([`roadmap.md`](../execution/roadmap.md) §§2.1, 6).

| Adoption Bundle | Target ADRs | Required Pre-Verifications (Representative) | Pivot on Failure |
|---|---|---|---|
| **P-2 (Runtime)** | `ADR-001`–`012` | `PV-01`–`15` (`PV-01` 10k-connection prototype, `PV-06` seams, `PV-09` `thread_system` behavior, `PV-13` B/K measurement, `PV-14` reaper) | On `PV-09` failure: fall back to `std::thread` execution environment (Option (e)); on `PV-14` failure: remove reaper |
| **P-3 (TLS)** | `ADR-020`–`023`, `027` | `PV-20`–`27`, `31`, `33`–`36` (`PV-22` BIO pair prototype, `PV-25` OpenSSL 3.5/4.0/4.1 compatibility, `PV-27` keylog detection) | If `ossl_compat` branching is infeasible: revisit `ADR-021` minimum version |
| **P-3 (Protocols)** | `ADR-024`–`026` | `PV-32` (HTTP/1.1 & WS MUST checklist audit) + `U-8` confirmation | If too many MUSTs require clock awareness inside the core: revisit external library alternatives |
| **P-4 (API Compat)** | `ADR-040`–`050` | `PV-40`–`52` (`PV-40` close notification on stop, `PV-41` consumer callback drop patterns, `PV-42` consumer corpus) + `D10`/`D11` confirmation | On corpus failure: reclassify `ADR-040` compatibility tier or extend compatibility layer |
