---
doc_id: "NET-ADR-031"
doc_title: "ADR-047 External Socket Adoption Entry Point and Handling of Legacy Pool Injection APIs"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-047 External Socket Adoption Entry Point and Handling of Legacy Pool Injection APIs

- Status: Proposed (2026-12-06, Revision 5)
- Reversibility: Section 1 (signature of the adoption entry point) is Medium. Section 2 is Low. Pre-verification before finalization: `PV-47`
- Related: `../api-compatibility.md` §4, §9. `runtime-architecture.md` §15.2 items 8 and 14. ADR-009, ADR-006 item 6, ADR-041. Requirements API decision 4.8

## Context

### External Sockets
- `pacs_bridge` constructs an asio `io_context`, acceptor, and work guard directly, passes the `asio::ip::tcp::socket` obtained from `async_accept` into the `messaging_session` constructor, and calls `start_session()` (`R4-C48`, `R4-C98`). The baseline session header exposes asio types in its signature (`R2-C04`).
- `pacs_bridge` also has a BSD socket path (`bsd_mllp_server`) that does not depend on asio or `network_system` (`R4-C60`). Selection between the two paths occurs at a single site (R4 §2.7 table).
- `REQ-API-09` (Optional): Provide a public entry point to adopt an OS-level accepted socket handle as a session without exposing asio types. `REQ-API-04`: Installed headers contain no asio.
- Core design: The runtime supports handle adoption (`REQ-IO-27`). Once adopted, the runtime owns and closes the handle. On Windows, handles already associated with another IOCP may be unadoptable (`runtime-architecture.md` §15.2 item 14, `PV-07`).

### Pool Injection
- The existing implementation exposes multiple public mechanisms for injecting a thread pool:
  - `thread_pool_interface` (`submit`, `submit_delayed`, `worker_count`, `is_running`, `pending_tasks`), default implementation `basic_thread_pool`, and manager `thread_integration_manager` in `integration/thread_integration.h` (`R2-C29`, `R1-C95`).
  - When an application calls `network_system::initialize`, the configured pool is stored in `network_context`; if none is set, a pool of `max(32, hw*4)` threads is created (`R1-C93`).
  - `NetworkSystemBridge` accepts a pool via `enable_thread_pool` (`R2-C29`).
  - The CHANGELOG slated `thread_system_pool_adapter`, `common_thread_pool_adapter`, `bind_thread_system_pool_into_manager()`, and related symbols for removal in `v3.0.0` (`R2-C98`).
- Consumer usage: `file_trans_system` is the only consumer using `integration::thread_pool_interface` and `basic_thread_pool` (`R4-C32` usage table rows 12 and 15). The R4 §2.7 table notes that `file_trans_system`'s public header `thread_pool_adapter.h:215` exposes a network type in its signature (no claim ID, so queued for `PV-47`).
- Role of pools in the new design: Loop threads are created by the runtime's thread provider. Name resolution runs on a runtime-dedicated pool (ADR-009, ADR-006 item 6). User offload tasks run on the runtime's offload executor. Consequently, user-supplied pools are not used for event loops or DNS resolution. Retaining the legacy pool injection APIs risks violating `REQ-API-14` (no unread configuration) (§15.2 item 8).
- `common_system`'s `IExecutor` provides `execute(unique_ptr<IJob>&&) -> Result<future<void>>`, `execute_delayed`, `worker_count`, `is_running`, `pending_tasks`, and `shutdown` (`R3-C86`). `thread_system`'s `thread_pool_executor_adapter` implements it (`R3-C46`), with delayed execution implemented via `sleep_for` on a worker thread, occupying a worker for the delay duration (`R3-C47`).

## Options

### External Sockets (Decision 4.8)

- (a) Provide an OS handle adoption entry point in the new API.
  - Pros: Satisfies `REQ-API-09`. Allows consumers to adopt sockets they accepted themselves.
  - Cons: Handle ownership and platform differences (Windows IOCP association, `PV-07`) must be specified as a public contract.
- (b) Omit it and guide `pacs_bridge` to its BSD path (`R4-C60`) or the server facade.
  - Pros: Smaller public surface.
  - Cons: Blocks other self-accept use cases, though `pacs_bridge` is the only evidenced one.
- (c) Keep the legacy constructor taking an asio socket. Violates `REQ-API-04`. Rejected.

### Pool Injection (§15.2 item 8)

- (a) Remove completely (S3). Legacy names become compile errors.
  - Pros: No unread configuration remains.
  - Cons: Breaks `file_trans_system`'s use of `thread_pool_interface` and its public header.
- (b) Repurpose legacy injection functions to supply the runtime's offload executor.
  - Pros: The injected pool is actually used.
  - Cons: Legacy injection sites are process-global (`network_system::initialize`, manager singleton). There is no clean way to wire global injection into non-global runtimes (`REQ-TST-07`), and per-component runtimes for legacy components (ADR-041 item 2) cannot observe a global pool.
- (c) Keep and mark deprecated (S2), leaving them unused anywhere.
  - Cons: Injecting a pool has no effect, conflicting with `REQ-API-14`.
- (d) Split: remove global injection functions, keep standalone utilities (`thread_pool_interface`, `basic_thread_pool`) as deprecated, and introduce `IExecutor` on runtime options as the new injection point.

## Decision

### 1. External Sockets: (a) Adoption Entry Point in the New API Only

- Provide a function of the following shape in the new API (names and signature provisional):

```cpp
// Example
namespace kcenon::network {
using native_socket = /* POSIX: int, Windows: std::uintptr_t (SOCKET) */;
struct session_handlers {           // callbacks supplied prior to adoption
  receive_view_callback on_receive;
  error_callback        on_error;
  disconnection_callback on_disconnect;
};
Result<std::shared_ptr<interfaces::i_session>>
adopt_stream_socket(runtime&, native_socket, transport_security, session_handlers,
                    adopt_options = {});
}
```

- Contract:
  - A successful return transfers ownership; the runtime closes the handle when the session ends. On failure return, ownership remains with the caller and the library does not close the handle. Failures occurring on the loop-thread stage after a successful return (post-registration error, TLS handshake failure) are reported via the error callback and disconnection notification, and the runtime closes the handle (core design §5.2, Revision 4).
  - The handle must be a connected stream socket; otherwise construction fails (validation method defined by the IO design).
  - Callbacks are supplied as function arguments before reads begin, eliminating any race where initial bytes are dispatched before callbacks are attached. Judgment: `i_session` has no start function (`R2-C08`), so attaching callbacks via setters after return could miss early events (setter rule in ADR-043 item 2).
  - Adopted sessions do not emit a separate connection notification. Disconnection and error notifications follow ADR-043.
  - On Windows, a handle already bound to another completion port returns an "unsupported" error (finalized by `PV-07`).
  - `transport_security` is a mandatory parameter with no default value (Revision 2, TLS design ADR-020 item 9). Pass `plaintext()` for plaintext. A TLS server context performs a server-role handshake over the adopted socket. A TLS client context requires an expected peer name (TLS design §19.1 `T-06`). For TLS, read callbacks fire only after handshake completion; on failure, error and disconnection notifications fire per ADR-043 item 1.7 (the "post-success failure" path above).
- **Connection count limits (Revision 4, Security Plan `R-15`, `TH-54`).** An adopted connection is an independent connection belonging to no server component. Because there is no listener, it is not counted against any server component's tally; instead, it is counted by an `adoption_group` (provisional name).
  - `adoption_group` is a shared accounting object constructed from `connection_limits` (ADR-023 item 2). It enforces the total connection cap `max_connections` (`SC-01`) and per-peer-address cap (`SC-02`) on adopted connections belonging to that group, using the same fields and defaults as server components. The peer address is obtained via `getpeername` at adoption time.
  - Callers pass a group via `adopt_options::group`. When omitted, the connection joins the runtime's default group, whose limits come from `runtime_options::adoption_limits` (defaulting to `connection_limits` defaults). Judgment: even applications that omit a group remain protected by default limits; disabling limits requires explicitly selecting `unlimited` by name (same pattern as ADR-023 item 2 and `AR-06`).
  - The loop-thread "connection limit check" step in core design §5.2 (Revision 4) inspects this group's counter. If exceeded, the connection is aborted immediately and fires the error callback (`connection_limit_exceeded` in `network.runtime`, `error_kind` = `resource_limit`, `api-compatibility.md` §16.1) and disconnection notification once each. The counter decrements on disconnection notification.
  - Server component counters and adoption group counters are not combined. Because an application accept loop and a library server never share the same listening port (adoption is for listener-less setups), the same connection is never double-counted.
  - Not enforced by the library: in-flight handshake cap `H` (`SC-30`, a listener mechanism, TLS design ADR-020 item 9) and accept rate. Bounding accepted count, accept rate, and concurrent handshakes prior to adoption is the application's responsibility, documented as a public documentation obligation (Consequence 5).
  - Defaults and aggregation granularity follow ADR-023 (Revision 5, second-pass review `V2-D-05`, `V2-D-06`). Currently ADR-023 sets the per-peer default equal to the total cap, so `SC-02` does not alter decisions in the default adoption-group configuration. When ADR-023 lowers that default or adds IPv6 prefix aggregation, `adoption_group` inherits the same fields and defaults without defining separate values. Judgment: differing limits between server and adoption paths would apply inconsistent caps to the same peer address.
  - Adoption groups have no `H`, so the `V2-D-06` issue (`H` undefined when `max_connections` is `unlimited`) does not arise here. Instead, setting a group to `unlimited` removes all library-side caps on both adopted connections and concurrent handshakes; this is stated in public documentation (Consequence 5).
  - Judgment: Leaving adopted connections uncapped would give applications no baseline defense against `TH-54` (exhausting loops and slots via adopted sockets). Binding them to a server component was rejected because it would force listener-less applications to instantiate dummy server objects.
- The legacy `messaging_session` asio-socket constructor and `start_session` are not defined (S3, compile error; ADR-043 item 3).
- The migration guide entry for `pacs_bridge` documents three paths: (1) pin to its existing BSD path (`R4-C60`), (2) switch to the server facade, or (3) pass the accepted OS handle to `adopt_stream_socket`. How to detach the OS handle from an asio socket without asio closing it is verified in `PV-47`.

### 2. Pool Injection: (d) Remove Global Injection, Deprecate Standalone Utilities, Inject via `IExecutor`

| Legacy Element | Action | Rationale |
|----------------|--------|-----------|
| Pool settings in `network_system::initialize`, `shutdown` | S3 (not defined) | Global state (`REQ-TST-07`); `namespace network_system` prohibited (`REQ-API-08`) |
| `thread_integration_manager`, `bind_thread_system_pool_into_manager()`, `thread_system_pool_adapter`, `common_thread_pool_adapter` | S3 | Global manager; already scheduled for removal (`R2-C98`); no evidenced consumer usage (`R4-C32` usage table) |
| `NetworkSystemBridge` and its configuration | S3 | No evidenced consumer usage (`R4-C32` usage table) |
| `integration::thread_pool_interface`, `basic_thread_pool` | S2 (deprecated). Accepted nowhere by the library; remains solely as a standalone utility | Used by one consumer (`R4-C32` usage table row 15) and possibly exposed in its public header (`PV-47`). Because it is not library configuration, it does not conflict with `REQ-API-14` |
| (New) Runtime option `offload`: `shared_ptr<common::interfaces::IExecutor>` | New API | Runs user offload tasks only. When omitted, uses a runtime-dedicated pool (ADR-041 item 1) |

- Contract for the new injection point:
  - The supplied `IExecutor` is never used for event loops or name resolution; only user offload tasks submitted via the runtime API run on it (`runtime-architecture.md` §15.2 item 8).
  - The runtime holds a shared reference to the executor and does not call `shutdown` on it during runtime destruction. Judgment: shutting down a user-owned resource would break other code sharing that executor.
  - Runtime destruction does not wait for tasks submitted to the executor to finish. Instead, tasks access internal runtime state only through weak handles (ADR-009 item 3-2), ensuring safe execution without touching freed memory after runtime destruction.
  - Delayed execution never calls `execute_delayed`. Delays are scheduled on the runtime timer (ADR-007) and dispatched to the executor upon expiration. Judgment: the adapter's delayed execution blocks a worker thread (`R3-C47`).
- Judgment: Option (b) ("repurpose legacy injection for offload") fails because legacy injection points are global and cannot be bound to non-global runtimes. Option (d) removes global paths while preserving only the standalone utility a consumer uses.

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-API-04` | Satisfied (no asio constructor; handle is an integer type) |
| `REQ-API-09` | Satisfied (new API) |
| `REQ-API-08` | Satisfied (no `network_system::initialize`) |
| `REQ-API-14` | Satisfied. No unread library pool configuration remains |
| `REQ-TST-07` | Satisfied. No global injection |
| `REQ-MIG-06`, `REQ-MIG-11` | Tension (migration guide entries for `pacs_bridge` and `file_trans_system`; `thread_pool_interface` remains for at least one minor version after deprecation) |
| `pacs_bridge` asio socket path | Tension. That source code does not compile (S3) |

## Consequences (Obligations and Constraints)

1. Adoption tests: verify handle closure on session end after successful adoption (counted via seam), handle remaining open on failed adoption, and callback delivery of the first bytes sent by the peer immediately after adoption.
2. Mark `thread_pool_interface` and `basic_thread_pool` with `[[deprecated]]` and add changelog entries.
3. Verify that no loop or DNS resolution tasks execute on a runtime-injected `IExecutor` (checked by task name).

5. Public documentation (Revision 4): "Adopted connections are subject to the total connection limit (`SC-01`) and per-peer-address limit (`SC-02`) per `adoption_group`, counted separately from server components. Bounding accepted count, accept rate, and concurrent handshakes in the application's accept loop is the application's responsibility. Only sockets from which no bytes have been read may be adopted. Because the group's default per-peer limit equals the total group limit, a single peer address can consume the entire group limit under default settings (Revision 5). Setting a group to `unlimited` removes all library-side limits (Revision 5)." Tests: adoption exceeding the group cap terminates via error callback and disconnection notification; per-peer limit enforcement; `SC-01`/`SC-02` tagged tests and mutation tests cover this path as well (ADR-050 item 1).

## Cost of Reversal

- Section 1: Medium. Public signature of one function and one struct. Ownership rules must be fixed before the initial release because changing them later introduces silent double-close defects.
- Section 2: Low. If evidence later justifies restoring a removed global injection facility, it can be added under a new name.

## Pre-Verification

- `PV-47` Socket adoption and pool interface exposure.
  - What to check:
    - Whether any production deployment of `pacs_bridge` actually uses the asio path in non-standalone builds.
    - Whether the official handle-detachment method (`release`, etc.) on `tcp::socket` in `784f226` and the pinned asio version works across all three platforms without asio closing the handle.
    - Whether `file_trans_system`'s `thread_pool_adapter.h` exposes `thread_pool_interface` in a public signature (verifying the R4 §2.7 table), and whether any other repository includes that header.
  - Outcomes that change the decision:
    - If no deployment uses the asio path, simplify the migration guide entry to path (1) (BSD path).
    - If any platform cannot safely detach an asio socket handle, omit path (3) for that platform.
    - If `thread_pool_interface` is absent from consumer public headers, change Section 2 from S2 to S3.

## Revisit Conditions

- When `PV-47` or `PV-07` produces the outcomes listed above.
- When evidence arises to extend adoption to datagram or listener sockets.
- When a requirement arises to run event loops on a user-supplied pool (revisit jointly with the loop thread provider decision in ADR-009).

## Revision History
- Revision 2 (2026-12-06): Adopted TLS design §19.6 item 4 by adding mandatory `transport_security` parameter to `adopt_stream_socket` (initially created plaintext sessions only).
- Revision 3 (2026-12-06): Aligned with core design Revision 4 (§5.2) regarding ownership transfer point (successful return) and notification of subsequent loop-thread failures.
- Revision 4 (2026-12-06): Addressed Security Plan `R-15` (`TH-54`). Adopted connections are independent of server components and are governed by `SC-01` and `SC-02` per `adoption_group` (defaulting to the runtime's default group). Core design §5.2 "connection limit check" inspects this counter. Documented `H` and accept rate as application responsibilities in public documentation (Consequence 5).
- Revision 5 (2026-12-06): Incorporated second-pass review `V2-D-05` and `V2-D-06` items relevant to this ADR. Stated that `adoption_group` defaults and aggregation granularity follow ADR-023 without separate values. Added to public documentation obligations (Consequence 5) that `SC-02` does not alter decisions under defaults and that `unlimited` removes all library limits since groups have no `H`. Per-peer default lowering, IPv6 prefix granularity, and `H` when `N` is `unlimited` belong to ADR-023 (TLS design owner).
