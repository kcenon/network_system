---
doc_id: "NET-ARCH-005"
doc_title: "Public API, Compatibility Layer, and Package Layout Design"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# Public API, Compatibility Layer, and Package Layout Design

- Status: Proposed (2026-12-06)
- Scope: Public API of the new module, compatibility layer for legacy `network_system`, integration layer, header/namespace/package layout, and behavioral change catalog
- Decision Records: ADR-040 ~ ADR-050 (`adr/`). ADR-051 ~ ADR-059 are reserved
- Inputs (added in Revision 2): `tls-and-protocols.md` §19 (Revision 2, T-01~T-12 rulings)
- Inputs (added in Revision 1): `tls-and-protocols.md` §16 (Revision 1), `plan/security/security-plan.md` §2, §3.2, §10.1 R-11, accepted risks AR-02, AR-04, AR-05 from `threat-model.md`, Core Design Revisions 2 & 3 (ADR-009 §3, `runtime-architecture.md` §9.2)
- Inputs: `meta/plan-conventions.md`, `plan/charter/scope.md` (D1, D5, D9), `plan/requirements/api-migration.md` (through Revision History 2026-12-06, `REQ-API-36`, Decision 4.12, Appendix B-24), `runtime.md` (through Revision History 2026-12-06, `REQ-RT-26`, close-wait deadline in `REQ-TMR-06`, up to `ASM-100`), `testability-build.md`, `runtime-architecture.md` (§14, §15.2), ADR-001 ~ ADR-012 (ADR-009 Revision 2), ADR-022, ADR-023, ADR-025, and fact sections of Investigations R1 ~ R4
- This document does not modify other documents. Gaps and conflicts with other documents are recorded in §12, §13, and §14
- All numerical values either carry a claim ID or are marked "provisional". Every provisional value states how it will be finalized

## 1. Purpose and How to Read

- Define the scope within which consumer code compiles without modification (D5, `REQ-API-01`).
- Define the structure that allows legacy-style code to run without violating Core Design rules (no static execution environment, no destruction on internal threads, blocking rules).
- Specify the disposition (keep as-is, retain with altered contract/behavior, deprecate, remove) and rationale for every public element.
- Document how consumers observe each behavioral change. Items classified as "unobservable" are collected separately (§11.2).
- Detailed rationales and alternatives live in the ADRs. This document consolidates the outcomes, boundaries, and traceability.

## 2. API Layers and Boundaries

### 2.1 Layers

![Public API, Compatibility Layer, and Runtime Structure](../assets/diagrams/api-compat-layers.svg)

### 2.2 Boundary Rules

1. Dependency direction is strictly top-down: Compatibility Layer → New API → Runtime Core → Integration Layer.
2. The compatibility layer uses only public functions of the new API. It never calls the runtime core or `thread_system` directly. Judgment: building the compatibility layer on top of the new API ensures that new-API tests cover much of the compatibility path's behavior as well.
3. Common public types (`i_*`) are shared by both layers. Factory functions in the new API also return `i_session`, `i_protocol_client`, and `i_protocol_server`, so consumers migrating to the new API keep their existing type names.
4. The public surface of the integration layer consists solely of injection points (ADR-046 §4): `ILogger`, `IExecutor`, clock, resolver, seed source, callback exception handler, and tracing hooks.
5. Headers for the runtime core, backends, and protocol implementations are not installed (ADR-045 §4).
6. Behaviors specific to the compatibility layer (auto-start, default disconnect-on-saturation, `vector` copies, per-component execution environments) do not exist in the new API. The new API uses Core Design defaults directly.

## 3. Decision Mapping

### 3.1 ADR Catalog

| ADR | Topic | One-Line Decision | Hard to Reverse | PV |
|-----|-------|-------------------|-----------------|----|
| 040 | Compatibility baseline and levels | Use 784f226 public headers as the declaration source and consumer-corpus compilation as the pass criterion; assign S0~S3 to each element. Concrete classes are migration-guide-only (except `messaging_session`) | Yes | 42, `ASM-21` |
| 041 | Runtime and execution environment for legacy-style creation | Runtime is an optional argument. If omitted, the handle deleter owns a dedicated execution environment (1 loop, 1 pool worker) per component; release on another execution environment's thread delegates destruction to that environment's reaper. Self-thread release terminates after diagnostics | Yes | 41 |
| 042 | Facade return types, start rules, and sync adapters | Keep `Result<shared_ptr<…>>`. Pin the per-facade auto-start table from 784f226. Repeated `start` to the same target while running succeeds. `start` on a finished client (after stop or disconnect notification) opens a new connection (Revision 8). No synchronous adapters | Yes for return type | 42, 43 |
| 043 | Callback contract | Per-connection serialized on the loop thread; setters apply to events dispatched after return. Add setters with default implementations to `i_session` and keep the `messaging_session` name as deprecated. Connections ended by `stop` emit no disconnect notification | Yes for session type | 40, 48 |
| 044 | Send contract | Non-blocking; immediate error on saturation. Compatibility path defaults to "reject + disconnect"; new API defaults to "reject only". `[[nodiscard]]` on new API only. Metrics and rate-limited warnings | Medium | 44 |
| 045 | Names, headers, packages, and coexistence | Same include spelling and namespace with `inline namespace abi`. Separate install root and new package/target/file names. No legacy alias targets. Private headers are not installed | Yes | 45 |
| 046 | Distribution form and ABI | Static by default, shared optional. SONAME uses major.minor; ABI preserved only across patches. No public macros that alter layout. Clock/resolver are public injection points; backends are test-only. `kcenon::network` has no OpenSSL dependency; `tcp_facade` lives in `kcenon::network_facade` (links `network_tls` only in TLS-enabled builds) | Yes | 46 |
| 047 | Socket adoption and pool injection | New API provides OS handle adoption (accepting callbacks and required `transport_security`). Remove Asio constructors. Remove global pool injection; deprecate `thread_pool_interface`; new injection is `IExecutor` on the execution environment | Medium | 47, `PV-07` |
| 048 | Error value system | Callbacks use per-layer categories (`network.runtime`, `network.tls`, `network.http1`, `network.websocket`, each defined in its target) plus common condition `error_kind`; five new constants (fifth is `secure_transport_unavailable`); `Result` uses common constants only. Request the five new constants from `common_system` and do not ship the initial release before they land | Yes | 49 |
| 049 | Blocking rules and unsupported usage | Publish the ADR-003 table extended with compatibility rows. Keep `wait_for_stop` returning `void`, returning immediately on internal threads. Add `try_wait_for_stop`. Internal `stop()` returns success without waiting (meaning stop was accepted, Revision 15) | Yes | 50 |
| 050 | Public surface intersecting security controls | Place a single `/// control: SC-nn` or `none` line on every public config field; CI cross-checks fields, SC table, `CONTROL_POINT`, and `FIELD()` tests. Disabling verification uses `insecure_no_verification` exclusively (compat `verify_certificate=false` maps to it internally with a warning log and counter). Query actual bound address via `i_protocol_server::bound_endpoint()` | Medium | None |

### 3.2 Where Requirements Design Decisions (4.1~4.12) Live

| Decision | Topic | ADR |
|----------|-------|-----|
| 4.1 | Baseline | ADR-040 §1 |
| 4.2 | Facade return types | ADR-042 §1 |
| 4.3 | Auto-start | ADR-042 §2 |
| 4.4 | Per-session callback mechanism and session type | ADR-043 §3 |
| 4.5 | Send saturation | ADR-044 (fixed to option (a) by Core Design, ADR-006) |
| 4.6 | Names, headers, namespaces, and packages | ADR-045 §1~§3 |
| 4.7 | Concrete-class consumers | ADR-040 §4 |
| 4.8 | External socket entry point | ADR-047 §1 |
| 4.9 | Send-completion notification | ADR-044 §1 item 10 (omitted) |
| 4.10 | Private header installation | ADR-045 §4 |
| 4.11 | Parallel operation and legacy repository | ADR-045 §5 (recommendation). Duration in `plan/execution/migration.md` |
| 4.12 | Runtime for legacy-style constructors | ADR-041 |

The bundle layout was kept as proposed with one adjustment: Decision 4.12 (added in a requirements revision) is placed in ADR-041, and Decision 4.9 is placed in ADR-044 so it is reviewed alongside the send contract.

### 3.3 Where `runtime-architecture.md` §15.2 Items Live

| §15.2 Item | ADR |
|------------|-----|
| 1 Blocking rules | ADR-049 §1 |
| 2 Send | ADR-044, ADR-048 §2 |
| 3 Receive | ADR-044 §6, ADR-043 §1 item 6 |
| 4 Callback thread and ordering | ADR-043 §1, §6 |
| 5 Callback setters | ADR-043 §2 |
| 6 Exceptions | ADR-043 §4 |
| 7 Runtime injection, legacy constructors and execution environments (a)~(e) | ADR-041, ADR-048 §3 |
| 8 Pool injection API | ADR-047 §2 |
| 9 Session handle lifetime | ADR-048 §3, ADR-003 §7 |
| 10 Stop and send | ADR-044 §5 |
| 11 Start rules and sync adapters | ADR-042 §2, §3 |
| 12 ABI of injection points | ADR-046 §4 |
| 13 Address types | §4 table (IO design defines the type), §14 |
| 14 Adopted handles | ADR-047 §1 |
| 15 Unsupported usage | ADR-049 §3 |
| 16 Error value catalog | ADR-048, §16 |
| 17 Execution environment row in blocking table | ADR-049 §1 |

## 4. Disposition of Public Elements

Levels: S0 unchanged, S1 retained with altered contract/behavior (declaration compiles, contract or behavior changes), S2 deprecated, S3 removed (ADR-040 §2).

### 4.0 Elements Absent from the Initial Release and Their Consumers (Revision 8, Second Audit V2-E-16)

To support D2 and D5 decision materials, all "absent from the initial release" items scattered across §4.2~§4.5 are consolidated here. What "replacement" means in this document: provide source-compatible replacements for the public elements consumers actually use (the D5 set, ADR-040 §1), and leave the rest pre-decision or undefined. It does not mean re-implementing every feature. The consumer column reproduces only evidence recorded in this document; entries without evidence are marked "No record" and verified via the corpus (`PV-42`).

| Absent from Initial Release | Level | Affected Consumers (Evidence) | Consumer Action | Details |
|-----------------------------|-------|-------------------------------|-----------------|---------|
| HTTP/1.1 server (`http_facade::create_server`) | Pre-Decision (J-1) | Not confirmed in investigations. Whether `messaging_system`'s single `http_facade` call is a server is checked in `PV-42` | If confirmed, triggers J-1; remain on legacy module in the interim | §4.2, §4.5 |
| HTTP & WebSocket compression | Pre-Decision (J-1) | Not investigated | Same as above | §4.5 |
| QUIC (classes, facade, `quic_session`) | Pre-Decision (J-3) | `file_trans_system`, default OFF (confirmed portion of `R4-C74`, `ASM-30`) | Deployments enabling that path remain on legacy module during parallel operation | §4.5, ADR-025 |
| HTTP/2, gRPC, DTLS | Pre-Decision (J-2, J-4) | Not in Appendix A | Migration guide notes "no equivalent" | §4.2, §4.5 |
| h2c, reliable UDP | S3 | No record | No equivalent | §4.2 |
| Concrete classes (`messaging_server`, `messaging_client`, `secure_messaging_client`, `http_client`, `messaging_udp_client`) | **S2 (Adapter provided, D5 finalized)** | `secure_messaging_client`: `pacs_bridge` (`R4-C74`). `http_client`: `file_trans_system`, `monitoring_system` (default OFF) (`R4-C32` usage table row 9) | Deprecated compatibility adapters provided per 2026-12-07 D5 decision. Long-term migration to facades/new API per migration guide | §4.3, §4.6, ADR-040 §4 |
| Unused `unified_*` concrete classes | S3 | No record | No equivalent | §4.3 |
| `messaging_session` Asio socket constructor, `start_session` | S3 | `pacs_bridge` (migration guide item in ADR-047 §1) | Migrate to OS handle adoption or server facade | §4.3, ADR-047 |
| All names in global `namespace network_system`, `network_system::initialize/shutdown`, pool adapters | S3 | No record (§4.3 evidence `R4-C41`, `R1-C93`) | Migrate to the new namespace and runtime | §4.3 |
| Security-prefixed aliases (`secure_ws_client`, etc.) | S3 | No record | Migrate to factories accepting `transport_security` | §4.3 |
| Unused layers (`i_client`, `i_server`, `protocol::*` factories) | S3 | Unused (`R4-C32`, `ASM-20`) | None | §4.3 |

### 4.1 Common Public Types (D5 Set)

| Element | Level | Disposition | Rationale and Evidence |
|---------|-------|-------------|------------------------|
| `i_network_component::is_running()` | S0 | Keep as-is | `R2-C05` |
| `i_network_component::wait_for_stop()` | S1 | Keep `void`. Returns immediately on internal threads | ADR-049 §2, `R4-C51` (consumers overriding it) |
| `i_network_component::try_wait_for_stop()` | New | Virtual function with default implementation | `REQ-API-33`, ADR-049 §2 |
| `i_protocol_client::start/stop/send/is_connected/set_observer` | S1 | Keep signatures. `send` errors on saturation (compat path also disconnects); `stop` drops queued data with no disconnect notification | ADR-044, ADR-043 §6 |
| 4 callback setters and type aliases on `i_protocol_client` | S1 | Keep signatures. Pin activation-point and threading rules in docs | `R2-C06`, ADR-043 §2 |
| `i_protocol_client::close()`, `set_writability_callback()` | New | Virtual functions with default implementations | ADR-044 §2, §5 |
| `i_protocol_server::bound_endpoint()` | New | Virtual function with default implementation. Returns actual bound address and port | ADR-050 §3, `REQ-SEC-03`, `REQ-TST-10` |
| `i_protocol_server::start(port)/stop()/connection_count()` and 4 callback setters | S1 | Keep signatures. No disconnect notification on `stop`; blocking rules apply | `R2-C07`, `R4-C44`, ADR-043, ADR-049 |
| `i_session::id/is_connected/send/close` | S1 | Keep signatures. `close` flushes queued data before closing; `send` saturation rules apply | `R2-C08`, `R4-C79`, ADR-044 |
| New `i_session` members (5 setters, `abort`, `pause_receive`, `resume_receive`) | New | Virtual functions with default implementations returning "not supported" error | ADR-043 §3, `REQ-API-03`, `REQ-API-07` |
| `connection_observer`, `null_connection_observer` | S0 | Keep as-is. Do not add pure virtual members | `R2-C09` |
| `callback_adapter` | S1 | Keep as-is. Fix comment claiming "configure before start" | `R1-C104` item 4, Appendix B-21 |
| `Result`, `VoidResult`, `error_info` | S1 | Always types from `kcenon::common` | `R2-C13`, `REQ-API-11`, Appendix B-19 |
| `std::error_code` categories and values | S1 | Dedicated categories | ADR-048 §1, C-06 |

### 4.2 Facades

| Element | Level | Disposition | Rationale and Evidence |
|---------|-------|-------------|------------------------|
| `tcp_facade`, `udp_facade`: `create_client(cfg)`, `create_server(cfg)` | S1 | Keep names, config fields, and return types. Dedicated execution environment. Keep auto-start table | `R2-C19`~`R2-C21`, `R4-C102`, ADR-041, ADR-042 |
| `websocket_facade::create_client/create_server`, `http_facade::create_client` | S1 | Same as above. No auto-start. WebSocket client/server and HTTP/1.1 client are in scope now | ADR-025 §1 |
| `http_facade::create_server` (HTTP/1.1 server) | Pre-Decision (J-1) | Omitted from initial release. See §4.5 | ADR-025 §2 J-1 |
| QUIC facade | Pre-Decision (J-3) | Omitted from initial release. See §4.5 | ADR-025 §2 J-3 |
| HTTP/2, gRPC, DTLS facades and classes | Pre-Decision (J-2, J-4) | Omitted from initial release | ADR-025 §2 |
| h2c, reliable UDP | S3 | Not defined | ADR-025 §1 |
| `create_client(cfg, runtime&)`, `create_server(cfg, runtime&)` | New | Overloads | `REQ-API-34`, ADR-041 §1 |
| Existing fields of config structs | S1 | Keep names and types. Previously ignored fields are either honored or produce a creation error | `REQ-API-02`, `REQ-API-14`, ADR-023 §2, C-17 |
| `use_ssl`, `verify_cert`, certificate paths in config structs | S1 | Defined by TLS design | ADR-022 §8, §14 |
| New fields in config structs (send saturation policy, etc.) | New | Appended to the end of the struct | ADR-044 §2 |
| TCP connection pool factory and pool config (`pool_size`=10, `acquire_timeout`=30s, `R2-C20`) | S2 | Retain as deprecated (Revision 5), implemented atop the new runtime. `pool_size`: number of clients created at pool creation (connection starts are non-blocking). `acquire_timeout`: upper bound waiting for an available connection. Blocks only on user threads; calling on an internal thread immediately returns `wait_in_callback_context` (same rule as ADR-049). `0` retains legacy infinite-wait semantics mapped to named infinite wait with a warning log and counter (Revision 9, ADR-050 §4). Negative values return `invalid_argument`; `pool_size <= 0` returns `invalid_argument`. Timeout expiry returns `timeout` (-4, common constant `R3-C85`); the legacy error code was not recorded in investigations (`R2-C44` records only defaults and the meaning of 0). Both fields carry `/// control: none` | Judgment: part of the D5 set (ADR-040 §1 includes `R2-C20` config fields), so it cannot be S3. Marked deprecated because the consumer usage table shows no pool usage (`R4-C32` usage table). Actual usage verified via `PV-42` corpus |

### 4.3 Concrete Classes and Auxiliary APIs

| Element | Level | Disposition | Rationale and Evidence |
|---------|-------|-------------|------------------------|
| `session::messaging_session` | S2 | Keep name. Dynamic type of plaintext TCP server sessions. Only the 10 consumer-used members. No public constructor | `R4-C95`, `R4-C96`~`R4-C98`, `REQ-API-06`, ADR-043 §3 |
| `messaging_session` Asio socket constructor, `start_session` | S3 | Not defined | `R2-C04`, `R4-C48`, `REQ-API-04`, ADR-047 §1 |
| `secure_session` | S2 | Dynamic type of TLS server sessions. Defined in `kcenon::network_tls`. Sibling of `messaging_session` (does not inherit from it). Compatibility TCP server sessions have this type when `use_ssl=true` | TLS Design §19.1 T-04, `R4-C80`, `R4-C47` |
| `quic_session` | Pre-Decision (J-3) | Omitted from initial release. See §4.5 | ADR-025 |
| `messaging_server`, `messaging_client`, `secure_messaging_client`, `http_client`, `messaging_udp_client` | **S2 (Adapter provided, D5 finalized)** | Deprecated compatibility adapters provided per 2026-12-07 D5 / Open Question 1 ruling. Delegate consumer-used methods to the new runtime/facades; `secure_messaging_client(id, false)` delegates to `insecure_no_verification` + warning log and `SC-74` counter | `R4-C36`, `R4-C37`, ADR-040 §4 (Revision 3) |
| `unified_*` | S3 | Not defined | Unused layer, ADR-040 §4 |
| Security-prefixed aliases (`secure_ws_client`, `secure_ws_server`, etc.) | S3 | Not defined. Public header tests include negative `static_assert` checks and a "0 `secure_*` names in non-TLS packages" check | `R2-C109`, TLS Design §19.1 T-12 |
| `integration::thread_pool_interface`, `basic_thread_pool` | S2 | Kept only as standalone utilities. Not accepted by the library | `R2-C29`, `R4-C32` usage table, ADR-047 §2 |
| `network_system::initialize/shutdown`, `thread_integration_manager`, pool adapters, `NetworkSystemBridge` | S3 | Not defined | `R1-C93`, `R2-C29`, `R2-C98`, `REQ-TST-07`, `REQ-API-08`, ADR-047 §2 |
| All names in global `namespace network_system` | S3 | Not defined | `R4-C41`, `REQ-API-08`, ADR-045 §1 |
| Unused layers (`i_client`, `i_server`, `protocol::*` factories) | S3 | Not defined | `R4-C32`, `ASM-20`, API Requirements §2.0 |
| Umbrella header `kcenon/network/network_system.h` | S1 or S3 | Includes only public headers. Omitted if unused by the corpus | `R2-C03`, ADR-045 §4, `PV-42` |

### 4.4 New API Public Elements (Summary)

| Element | ADR |
|---------|-----|
| `execution_environment`, `environment_handle`, `execution_environment_options` | ADR-041 §1 |
| `runtime`, `make_runtime`, `make_caller_driven_runtime`, `runtime_options` | ADR-041 §1, ADR-046 §4 |
| Runtime-required factory functions (`transport_security` from TLS design, required bind address) | ADR-041 §1, ADR-022 §8, ADR-023 §1 |
| `adopt_stream_socket`, `native_socket`, `session_handlers` | ADR-047 §1 |
| HTTP/1.1 client (`kcenon::network_http`, provisional name): `make_http_client(runtime&, transport_security, http_client_options)` → `Result<shared_ptr<http_client>>`. `http_client::request(http_request, response_callback)` and convenience methods `get/post/put/del/head/patch` (same names, taking callbacks). `http_request` (method, target, headers, body), `http_response` (status, headers, body). Callback signature `(std::error_code, http_response)`. `http_client_options`: `timeout` (connection establishment and response header receipt, C-33), response body limit, keep-alive | §4.6 (Revision 5) |
| `kcenon::network::errc`, `network_category()`, common condition `error_kind` | ADR-048 §1 |
| `tls_client_context::insecure_no_verification` (name per TLS design) | ADR-050 §2, ADR-022 |
| `kcenon/network/fwd.h`, `kcenon/network/version.h` | ADR-045 §1, §2 |
| Injection interfaces (`clock_source`, `resolver`, seed source, tracing hooks, callback exception handler) | ADR-046 §4 |

### 4.5 Legacy Public Elements for Pre-Decision Protocols

The TLS & Protocols design (ADR-025) omits facades for pre-decision or excluded protocols from the new module. Consumer handling for those legacy elements is as follows:

| Legacy Element | Affected Consumers (Appendix A) | Ruling | Disposition |
|----------------|---------------------------------|--------|-------------|
| QUIC classes (`messaging_quic_client`, `quic_server`, etc.), QUIC facade | `file_trans_system`, default OFF (`R4-C74`, `ASM-30`) | J-3 | Omitted from initial release. Deployments enabling that path stay on the legacy module during parallel operation (default conclusion of ADR-025 J-3). If ruled "include", added additively in a minor version |
| `http_facade::create_server` (HTTP/1.1 server) | Not confirmed in investigations. Whether `messaging_system`'s single `http_facade` usage (`R4-C32` usage table) is client or server is checked via corpus (`PV-42`) | J-1 | Omitted from initial release. Confirmed consumer usage triggers J-1; that consumer remains on the legacy module in the meantime |
| HTTP & WebSocket compression | Not investigated | J-1 | Same as above |
| HTTP/2, gRPC, DTLS | Not in Appendix A | J-2, J-4 | Omitted from initial release. Migration guide states "no equivalent" |
| `http_client` (concrete class) | `file_trans_system`, `monitoring_system` (default OFF), `messaging_system` (mostly comments) (`R4-C32` usage table row 9) | In scope (HTTP/1.1 client) | **S2 (Adapter provided, D5 finalized)**. Preserves existing calls via a deprecated compatibility adapter; long-term migration to the new API's `http_client` is recommended |

- Disposition of `http_facade::create_server` (Revision 2): omitted from the initial release (ADR-040 "Pre-Decision"). The TLS design initially proposed keeping the name and returning `operation_not_supported`, but accepted this level in its rewritten §19. Rationale: (1) no consumer calling this function appears in investigations (ADR-025 §1 table); (2) omitting the name surfaces any caller as a compile error during consumer-corpus compilation (`PV-42`, `REQ-API-01`) before the initial release; (3) avoids keeping an entry point and config struct that always return "not supported" (spirit of `REQ-SEC-08`, `REQ-API-14`); (4) adding it after a decision is purely additive.
- Constraint: consumers using pre-decision elements may remain on the legacy module until those decisions close. Consequently, archiving the legacy repository (`REQ-MIG-17`) may be deferred until after those decisions (§19 Constraint 11).

### 4.6 Replacement for `http_client` (Revision 5, Migration Plan R-06)

- The HTTP/1.1 client is in scope for the initial release (ADR-025 §1; J-1 applies only to the server). `http_facade::create_client` returns `i_protocol_client`, which has no request methods, so a request-oriented public element is added as a row in §4.4.
- Legacy `http_client` (concrete class with `get/post/put/del/head/patch` and `http_response`, `R4-C32` usage table row 9) is provided as an **S2 deprecated compatibility adapter** per the 2026-12-07 D5 ruling (consumers: `file_trans_system` `cloud_http_client`, `monitoring_system` (default OFF)). Long-term migration to the new `http_client` async API is documented in the migration guide.
- Judgment: the new functions deliver results via callbacks; no blocking request functions are provided (ADR-042 §3, `REQ-IO-24`). Whether legacy `get/post` blocked until completion was not determined in investigations (`PV-51`). Consumers relying on blocking calls can wait on their own promise from a user thread. Performing that wait inside a callback may never complete ("discouraged usage" in §17).
- `https` is used only when a TLS context is supplied via `transport_security`. The legacy client rejected `https` (`R2-C39`).

## 5. Runtime and Execution Environment for Legacy-Style Creation Paths

The decision is recorded in ADR-041. The diagram summarizes the core structure.

![Legacy-Style Creation Path vs Runtime-Injected Style](../assets/diagrams/api-legacy-vs-runtime-env.svg)

Outcome when releasing the last handle on each thread type:

| Releasing Thread | Legacy Style | Runtime Style |
|------------------|--------------|---------------|
| User thread | Blocks until stop + destruction (join) of X | Blocks until stop completes |
| Thread of another execution environment Y (loop, callback, pool worker, reaper thread) | Initiates stop, enqueues X onto Y's reap list, and returns immediately. Y's reaper thread destroys X. On Y's destruction, remaining X entries are destroyed after joining the reaper thread | Initiates stop and returns immediately (pool workers and reaper threads are external threads, so they block until stop completes) |
| X's own thread, or the driving thread of a caller-driven runtime | Diagnostics then terminate (F1) | Initiates stop and returns immediately |
| Reap cycle (two legacy-style components hold each other's handles in callbacks and drop them from callbacks) | Diagnostics then terminate (F3) | N/A |

- Rulings follow Core Design ADR-003 §1 table (B)~(D) (Revision 4): an execution environment may be destroyed only on a user thread.
- The design judgment and conditions for accepting process termination are in ADR-041 §4. Accepting the risk belongs to D11 (recommendation, pending user confirmation) and holds only upon user confirmation (Revision 8, Ruling J1). Alternatives that defer destruction or refuse release were rejected in ADR-041 (g). The precondition (consumers do not release the last reference inside their own callback) is checked in `PV-41`.
- In legacy style, callbacks of different components continue to run on different threads as before. Sharing a runtime serializes them (C-10).

## 6. Facade Return Types and Start Rules

The decision is recorded in ADR-042.

| Facade | `create_client` | `create_server` | Repeated `start` |
|--------|-----------------|-----------------|------------------|
| tcp | Starts connecting inside creation (non-blocking) | Does not start | Running, same target: success (no-op). Running, different target: `already_exists`. Finished (after stop or disconnect notification): starts a new connection (Revision 8, ADR-042 §2) |
| udp | Starts inside creation | Starts inside creation | Same |
| websocket, http | Does not start | Does not start | Same |
| New API (runtime required) | Does not start | Does not start | Same |

- Return type is `Result<shared_ptr<i_protocol_client/i_protocol_server>>`.
- No synchronous connection adapter is provided; consumers already wait on their own (`R4-C67`).

## 7. Public Callback Contract

The decision is recorded in ADR-043.

1. Callbacks for a single connection run exclusively on that connection's loop thread, one at a time.
2. Ordering: connected notification → receive notifications (in read order) → (at most one error notification) → disconnected notification. No notification is emitted for that connection after the disconnected notification.
3. Connections ended by stop (`stop()`, execution environment destruction) emit neither an error notification nor a disconnected notification.
4. Public methods never invoke a user callback synchronously on the calling thread before returning.
5. Inside callbacks, calling `send`, `close`, `abort`, setters, and `stop()` is permitted. Blocking rules are specified in §15.
6. Setters may be called at any time from any thread. They take effect for events dispatched after the setter returns. Session callbacks set inside the connected callback receive data starting from the very first received byte.
7. A received `span` is valid only until the callback returns. Legacy callbacks taking `vector` receive a copy.
8. All exceptions thrown by callbacks are caught. The default policy disconnects only that connection and emits a single "callback exception" error. This can be overridden via the runtime options handler (legacy-style creation has no handler slot).
9. For any event kind with a per-session callback installed, only the per-session callback is invoked on that session; event kinds without a per-session callback fall back to the server callback.
10. For TLS and WebSocket connections, the connected notification fires only after the handshake (including certificate verification and upgrade response validation). On failure, one error notification and one disconnected notification fire, with no connected notification.
11. The disconnect reason is carried by the immediately preceding error notification; a clean close has no error notification. TLS termination outcomes: clean (no error notification), truncation `truncated`, incomplete shutdown `shutdown_incomplete`, close-wait timeout `shutdown_timeout` (all in `network.tls`). Plaintext close-wait timeout is `close_timeout` in `network.runtime`. `abort()` is preceded by an `operation_cancelled` error notification for both plaintext and TLS. Only `close()` sends `close_notify`; `stop()`, `abort()`, and saturation disconnect do not (TLS Design §19.4).

## 8. Public Send Contract

The decision is recorded in ADR-044.

1. `send` never blocks on any thread. Success means "accepted into the send queue".
2. Bytes from a single `send` are never interleaved. Sequential `send` calls from the same thread are transmitted in order.
3. Each `send` is accepted atomically in full or rejected in full.
4. On saturation: the new API returns `send_queue_full` and keeps the connection open. The compatibility path returns `send_queue_full`, disconnects the connection, and invokes the error callback followed by the disconnected notification (configurable).
5. Sending on a closed connection returns `connection_closed`.
6. If transmission fails after acceptance, the error callback fires followed by the disconnected notification.
7. There is no send-completion notification. Flushing a final message is guaranteed via `close()`. `stop()` discards queued data.
8. Saturation rejections and queued bytes are metered (SC-74). Saturation warning logs follow Security Plan SC-70: 1 per second per connection per kind (provisional).
9. The send limit applies to reserved bytes including framing and TLS expansion.
10. Sending a protocol field containing prohibited characters returns `invalid_argument` and keeps the connection open (same on the compatibility path).
11. If control output accumulates because the peer is not reading, the connection may be closed with "control output limit exceeded" (`control_output_limit`), regardless of the saturation policy.

## 9. External Socket Adoption and Pool Injection

The decision is recorded in ADR-047.

- `adopt_stream_socket(runtime&, native_socket, transport_security, session_handlers, options)`: a successful return transfers ownership; on failure, ownership remains with the caller. Reading starts only after the callbacks passed as arguments are registered.
- Connection count limits (Revision 4, Security Plan R-15, TH-54): adopted connections are standalone connections not belonging to any server component. They are subject to a total connection limit (SC-01) and a per-remote-address limit (SC-02) scoped to an `adoption_group` (provisional name; passed via `options.group`, defaulting to the runtime's default group, with limits in `runtime_options::adoption_limits`). These counters are separate from server component counters. Exceeding a limit immediately disconnects with an error callback (`connection_limit_exceeded`) and disconnected notification. The "connection limit check" in Core Design §5.2 consults these counters.
- Not enforced on adopted sockets: in-flight handshake limit `H` (SC-30) and accept rate. Public documentation states: "Enforcing accept counts, accept rates, and in-flight handshake limits in the application's accept loop is the application's responsibility. Only sockets from which no bytes have been read may be adopted" (ADR-047 Consequence 5).
- No constructors accepting Asio sockets exist.
- No global pool injection exists. User executors are supplied via `IExecutor` in execution environment options and are used exclusively for user offloading work, never for event loops or DNS resolution.

## 10. Headers, Namespaces, and Package Layout

The decisions are recorded in ADR-045 and ADR-046.

### 10.1 Namespaces

![Public Namespace Tree](../assets/diagrams/api-namespace-tree.svg)

Exact spellings of sub-namespaces match 784f226 and are verified by the declaration cross-check table (`PV-42`).

### 10.2 Install Tree

![Installed Artifacts Tree](../assets/diagrams/api-install-tree.svg)

- Header directory names follow the spelling in 784f226. File names in the tree that do not exist in 784f226 (`version.h`, `fwd.h`, `runtime/`, `error/`) are provisional.
- Public headers do not include Asio, OS socket headers, or OpenSSL headers. Every header compiles standalone from the installed tree (`REQ-API-04`, `REQ-BLD-13`).

### 10.3 Packages and Coexistence

| Item | Legacy Module | New Module (Provisional) |
|------|---------------|--------------------------|
| CMake package | `network_system`, port `NetworkSystem` | `kcenon_network` |
| Targets | `network_system::network_system`, `NetworkSystem::network-all` | `kcenon::network`, `kcenon::network_tls`, `kcenon::network_facade`, `kcenon::network_ws`, `kcenon::network_http` (ADR-046 §2). TLS support is a package build option (default ON) |
| Library files | `network_system`, `NetworkSystem` | `kcenon_network`, etc. |
| Generation macro | Verified in `PV-45` | `KCENON_NETWORK_GENERATION` = 2, `KCENON_NETWORK_VERSION_*` |

- The unit of coexistence is the build target. Any single translation unit includes headers from only one of the two modules. Objects from the two modules cannot be passed across each other.
- No alias targets with legacy names are exported.

### 10.4 Security Control Annotations on Config Fields (ADR-050 §1)

- Place a single line `/// control: SC-nn[, SC-mm]` or `/// control: none` immediately above every public config field. Deprecated fields add `/// deprecated: <replacement>`.
- Config-effect tests carry the `FIELD("<struct>.<field>")` tag.
- CI cross-check: every field has a `control:` line, every referenced SC exists in the Security Plan SC table, every "config field" row in the SC table appears on some field, every field has a `FIELD()` test, and every `control: SC-nn` has a `CONTROL_POINT(SC-nn, …)`. This is the automated check for `REQ-API-14` and `REQ-SEC-08`.
- Examples of compatibility field mappings: `use_ssl` → SC-37, `verify_certificate` → SC-35, bind-address field → SC-51, `max_message_size`/`idle_timeout`/`handshake_timeout_ms` → SCs of the target fields in the ADR-023 §2 limits struct. The full mapping table is maintained as the same table as T-09's mapping table.

### 10.5 Zero and Negative Values in Legacy Configs (Revision 9, `REQ-SEC-12`, ADR-050 §4)

The decision is recorded in ADR-050 §4. Summary: fields with evidence that `0` meant disabled/unlimited in the legacy implementation (`ping_interval`, `R2-C47`; `acquire_timeout`, `R2-C44`) are translated to named disabled/infinite-wait modes and emit a warning log and counter (SC-74) on every creation. Fields without such evidence or already rejected by the legacy implementation (TCP `timeout`, `R2-C21`; HTTP `timeout`; `pool_size`) return a creation error for values `<= 0` and are never silently converted to defaults. The two fields mapped to disabled are not ingress defenses under `REQ-SEC-04`; they are not direct subjects of D10, sharing only the same principle (preserve legacy behavior with a warning) as the D10 recommendation.

### 10.6 Compatibility Layer Logging (Revision 12, `TH-59`)

The decision is recorded in ADR-050 §5. Warning and informational logs in the compatibility layer (C-19, C-34 series, SC-51, B-23, socket adoption, callback exceptions, OS error strings) follow ADR-012 §6. Remote-influenced strings are emitted only through the text-field type (length-capped, control characters escaped as `\xHH`), and addresses only through the numeric-address field type. No path accepts raw peer data into log fields. The reason string in observer `on_disconnected` contains only `message()` (candidate behavioral change C-35, verified in `PV-40`).

## 11. Behavioral Change Catalog (X-07)

Design outcomes are filled in for Appendix B items, and design-added items are numbered `C-*`. "How Observed" uses four categories:

- Compile error: build fails (includes CMake configure/link failures).
- Warning: builds with compiler warnings (`[[deprecated]]`, etc.).
- Runtime error: produces a programmatically observable outcome such as a `Result` error, error callback, diagnostic termination, or creation failure.
- Unobservable: code continues to run and only the outcome differs. Collected in §11.2. Rows visible only in runtime logs or counters are placed here with "(visible in logs only)" appended (Revision 10, matching Migration Plan §6.1).

### 11.1 Observable Changes

| ID | Item | New Behavior (Design Outcome) | How Observed | Basis |
|----|------|-------------------------------|--------------|-------|
| B-1 | Send limit | Non-blocking; immediate error on saturation. Compat path also disconnects | Runtime error (`send_queue_full`; compat path also emits error callback and disconnected notification) | ADR-044 |
| B-3 | Write failure notification | Error callback followed by disconnected notification | Runtime error | ADR-044 §1 item 6 |
| B-4 | `tcp_facade` `timeout` | Enforced or creation error | Runtime error (connect-timeout callback or creation error) | `REQ-API-14`, ADR-023 §2 |
| B-5 | `use_ssl` | Enforces TLS or creation error (TLS design) | Runtime error | ADR-022 §8, §14 |
| B-6 | Hostname verification | Per TLS design | Runtime error (verification-failure callback) | ADR-022 |
| B-7 | QUIC certificate verification | No QUIC in initial release (C-24). Verification-enabled QUIC appears only if J-3 includes QUIC | N/A (initial release). Runtime error (verification failure) after J-3 | ADR-025 §2 J-3, C-24 |
| B-8 | HTTPS, `wss://`, `secure_ws_*` | Never falls back to plaintext (TLS design) | Runtime error or compile error (if aliases are undefined) | ADR-022 §8 |
| B-12 | Idle connection cleanup | Defaults set by runtime/security designs. When enabled, emits deadline-specific errors | Runtime error (deadline callback) | ADR-048 §4 |
| B-19 | `Result` type | Always the `common` type | Compile error (only for code that disabled the macro and used members of a custom `Result`) | ADR-046 §3 |
| B-9 | TLS client `start` | Merged into B-22 (Revision 8): non-blocking, reports result via callback. Handshake deadline expiry reports `handshake_timeout` in `network.tls` | Compile error (`secure_messaging_client` removal, same as B-22) | ADR-042 §3, ADR-040 §4 |
| B-22 | Blocking start | All starts are non-blocking. `secure_messaging_client` removed | Compile error (`pacs_bridge`, which used that class) | ADR-042 §3, ADR-040 §4 |
| B-24 | Callback exceptions | Caught; disconnects only that connection | Runtime error ("callback exception" error callback) | ADR-043 §4 |
| C-02 | Compat path saturation | Reject + disconnect | Runtime error | ADR-044 §2 |
| C-03 | Facade return type | `Result<shared_ptr<…>>` | Compile error (call sites receiving `shared_ptr` directly, `R4-C39`) | ADR-042 §1 |
| C-04 | Repeated `start` | Running: same target succeeds, different target returns `already_exists`. Finished client (after stop or disconnect notification): opens new connection (Revision 8) | Runtime error (when running with a different target) | ADR-042 §2 |
| C-05 | `messaging_session` deprecated; setter return type `VoidResult` | `[[deprecated]]` | Warning (`pacs_system` suppresses warnings, `R4-C45`; in that case, changelog only) | ADR-043 §3 |
| C-08 | Last release of legacy-style component inside its own callback, including mutual reap cycles between two legacy-style components held in callbacks (F3) | Diagnostics then terminate | Runtime error (process termination) | ADR-041 §3 |
| C-09 | Removal of concrete classes, Asio constructors, `network_system::initialize`, and pool managers. QUIC is pre-decision (C-24) | Not defined | Compile error | ADR-040 §4, ADR-047 |
| C-11 | Package, target, file names, and install root | New names only | Compile error (CMake configure or link stage; includes `dicom_viewer`'s `find_library`, `R4-C30`) | ADR-045 §2, §3 |
| C-12 | `namespace network_system` | Not defined | Compile error (`monitoring_system` default-OFF path) | ADR-045 §1 |
| C-13 | Consumer forward declarations preceding real headers | Ambiguous with inline namespace | Compile error | ADR-045 §1 |
| C-14 | `thread_pool_interface`, `basic_thread_pool` | Deprecated | Warning | ADR-047 §2 |
| C-17 | Previously ignored config fields | Honored or creation error | Runtime error (creation `Result`) | `REQ-API-14`, ADR-023 §2 |
| C-18 | Non-empty `cipher_list` or unknown `tls_version` string | Creation error | Runtime error (`invalid_argument`, `details` contains `invalid_policy`) | TLS Design §16 item 4, SC-39 |
| C-20 | Bare LF in HTTP/1.1 responses | Rejected | Runtime error (`malformed` in `network.http1`) | TLS Design §16 item 17, ADR-026 |
| C-21 | Sending fields with prohibited characters | Error; connection remains open | Runtime error (`invalid_argument`) | ADR-044 §1 item 8 |
| C-22 | `SSLKEYLOGFILE` set in a Release build | Refuses to create TLS context | Runtime error (`secure_transport_unavailable`, `details` contains `keylog_environment`) | ADR-027, SC-62 |
| C-23 | Timing of TLS connected notification | After handshake and verification. On failure, error + disconnected notification with no connected notification | Runtime error (on failure) | ADR-043 §1 item 7 |
| C-24 | Facades and classes for pre-decision protocols (QUIC, HTTP server, etc.) | Absent from initial release | Compile error | §4.5, ADR-025 |
| C-27 | TCP client `timeout` (default 30s) | Enforced as connection-establishment deadline for the first time | Runtime error (error notification `connect_timeout`). Connections taking >30s now fail | TLS Design §19.3 |
| C-28 | Byte accounting for send saturation | Reserved bytes including framing and TLS expansion | Runtime error (`send_queue_full` triggers earlier than raw user-byte counts) | ADR-044 §1 item 7, TLS Design §19.4 |
| C-29 | `abort()` error notification | Single `operation_cancelled` before disconnected notification (both plaintext and TLS) | New member, so not applicable to legacy code; new callers observe it in the error callback | ADR-044 §5, `REQ-TLS-44` |
| C-31 | Minimum TLS version | Compat TCP facade TLS uses `standard` (1.2+, 1.3 preferred). New API TCP TLS defaults to `messaging` (1.3). Legacy `secure_messaging_client/server` was 1.3-only and unified client was 1.2-based (`R2-C75`, suspected, static inference, unverified at runtime) | Runtime error (connecting to a 1.2-only peer with new-API defaults fails handshake with `protocol_version_mismatch` in `network.tls`). Compat path widens accepted versions, so it does not surface as failure | TLS Design §19.3, ADR-022 §3 |
| C-33 | Scope of HTTP client `timeout` (default 30s) | Applies to both connection establishment and response header receipt (SC-20, SC-83) | Runtime error (`connect_timeout` or `timeout` in `network.http1`). Legacy behavior not in investigations | TLS Design §19.3 |
| C-34 | (Verified in `PV-52`) Non-positive numeric fields whose legacy validation is unknown (HTTP client `timeout <= 0`, pool `pool_size <= 0`, pool `acquire_timeout < 0`) | Creation error `invalid_argument` (Revision 9, §10.5) | Runtime error (creation failure). Only a behavioral change if the legacy implementation accepted those values | ADR-050 §4, `REQ-SEC-12` |

### 11.2 Unobservable Changes (Highlighted Separately)

For these items, consumer code continues to execute while outcomes differ. Each consumer must audit them prior to migration (§19 Constraint 6).

| ID | Item | New Behavior | Risk | Basis |
|----|------|--------------|------|-------|
| B-2 | Overlapping writes | Serialized per connection | Low (fixes a defect). Eliminates `pacs_system`'s local copy patch | `REQ-API-15` |
| B-11 | Received chunk sizes | Not guaranteed | Consumers relying on chunk boundaries lose messages (`ASM-25`) | ADR-044 §6 |
| B-13 | Server connection count limit | Set by security design. Excess connections closed immediately on accept | No server-side callback; visible only in metrics and logs | `REQ-SEC-04` |
| B-14 | Receive queue limit | Pauses reads instead of disconnecting the session | Connections with slow callbacks slow down instead of disconnecting | ADR-006 §3 |
| B-15 | `stop` inside callback | Returns immediately | Low (eliminates deadlock) | ADR-049 §1 |
| B-16 | Sessions and callbacks after stop | Deterministic outcome | Low | ADR-003 §7 |
| B-17 | Leaks during static destruction | No leaks | May surface issues in consumers using network objects during static destruction | `REQ-RT-14` |
| B-18 | Framing comments | Documented as byte stream | None (comments only) | `REQ-API-21` |
| B-20 | Stop, queued sends, and `close_notify` | `stop()` drops queued data and does not send `close_notify`. `abort()` also does not send it. Only `close()` flushes queued data and sends `close_notify` | Peer may miss the final message, and TLS peers see truncation | ADR-044 §5, TLS Design §19.4 |
| B-21 | Setter activation timing | Callable anytime; applies to subsequent events | Low | ADR-043 §2 |
| B-23 | Internal `wait_for_stop` | Returns immediately with a warning log | Code that waits inside a callback before freeing resources will free them before stop completes | ADR-049 §2 |
| C-01 | Disconnect notification on stop | Not emitted | Consumers cleaning up solely in the disconnect notification will skip cleanup on stop (`PV-40`) | ADR-043 §6 |
| C-06 | Error categories, values, and `message()` text | Dedicated categories | Branches comparing against Asio constants take different paths (`ASM-22`, `PV-49`). Log strings change | ADR-048 §1 |
| C-07 | Thread topology in legacy style | 1~3 threads per component (1 loop, 1 pool worker lazily created on first need, 1 reaper lazily created on first need). No shared 32+ thread pool (`R1-C93`) | Thread count and scheduling change | ADR-041 §2 (Revision 3), §5 |
| C-10 | Moving to a shared runtime | Callbacks on the same runtime are serialized (N=1) | Callbacks of different components wait on each other | ADR-041 §2 |
| C-15 | Virtual functions added to interfaces | `close`, `try_wait_for_stop`, setters, etc. | Consumer derived classes with same-name/signature members may inadvertently override them (`PV-48`) | ADR-043 §3, ADR-049 §2 |
| C-25 | (Merged into B-20, Revision 2) | - | - | - |
| C-26 | TLS session resumption | Off by default | Reconnect handshake cost may increase; no functional difference | ADR-022 §5 |
| C-30 | WebSocket `ping_interval` (default 30s) | Actually sends Ping at that interval (`0` maps to named disabled with warning log and counter; negative is a creation error, §10.5) | Local code runs unchanged; observable only on the wire and by the peer | TLS Design §19.3 |
| C-32 | WebSocket server upgrade request targeting a path other than `path` (default `"/"`) | Responds 404 and closes (SC-54). Legacy behavior not in investigations | Unobservable on server side (no callback; metrics and logs only). Client sees runtime error `handshake_rejected` in `network.websocket` | TLS Design §19.3 |
| C-16 | Interaction of per-session callbacks and server callbacks | Installed per-session callback suppresses the server callback for that event kind | If this differs from 784f226, one path's handler will be skipped (`PV-48`) | ADR-043 §3 |
| C-19 | Compat `verify_certificate=false` | Maps to `insecure_no_verification` context, deprecated (moved from §11.1 in Revision 10) | Unobservable (visible in logs only: warning log and SC-74 counter per creation, no compiler warning). Consumer code sees no error or callback, and unverified TLS operates. Judgment: under the four-category definition (§11 header), "runtime error" requires a programmatically observable result, which logs are not; B-23 shares this classification | ADR-050 §2, SC-35 |
| C-35 | Reason string (`optional<string_view>`) in observer `on_disconnected` | Contains only `message()` (fixed text) of the error value; does not carry peer WebSocket Close reason text (Revision 13, ADR-050 §5) | Verification required (`PV-40`). If legacy code forwarded the peer Close reason, consumers displaying or parsing that string receive a different value while code continues to run | ADR-050 §5, ADR-012 §6 |
| C-36 | Component `stop()` called from an internal thread (inside a callback) | Initiates stop and returns success without waiting; success means "stop accepted" (Revision 15, ADR-049 §4) | Unobservable. Legacy code appears to wait for its own `run()` thread to exit (suspected deadlock, `R1-C155`(b)). Code assuming stop has completed after calling `stop()` inside a callback will free resources prematurely. No such call was found in surveyed consumers (verified in `PV-50`) | ADR-049 §4, ADR-003 §2 |

### 11.3 Rows Outside Classification (ID Preserved, Revision 8)

Retained solely to preserve Appendix B IDs. Because compatibility-path behavior does not change, this row belongs to neither §11.1 nor §11.2.

| ID | Item | New Behavior | Classification | Basis |
|----|------|--------------|----------------|-------|
| B-10 | Server listen address | Compat facade (server config has no address field, `R2-C20`): remains IPv4 all interfaces (`0.0.0.0`), not widened to dual-stack (Revision 5). New API: binds only to the specified address (fixes ignored address in `R2-C110`). Whether `::` accepts IPv4 belongs to the IO design and is not a behavioral change because it is a new API | N/A (compat path). Compat facade behavior is unchanged, so it is not an "unobservable change". Kept in §11.3 to preserve the ID (Revision 7; moved from §11.2 in Revision 8). Judgment: D10 recommendation (pending user confirmation) preserves legacy behavior, and acceptance of risk AR-04 requires user confirmation. Dual-stack would widen exposure. The ignored-address defect in `R2-C110` was in the integration-layer listener adapter (S3), so it does not affect compat-facade consumers | ADR-023 §1, `R2-C92`, `R2-C110` |

## 12. Feedback to Requirements

| No. | Target | Request | Rationale | ADR |
|-----|--------|---------|-----------|-----|
| R-01 | `REQ-API-24` | Append to "disconnected notification is last": "connections ended by component stop or execution environment destruction receive neither error nor disconnected notifications" | Decided not to emit notifications on stop (as foreshadowed in revision history) | ADR-043 §6 |
| R-02 | `REQ-RT-10` | Leave wording unchanged. The foreshadowed change from "after return" to "after stop completes" is unnecessary; revisit only if `PV-40` reverses the decision | Without stop notifications, 0 callbacks after stop holds verbatim | ADR-043 §6 |
| R-03 | `REQ-API-33` | Apply "returns an error" to the new `try_wait_for_stop`. Split `void wait_for_stop` as "returns immediately without blocking and emits a diagnostic log" | Existing `void` return type cannot be changed because consumers override it (`R4-C51`) | ADR-049 §2 |
| R-04 | `REQ-API-03` | Add `i_protocol_client` to the target list | This design also adds members (`close`, `set_writability_callback`) to `i_protocol_client` | ADR-044 |
| R-05 | Assumptions list | Add assumption: "Consumers do not release the last reference to a legacy-style component inside its own callback, and component callbacks do not hold strong references to their own component." Verification: `PV-41` | Legacy-style process-termination judgment depends on this assumption | ADR-041 §4 |
| R-06 | Assumptions list | Add assumption: "Consumers do not forward-declare `kcenon::network` types ahead of the real headers." Verification: `PV-45`. R4 §2.7 table has a contrary note (`database_server`, no claim ID) | Inline namespace decision depends on this | ADR-045 §1 |
| R-07 | Assumptions list | Update `ASM-33` from "four new constants" to "five new constants (`send_queue_full`, `wait_in_callback_context`, `execution_environment_shut_down`, `operation_not_supported`, `secure_transport_unavailable`)" (Revision 2). Initial proposal had four | Only way to satisfy `REQ-API-13`. Three runtime-environment TLS context creation failures despite valid config (keylog environment, OpenSSL version mismatch, OpenSSL internal RNG initialization failure; TLS Design §19.5 item 4, Revision 3) are not covered by existing constants. Cannot ship initial release without acceptance | ADR-048 §2 |
| R-08 | `ASM-23` verification task | Add check for `-Werror` / `/WX` in build configs | Determines whether `[[nodiscard]]` can be placed on compatibility interfaces | ADR-044 §3 |
| R-09 | `REQ-API-32` | Note that legacy-style creation (facades without runtime) has no handler slot; the mechanism is provided by the runtime style | Avoids adding parameters to legacy signatures | ADR-043 §4 |
| R-10 | `REQ-API-36` | Add to "unsupported usage": "releasing the last reference to a legacy-style component inside its own callback (diagnostics then terminate)" and "reap cycle between legacy-style components (F3, diagnostics then terminate)" | New F1 path distinct from direct execution environment destruction | ADR-041 §3, ADR-049 §3 |
| R-11 | `REQ-MIG-01` | Clarify that the coexistence unit is the target. Including both modules in a single translation unit is out of scope and surfaces as a compile error | Preserving include spelling makes single-TU mixing impossible | ADR-045 §1 |
| R-12 | Appendix B | Add C-01 ~ C-17 and add a "How Observed" column to every row (§11) | `REQ-MIG-07` | §11 |
| R-13 | `REQ-API-14` | Split "creation or start fails" error codes into `operation_not_supported` (unsupported value) and `invalid_argument` (out of range or contradictory) | Lets consumers distinguish the two cases | ADR-048 §2 |

## 13. Feedback to Core Design

| No. | Target | Request | Rationale | ADR |
|-----|--------|---------|-----------|-----|
| K-01 | ADR-009 §3 | Add a "reap list" to the execution environment. When the last handle of another execution environment is released on this environment's thread, enqueue that environment and let a pool worker destroy it. On this environment's destruction, drain any remaining list entries on an external thread | Narrows legacy-style F1 to self-thread release without global state or `detach` | ADR-041 §3 |
| K-02 | ADR-003 §1 | Have the thread-local marker record which execution environment the thread belongs to | Needed for K-01 branching | ADR-041 §3 |
| K-03 | ADR-009 §3-6, `REQ-RT-23` | Clarify the scope of "internal thread". ADR-003 §1 says "any runtime", whereas `REQ-RT-23` says "that execution environment's pool worker". This design relies on reading "destroying on another execution environment's pool worker is permitted" | If the two definitions diverge, K-01 becomes a forbidden path | ADR-041 Consequence 2 |
| K-04 | ADR-009, `runtime-architecture.md` §4.1 | Allow pool worker count of 1 and lazy pool creation (on first DNS resolution or offloading) | Allows a legacy-style server to run with 1 thread | ADR-041 §2 |
| K-05 | ADR-009 §3-3, §3-4 | Execution environment destruction does not join a user-supplied `IExecutor`. Ensure wrapper tasks running on that executor after destruction check only a safe link rather than freed memory. Note that §3-4 ("pool is joined in 3-4") applies only to the internal pool | Library must not shut down a user-owned executor | ADR-047 §2 |
| K-06 | ADR-003 §6 | Allow `abort()` to accept a reason (error value) and pass it to the error callback | Compat-path saturation disconnect invokes the error callback with `send_queue_full` | ADR-044 §2 |
| K-07 | ADR-003 §4-7 | Decided not to emit disconnect notifications on stop. The deferred-notification path for caller-driven mode is not needed | Communicates the API decision outcome | ADR-043 §6 |
| K-08 | ADR-003 §2 table | Split `wait_for_stop()` row into "returns immediately without blocking (return type `void`)" and `try_wait_for_stop()` row into "context error" | Preserves `void` return type | ADR-049 §2 |
| K-09 | Runtime entry point for `REQ-IO-27` | Have adoption accept initial callbacks and issue the first read only after registration | Prevents event loss between return and setter calls | ADR-047 §1 |
| K-10 | `runtime-architecture.md` §9.2, §15.2 item 16 | Add "close-wait timeout" and "not supported" to the error kind list. The close-wait deadline itself is already in `REQ-TMR-06` (2026-12-06 revision, ADR-007 Revision 3 §8); only the list needs syncing | Used when `close()` aborts on close-wait deadline and by default setter implementations | ADR-044 §5, ADR-048 |
| K-11 | ADR-009 §3-9 | Note that releasing a legacy-style component on the driving thread of a caller-driven runtime has nowhere to delegate and results in F1 | Caller-driven mode has no execution environment | ADR-041 §3 |
| K-12 | ADR-009 §3-10, metrics | Add a counter for legacy-style releases routed through the reap path (legacy-style components dropped on another execution environment's thread; name chosen by Core Design). Added in Revision 8; pending Core Design ruling | Because F1 terminates immediately, it cannot be observed in advance in production. The reap path is the permitted form of the same ownership pattern, making its count a leading indicator of F1-prone code (Second Audit V2-D-02) | ADR-041 Consequence 2 (5) |

- Rulings (Core Design Revision 4, `runtime-architecture.md` §14.4 and §15.2): all of K-01~K-11 were accepted, four with modifications. K-12 was added in Revision 8 and is pending ruling. Impacts on this document:
  - K-01: the reap list is drained by a dedicated per-environment reaper thread (created lazily on first need) rather than a pool worker. Reap cycles are detected and terminate the process (F3). ADR-041 §3, §5.
  - K-03: an execution environment may be destroyed only on a user thread (ADR-003 §1 Ruling (B)). This document's earlier reading ("destroying on another environment's pool worker is permitted") does not hold; legacy-style releases use Ruling (C)'s reap path instead.
  - K-04: pool worker count of 1 and lazy creation were accepted (ADR-009 §3-11). A legacy-style component uses 1~3 threads.
  - Notifications on stop (ADR-043 §6): the core implements only the no-notification path. If `PV-40` reverses this, core changes will be required.

## 14. Alignment with TLS & Protocols Design

This section does not make final decisions on TLS/protocol internals; it states only constraints and recommendations from the API design. T-01~T-12 were ruled on by the TLS design in §19 (Revision 2), closing the round-trip between the two designs. Rulings and their incorporation here are in §14.0; the table below is preserved as the pre-ruling position.

| No. | Topic | Constraint (from this design) | Recommendation |
|-----|-------|-------------------------------|----------------|
| T-01 | Plaintext default | `use_ssl=false` on compat facades (both config-only and `runtime&` overloads) must remain plaintext; consumers pass that value (`R4-C71`) | Per ADR-022 §8: new API requires `transport_security` with no default argument; compat facades keep existing fields |
| T-02 | Name of API disabling verification | Compat config `verify_cert=false` is a field value, so `[[deprecated]]` cannot be attached to it; warnings can only be logged at creation time | Use ADR-022's name (`insecure_no_verification` context) containing "insecure". Map compat `false` to that context and emit a warning log and counter on each creation |
| T-03 | TLS selection in facades | ADR-046 §2 isolates OpenSSL in `kcenon::network_tls`. Facades in the core target cannot call TLS. Global registration (injecting TLS via static initialization) is forbidden by `REQ-TST-07` | Place facades in the TLS target or have a facade target optionally link the TLS target. In a non-TLS build, `use_ssl=true` returns `operation_not_supported` at creation. Do not reuse `-6` (ADR-048 §2) |
| T-04 | `secure_session` name | Requires the same rule as `REQ-API-06`: if kept, it must be the dynamic type of TLS server sessions. `pacs_system` uses it in a `variant` and alias (`R4-C80`, `R4-C47`) | Keep as S2 if TLS server facade is provided; otherwise do not define it (`pacs_system` observes a compile error) |
| T-05 | TLS error values | Switched to per-layer categories (ADR-048 Revision 1, aligning with Core Design Revision 3 and TLS Design §4.6). Remaining: (1) runtime category name `network.runtime` (provisional); (2) mapping each category value to common condition `error_kind`; (3) whether handshake timeout arrives as a runtime value or TLS value; (4) synchronous `Result` code for keylog environment, OpenSSL version mismatch, and crypto RNG failure | API position: (1)~(3) follow TLS design; recommend (3) arrive as a single TLS value so consumers see one value on TLS connections; recommend (4) add a fifth constant `secure_transport_unavailable` to R-07. TLS design position (§16 item 16): API design maps category values to `Result`, leaving only whether to request constant (4) |
| T-06 | Socket adoption and TLS | `adopt_stream_socket` creates plaintext sessions only (ADR-047 §1) | Decide whether to allow creating TLS server sessions over adopted sockets; if so, accept `transport_security` in the same function |
| T-07 | `close()` and `close_notify` | Aligned (TLS Design §16 item 9). `close()` sends `close_notify` and distinguishes termination outcomes (clean, truncated, incomplete, timeout). `stop()` does not send it. Fast close is opt-in only (`REQ-TLS-13`) | Reflected in ADR-043 §6, ADR-048 §4, and §11.2 C-25. Public name for fast close is `abort()` (ADR-043 §3); will align if TLS design prefers another name |
| T-08 | Bind address | Empty address in compat facades means all interfaces (ADR-023 §1). The `runtime&` overload takes the same config struct and follows the same rule | Require explicit address only in the new API. Compat path logs the actual bound address at INFO level |
| T-09 | Limits struct and compat fields | Compat config fields must keep their names and types (`REQ-API-02`). Unmappable fields produce a creation error (C-17) | Add three columns to ADR-023 §2's mapping table: "compat field → limits struct member → error code if unmappable" |
| T-10 | Send reservation and compat saturation policy | Compat path's "reject + disconnect" operates atop ADR-006 §1-1's reservation check. TLS design places `K_max` in `connection_limits` with default "auto", no `unlimited`, and error below the formula minimum (§16 item 7) | Disconnect applies only to top-level `send` rejections and is distinct from `control_output_limit` disconnects. Core Design §9.2 keeps connections open on saturation; compat default "disconnect" is a public-API-layer policy while the runtime stays open (§13 K-06). Prohibited-character send errors never disconnect on any path (ADR-044 §1 item 8) |
| T-11 | Excluded / pre-decision protocols | Omitted from initial release (ADR-025). Per-consumer handling recorded in §4.5 | Confirmed consumers of QUIC-enabled deployments or HTTP server may remain on the legacy module until rulings close, coupling legacy repo archival (`REQ-MIG-17`) to those rulings. Please add this as a trigger for J-1 and J-3 in the TLS design |
| T-12 | Security-prefixed aliases | Do not define `secure_ws_client` etc. as plaintext aliases (`R2-C109`) | Include negative `static_assert` checks from ADR-022 §8 in public header tests |
| T-13 | `secure_messaging_client(id, verify_cert)` | This design does not define concrete classes (ADR-040 §4, S3). Used by `pacs_bridge` (`R4-C74`). In the baseline, this class lived in `src/internal/` (`R4-C37`) | API position: omit class and migrate via guide; consumer sees compile error. TLS design position (§16 item 3): "map this constructor to the disable-verification function with deprecation and warning" — reads as keeping the constructor. Keeping it adds another S1 exception and introduces the same concrete-class exposure issue (ADR-043 §4) for TLS clients. Left open |
| T-14 | Control annotations on config fields | ADR-050 §1: `/// control: SC-nn` or `none` on every public config field | TLS policy structs (ADR-022) use the same format. If TLS design uses another format (e.g., policy-compiler mapping table column), the CI cross-check job must parse both |
| T-15 | Synchronous adapters | Not provided by this design (ADR-042 §3). TLS design §16 item 11 conditions (external threads only, heap-allocated state) apply if added later | Aligned. Follow those conditions if ever introduced |
| T-16 | Warning rate and counters | Saturation warning rate aligned to SC-70 (1/sec per connection, provisional) (ADR-044 Revision 1). Unverified-context warning fires once per creation | Request to Security Plan: populate the "Config Field" column of the SC table in `struct.field` format (ADR-050 Consequence 2) |
| T-17 | Session resumption, 0-RTT, key logging | No 0-RTT in public API. Key-logging callback is absent from Release public headers (TLS Design §16 items 12, 15) | Aligned. Setting keylog env in Release fails TLS context creation, including compat facade `use_ssl=true` (C-22). `Result` code is `secure_transport_unavailable` (§16.2) |

### 14.0 Rulings and Incorporation (Revision 2)

| No. | TLS Design Ruling (§19.1) | Incorporation in This Design |
|-----|---------------------------|------------------------------|
| T-01, T-02, T-08 | Accepted | No changes needed |
| T-03 | Accepted with modification: move `tcp_facade` to `kcenon::network_facade`; TLS support as package build option | Accepted. Updated ADR-046 §2 target table |
| T-04 | Accepted: `secure_session` is S2 | §4.3 |
| T-05 | Final (fixed by team lead): per-layer categories + `error_kind`. Category names `network.runtime`, `network.tls`, `network.http1`, `network.websocket` (provisional, frozen at initial release). New constant `secure_transport_unavailable` (targets: keylog environment, OpenSSL version mismatch, OpenSSL internal RNG initialization failure; aligned in Revision 3 with TLS design's RNG source move). Core `crypto_random` (OS source) failure is `internal_error` (`details`: `crypto_random_failed`). Zero trust anchors is `invalid_argument`. Handshake timeout and TLS close-wait expiry use `network.tls` values | §16, ADR-048, R-07. `error_kind` mapping table is in TLS Design §19.5 item 2 |
| T-06 | Accepted with modification: `transport_security` required for adoption | Accepted. ADR-047 §1 |
| T-07 | Final (fixed by team lead): `abort()` emits one `operation_cancelled` error notification before disconnected notification for both plaintext and TLS (this design's proposal). TLS design and Core Design align | ADR-044 §5, C-29 |
| T-09 | Accepted. Four-column mapping table (TLS Design §19.3) | Used as the control-annotation mapping table in §10.4. Two behavioral changes added (C-27, C-30) |
| T-10 | Accepted. No `close_notify` on saturation disconnect | ADR-044 §5, C-28 |
| T-11 | Final: omitted from initial release (compile error if called). TLS design updated | §4.5. Closed |
| T-12 | Accepted: security aliases are S3 | §4.3 |
| T-13 | Final: omitted (removed). Migration guide directs to `insecure_no_verification` | §4.3, ADR-050 §2. Closed |
| T-14~T-17 | Not addressed in §19 | Closed via this design's handling |
| Meaning of "deprecation warning" | Runtime warning log + counter + `/// deprecated:` comment (TLS Design §19.8) | Aligned (ADR-050 §2). Wording updates for Security Plan §3.2 and AR-05 requested by TLS Design §19.6 item 11 |

#### 14.0.1 Plaintext `abort()` Error Notification (Closed)

- The team lead fixed this to this design's proposal (error notification for both plaintext and TLS). TLS Design §19.4 initially proposed emitting it only on TLS connections. No discrepancy remains.

### 14.1 D10: Plaintext Default and All-Interface Bind on Compatibility Facades

Scope document D10 (recommendation, pending user confirmation) and risks AR-02 and AR-04 address this issue. Acceptance of both risks requires user confirmation (Second Audit Ruling J1). This design can follow either direction; consumer changes required in each case are below.

| Option | Plaintext Default (`use_ssl` defaults to `false`) | Bind Default (empty address = all interfaces) |
|--------|---------------------------------------------------|-----------------------------------------------|
| Keep (D10 recommendation) | No consumer changes. Risk is AR-02 (acceptance requires user confirmation). `REQ-SEC-02` satisfied in new API only | No consumer changes. Logs actual address on start (SC-51). Risk is AR-04 (acceptance requires user confirmation). `REQ-SEC-03` satisfied in new API only |
| Change (make required argument) | Every plaintext compat creation call must specify plaintext explicitly. Because aggregate initialization prevents dropping a field default cleanly, there are two options: (1) change field to `std::optional<bool>` and error if unset (compiles, observed as runtime error); (2) change field to a non-default-constructible type (observed as compile error). Both violate `REQ-API-02` (preserve name and type) | Every server compat call must pass an address. If the server config already has an address field, make empty a creation error (runtime error). Affected calls: `tcp_facade::create_server` in `pacs_system`, `database_server`, `common_game_server` (R4 usage table row 1, `R4-C32`), and UDP/WebSocket servers in `common_game_server` (usage table row 8) |
| Change (flip default to safe) | Default to TLS: plaintext consumers must explicitly set `use_ssl=false`. Unupdated calls fail at creation due to missing certificates (runtime error). Preserves `REQ-API-02` (same name and type, default changed). Recorded in behavioral change catalog | Default to loopback (Security Plan §9 U-7 (b)): externally reachable servers must specify an address explicitly. Unupdated calls silently refuse external connections while local code runs unchanged — closer to unobservable (§11.2), with the startup log as the only clue |

- Judgment: flipping only the bind default creates a silent failure on the server side. If changed, a transition release that logs a warning for empty addresses must ship first (§19 Constraint 12).
- This decision belongs to the user (D10) and is not yet finalized. This design does not alter the decision.

### 14.2 Cross-Check with Security Plan §3.2 and AR-02, AR-04, AR-05

| Security Plan | This Design | Match |
|---------------|-------------|-------|
| Plaintext: `use_ssl=false` is plaintext (default), AR-02 | Same (T-01, §14.1 Keep row) | Match |
| `use_ssl=true` returns creation error if TLS unavailable (SC-37) | Same. Creation error in non-TLS builds or Release keylog environment (T-03, C-22) | Match. Error codes per T-05 |
| Bind: empty address = all interfaces, log actual address (AR-04, SC-51) | Same. `bound_endpoint()` query is also exposed on the compat path (ADR-050 §3) | Match. Query coverage is broader than Security Plan (available to compat consumers too) |
| Disable verification: map `verify_cert=false` to named factory with deprecation warning (AR-05, SC-35, SC-74) | Compat field `verify_certificate=false` maps internally to `insecure_no_verification`. Warning via runtime log, counter, and `/// deprecated:` comment (ADR-050 §2) | Match. TLS Design §19.8 defines "deprecation warning" with this exact meaning |
| Named factory for disabling verification exists (AR-05, `R4-C74`) | `secure_messaging_client(id, verify_cert)` class is not defined (T-13, ruled removed) | Match. AR-05 rationale text updates to "compat field `verify_certificate` and migration-guide target `insecure_no_verification`" (TLS Design §19.6 item 11, Security Plan task) |
| Server verification enabled (behavioral change, `ASM-53`) | §11.1 B-6, B-7 | Match |
| SC-70 warning rate (1/sec) | Aligned in ADR-044 Revision 1 | Match |
| SC-74 counters (unverified context count, keylog-env rejections) | ADR-050 §2, C-22 | Match |

## 15. Blocking Rules Table

Published in public documentation (`REQ-API-35`). Source is ADR-003 §2; compatibility rows are from ADR-049 §1.

| Call | External Thread | Internal Thread |
|------|-----------------|-----------------|
| Component `stop()` | Blocks until stop completes | Initiates stop and returns immediately |
| Last release of component handle (runtime style) | Same as `stop()` | Initiates stop and returns immediately |
| Last release of component handle (legacy style) | User thread: blocks until stop and dedicated execution environment join complete. Pool worker / reaper thread of another execution environment: delegates destruction and returns immediately | Thread of another execution environment: delegates destruction and returns immediately. Own thread: diagnostics then terminate (F1). Reap cycle: diagnostics then terminate (F3) |
| `wait_for_stop()` | Blocks until stop completes | Returns immediately with warning log |
| `try_wait_for_stop()` | Blocks until stop completes, returns success | Immediately returns `wait_in_callback_context` error |
| Runtime `stop()` and last release | Blocks until all loop functions return | Initiates stop and returns immediately |
| Execution environment destruction | User thread: stops attached runtimes and blocks until all threads join. Pool worker / reaper thread / offloading task: forbidden (F1, Core Design Revision 4) | Forbidden. Diagnostics then terminate (F1) |
| Session `close()`, `abort()`, client `close()` | Non-blocking | Non-blocking |
| `send()`, `send_packet()` | Non-blocking; error on saturation | Non-blocking |
| `start()`, facade `create_*`, `adopt_stream_socket` | Non-blocking | Non-blocking |
| Callback setters, `set_observer` | Non-blocking | Non-blocking |
| Query methods (`is_running`, `is_connected`, `id`, `connection_count`, address) | Non-blocking | Non-blocking |

## 16. Error Value Mapping Tables

### 16.1 Callback `std::error_code`

- One category per layer (ADR-048 §1): `network.runtime` (runtime, this table), `network.tls`, `network.http1`, `network.websocket`. Category names were fixed by the team lead (provisional until frozen at initial release). Each category is defined in its layer's target. Value names come from TLS Design §4.6 and §8.5. Every value in every category maps to one of the common `error_kind` conditions (`timeout`, `peer_closed_abnormally`, `security_failure`, `protocol_violation`, `resource_limit`, `local_misuse`, plus `connect_failed`, `cancelled`, `internal_error` added in Revision 8; names provisional) (ADR-048 Revision 4). Category enums contain only values deliverable via error notifications; synchronous-only names appear in `details` per §16.2 (ADR-048 §1-1). Layer category mappings are in TLS Design §19.5 item 2.

Runtime category:

| Runtime Error Kind (§15.2 item 16) | `errc` Name (Provisional) | `std::errc` Condition | `error_kind` |
|------------------------------------|---------------------------|-----------------------|--------------|
| Connection refused | `connection_refused` | `connection_refused` | `connect_failed` |
| Resolution failure: host not found | `host_not_found` | None | `connect_failed` |
| Resolution failure: temporary failure | `host_lookup_temporary_failure` | `resource_unavailable_try_again` | `connect_failed` |
| Connect timeout | `connect_timeout` | `timed_out` | `timeout` |
| Read idle timeout | `read_idle_timeout` | `timed_out` | `timeout` |
| Write stall timeout | `write_stall_timeout` | `timed_out` | `timeout` |
| Overall idle timeout | `idle_timeout` | `timed_out` | `timeout` |
| Close-wait timeout (`REQ-TMR-06`, K-10). Plaintext connections only | `close_timeout` | `timed_out` | `timeout` |
| Connection reset | `connection_reset` | `connection_reset` | `peer_closed_abnormally` |
| Connection closed (error termination) | `connection_closed` | `not_connected` | `peer_closed_abnormally` |
| Send queue full (compat-path disconnect reason) | `send_queue_full` | `no_buffer_space` | `resource_limit` |
| Cancelled | `operation_cancelled` | `operation_canceled` | `cancelled` |
| Callback exception | `callback_exception` | None | `local_misuse` |
| Resource exhausted | `resource_exhausted` | None | `resource_limit` |
| Adopted connection exceeds adoption group connection limit (ADR-047 §1, Revision 4). Server accept-time drops have no callback (B-13) | `connection_limit_exceeded` | None | `resource_limit` |
| Execution environment shut down | `execution_environment_shut_down` | None | `cancelled` |
| Not supported | `operation_not_supported` | `operation_not_supported` | `local_misuse` |
| Control output limit exceeded (ADR-006 §1-1) | `control_output_limit` | None | `resource_limit` |

- Values with `std::errc` condition "None" return a condition in their own category.
- The `error_kind` column is a design judgment (Revision 8): `connect_failed` covers inability to establish a connection; `cancelled` covers operations terminated by the app (`abort()`) or execution environment; `local_misuse` covers application-side usage errors (callback exceptions, unsupported usage). Connection closed (error termination) is classified as abnormal peer closure.
- Among `std::errc` mappings, `send_queue_full` → `no_buffer_space` and `connection_closed` → `not_connected` are judgments (closest semantic match). The test plan pins the mapping table itself.
- Context errors occur only on synchronous returns (`try_wait_for_stop`) and therefore do not appear in this table.
- Handshake deadlines and TLS close-wait expiry are reported by the transform layer: `handshake_timeout` and `shutdown_timeout` in `network.tls` (TLS Design §19.5 item 3). Thus `handshake_timeout` is absent from the runtime category (removed in Revision 2). WebSocket upgrade response timeout is `timeout` in `network.websocket`. Control output limit exceeded and cancellation (`abort()`) remain runtime values (`control_output_limit`, `operation_cancelled`) even on TLS connections.
- Termination outcome distinction: clean close emits only the disconnected notification with no error notification. Truncation (`truncated`), incomplete shutdown (`shutdown_incomplete`), and close-wait timeout (`shutdown_timeout`) (all in `network.tls`) emit one error notification followed by the disconnected notification (ADR-048 §4, TLS Design §19.4).

Other categories (value meanings in TLS Design §4.6 and §8.5; `error_kind` mappings in TLS Design §19.5 item 2):

| Category | Error Callback Values | `error_kind` |
|----------|-----------------------|--------------|
| `network.tls` | `certificate_verify_failed`, `hostname_mismatch`, `peer_certificate_missing`, `protocol_version_mismatch`, `handshake_failed` | `security_failure` |
| `network.tls` | `handshake_timeout`, `shutdown_timeout` | `timeout` |
| `network.tls` | `truncated`, `shutdown_incomplete`, `fatal_alert_received` | `peer_closed_abnormally` |
| `network.http1` | `malformed`, `unexpected_status` | `protocol_violation` |
| `network.http1` | `limit_exceeded` | `resource_limit` |
| `network.http1` | `timeout` | `timeout` |
| `network.http1` | `connection_closed_mid_message` | `peer_closed_abnormally` |
| `network.websocket` | `handshake_rejected` | `security_failure` |
| `network.websocket` | `malformed`, `protocol_violation`, `invalid_utf8` | `protocol_violation` |
| `network.websocket` | `limit_exceeded` | `resource_limit` |
| `network.websocket` | `timeout` | `timeout` |
| `network.websocket` | `closed_by_peer` (non-1000 Close code; numeric code logged) | `peer_closed_abnormally` |
| `network.websocket` | `crypto_random_failed` (adapter failed to generate masking key for internally generated control frame; one error notification then disconnected notification, ADR-048 §1-1 item 4, Revision 8) | `internal_error` |

- Synchronous-only names (`invalid_policy`, `invalid_field`, `no_trust_anchors`, `keylog_environment`, `library_version_mismatch`, OpenSSL internal RNG init failure, and synchronous-path `crypto_random_failed`) are not category values. They are returned via `Result` with the name in `details` (§16.2, ADR-048 §1-1 item 2, Revision 8) and therefore have no `error_kind` mapping. The `local_misuse` mappings previously listed for `invalid_policy` and `invalid_field` through Revision 7 were withdrawn. `network.tls` has no `crypto_random_failed` value.
- Fine-grained details (limit kind, TLS alert code, verification result code) are recorded in logs and metrics rather than enum values (TLS Design §19.5).

### 16.2 `Result` Codes (Synchronous Calls Only)

| Situation | Constant | Status |
|-----------|----------|--------|
| Send saturation | `send_queue_full` | Newly requested (R-07) |
| `try_wait_for_stop` on internal thread; TCP pool `acquire` inside callback (§4.2, Revision 8) | `wait_in_callback_context` | Newly requested |
| Creation or `start` after execution environment shutdown | `execution_environment_shut_down` | Newly requested |
| Unsupported operation/value, default setter implementation, rejected adoption, or valid policy value unsupported by this transport (ADR-048 §1-1 item 5, Revision 8). Invalid values themselves use `invalid_argument` | `operation_not_supported` | Newly requested |
| `send` on closed connection | `connection_closed` -603 | Existing |
| `start` on already-running server | `server_already_running` -661 | Existing |
| Bind failure | `bind_failed` -662 | Existing |
| Message larger than protocol limit | `message_too_large` -642 | Existing |
| Config value out of range or contradictory | `invalid_argument` -1 | Existing |
| Thread or memory allocation failure | `out_of_memory` -8 | Existing |
| Repeated `start` to a different target | `already_exists` -7 | Existing |
| Internal invariant violation | `internal_error` -99 | Existing |
| TLS config error (`invalid_policy`: non-empty `cipher_list`, unknown `tls_version`, contradictory config; missing/malformed cert or key file, key mismatch, zero trust anchors `no_trust_anchors`) | `invalid_argument` -1 (layer value name in `details`) | Existing |
| Sending field with prohibited characters | `invalid_argument` -1 | Existing |
| Keylog environment, OpenSSL version mismatch, OpenSSL internal RNG initialization failure (cannot create TLS context) | `secure_transport_unavailable` (layer value name in `details`) | Newly requested (R-07, Revision 2; targets updated in Revision 3) |
| Core `crypto_random` (OS source) failure on synchronous path (before connection start, during `send`, including masking keys for plaintext `ws://` sends). Async path uses `network.websocket` value in §16.1 | `internal_error` -99 (`crypto_random_failed` in `details`) | Existing (Revision 3; paths split in Revision 8) |
| `use_ssl=true` in a package built without TLS support (returns before resolution or socket creation) | `operation_not_supported` | Newly requested |
| Querying bound endpoint before start or after stop | `server_not_started` -660 | Existing |
| TCP connection pool `acquire` fails to obtain a connection within `acquire_timeout` (§4.2). Legacy value not in investigations | `timeout` -4 | Existing (Revision 6) |

Numeric values for existing constants are grounded in `R3-C84` and `R3-C85`. Numeric values for new constants are assigned by the `common_system` maintainer.

## 17. Unsupported Usage

This is the "Unsupported Usage" section of the public documentation (`REQ-API-36`, `REQ-IO-29`). Decision: ADR-049 §3.

| Usage | Detection | Outcome |
|-------|-----------|---------|
| Destroying an execution environment on a non-user thread (internal thread, or any execution environment's pool worker, reaper thread, or offloading task) | Detected | Diagnostics then `std::terminate` (F1) |
| Releasing the last reference to a legacy-style component inside its own callback (including self-cycles) | Detected | Diagnostics then `std::terminate` |
| Two legacy-style components holding each other's handles in callbacks, forming a reap cycle | Detected | Diagnostics then `std::terminate` (F3) |
| Releasing the last reference to a legacy-style component on the driving thread of a caller-driven runtime | Detected | Diagnostics then `std::terminate` |
| Placing an execution environment or runtime in a static-storage-duration object | Undetected | Undefined behavior |
| Using a parent's runtime objects in a `fork` child | Undetected | Undefined behavior |
| Using a received `span` after the callback returns | Undetected | Undefined behavior |
| Mixing legacy-module and new-module headers in a single translation unit | Detected (compile time) | Build failure |

Discouraged usage: blocking for long periods inside callbacks (stalls the same loop); waiting synchronously for connection completion inside a callback (may never complete).

## 18. Pre-Verification Catalog (PV-40 ~ PV-52)

Full "Build/Find, Observe, Decision-Changing Outcome" specifications live in the corresponding ADRs.

| PV | What | Observe | Decision-Changing Outcome | ADR |
|----|------|---------|---------------------------|-----|
| PV-40 | 784f226 stop-path code and tests; consumer disconnect callback bodies. (Revision 13) Legacy values and consumer usage of observer `on_disconnected` reason string | Disconnect callback call count on stop; cleanup done exclusively in disconnect callbacks; whether peer Close reason appeared in the reason string and whether consumers use it outside logs | If legacy emitted notifications and consumers rely solely on them, switch to emitting notifications. If legacy forwarded Close reason and consumers use it, forward sanitized Close reason via text-field escaping (C-35) | 043, 050 |
| PV-41 | Consumer component release inside callbacks, self-cycles, mutual callback handle cycles between two legacy-style components (F3). Per-component execution environment prototype | Presence of such patterns (F3 cycles alter D11 recommendation, pending user confirmation). Thread count and resolution latency for 1, 8, and 64 components | If present, revisit process-termination judgment. If thread count exceeds legacy, evaluate 0 pool workers | 041 |
| PV-42 | Consumer usage corpus. Compile against both return-type options | Number of lines to modify; headers required by the corpus | If a majority of pinned SHAs use direct `shared_ptr` return and edits drop by more than half, revisit return type | 040, 042 |
| PV-43 | 784f226 repeated `start` paths and tests; auto-start at pinned SHAs. Revision 8: `start` after disconnect notification without `stop` (same target, from another thread and inside disconnect notification) | Return value, auto-start behavior, whether restarting a finished client establishes a new connection | If running-state repeat behavior differs, align to that behavior. Finished-client rule (new connection) stays regardless of 784f226. If missed connect notifications occur, revisit re-delivery | 042 |
| PV-44 | Consumer handling of `send` return values and `-Werror` usage | Counts of ignored/retried/disconnected calls; builds treating warnings as errors | If retries dominate, change compat default to "reject only". If `-Werror` is absent, revisit `[[nodiscard]]` | 044 |
| PV-45 | Forward declarations, legacy version macros, and cross-consumer network type boundaries (including whether other repos include `pacs_system` public header `dicom_session.h` aliases and `variant`, `R4-C47`, `R4-C80`). Coexistence prototype | Link tests, mixed includes, same-prefix installation | If unfixable forward declarations exist, revisit inline namespace | 045 |
| PV-46 | Triplets, link modes, `dlopen`, and rationale for `/WHOLEARCHIVE` | Whether shared libraries are used | If shared is unused, ship static only. If `dlopen` is unused, revisit `-z,nodlopen` | 046 |
| PV-47 | Deployment of `pacs_bridge` Asio path, extracting native handles from Asio, `file_trans_system` public headers | Usage and per-platform feasibility | Narrow migration-guide paths. If unexposed, move `thread_pool_interface` to S3 | 047 |
| PV-48 | 784f226 `messaging_session` setter signatures, observer precedence rules, session vs. server callback relationship. `pacs_system` path prototype. Name collisions in consumer derived classes | Signatures, `REQ-API-25` pass/fail, colliding member names | If return-type-only adjustment is insufficient, redefine setter rules. If cast path fails, remove the name | 043 |
| PV-49 | Consumer error-value comparisons (`ASM-22`) | Comparisons against Asio constants or numeric codes | If present, add migration-guide entries and reclassify C-06 | 048 |
| PV-50 | Whether `wait_for_stop` is pure virtual; consumer overrides and in-callback calls. Code calling `stop()` in a callback and assuming stop has completed afterward (Revision 15) | Presence of overrides; calling contexts | If no overrides exist, revisit changing return type to `VoidResult`. If post-`stop()` completion assumptions exist, update C-36 impact and migration guide | 049 |
| PV-51 | Whether legacy `http_client::get/post` etc. blocked and consumer expectations (`file_trans_system` `cloud_http_client`, `monitoring_system` `http_transport`) | Static reading of 784f226 `src/internal/http/http_client` and consumer call contexts | If blocking-dependent calls occur inside callbacks, update migration guide (move to user thread) | §4.6 |
| PV-52 | Legacy handling of `0` in numeric fields (HTTP `timeout`, `pool_size` = 0, `acquire_timeout` < 0). Assumption `ASM-35` (Revision 11) | Static reading and execution of 784f226 `http_client` and `connection_pool` validation code; consumer config values | If legacy `0` meant disabled/unlimited, change that row in §10.5 and ADR-050 §4 to named disabled and remove from C-34. If already rejected, remove from C-34 | 050 |

Pre-verifications tied to hard-to-reverse decisions ("Yes" in §3.1) — `PV-41`, `PV-42`, `PV-45`, `PV-46`, `PV-48`, `PV-49`, `PV-50` — must complete before freezing the public API. ADR-047 also depends on Core Design's `PV-07` (Windows IOCP handles).

## 19. Constraints for the Migration Plan (Detailed Plan)

Schedules and ordering are not fixed here; only non-negotiable constraints are listed.

1. The initial release of the new module ships only after a `common_system` release containing the five new error constants (R-07) (ADR-048 §2). Equivalent to Constraint 13 (Revision 5).
2. All hard-to-reverse PVs in §18 must finish before freezing the public API (initial release tag).
3. Each target uses either the legacy module or the new module exclusively. Two consumers sharing network types across a public boundary must migrate together in the same release (ADR-045 Consequence 4, `PV-45`).
4. During the transition period, the legacy repository's default branch accepts only security fixes and build fixes. No bridge to the new module is added to the legacy repository (ADR-045 §5, `REQ-MIG-12`).
5. Deprecated names (`messaging_session`, `secure_session`, `thread_pool_interface`, `basic_thread_pool`, TCP connection pool factory and config (§4.2)) remain for at least one minor release after deprecation and are removed only when migration records confirm that their consumers (`pacs_system` for `messaging_session` and `secure_session`, `R4-C80`; `file_trans_system`) have migrated (`REQ-MIG-11`, `REQ-MIG-17`).
6. Before migrating any consumer, audit every "unobservable" item in §11.2 against that consumer's code and record the results — especially C-01 (no disconnect notification on stop), B-20 (`stop` drops queued sends), B-11 (chunk sizes), and C-06 (error comparisons).
7. `pacs_system` is managed as SOUP (`R4-C104`). The change package delivered to it consists of all of §11 plus the known-defects list (`REQ-MIG-07`, `REQ-MIG-08`).
8. `dicom_viewer` depends on the library filename built by `pacs_system` (`R4-C30`). Update its filename reference after `pacs_system` migrates (C-11).
9. Every consumer requires updates to its CMake find/link lines (C-11). Include per-consumer snippets in the migration guide.
10. For consumers continuing to use legacy-style facades, verify thread counts (C-07) via load testing at migration time.
11. Consumers of pre-decision protocols (QUIC, HTTP server, compression) may remain on the legacy module until those rulings (ADR-025 J-1, J-3) close. Legacy repository archival (`REQ-MIG-17`) occurs only after those rulings (§4.5).
12. If D10 flips the bind default to loopback (§14.1), ship a preceding release that logs a warning for empty addresses to prevent silent failures.
13. Do not ship the initial release before a `common_system` release containing the five new common constants (R-07) is available (ADR-048 §2).

## 20. Requirement Traceability Table

| Requirement | Decision | Judgment |
|-------------|----------|----------|
| `REQ-API-01` | ADR-040, ADR-045 §1 | Satisfied direction. Tensions: forward declarations (C-13), return type (C-03) |
| `REQ-API-02` | ADR-042, ADR-044 §2 | Satisfied |
| `REQ-API-03` | ADR-043 §3, ADR-044, ADR-049 §2 | Satisfied. R-04 |
| `REQ-API-04`, `REQ-API-05` | ADR-045 §4, ADR-047 §1 | Satisfied |
| `REQ-API-06`, `REQ-API-07` | ADR-043 §3 | Satisfied |
| `REQ-API-08` | ADR-045 §1 | Satisfied |
| `REQ-API-09` | ADR-047 §1 | Satisfied |
| `REQ-API-10` | ADR-042 §1, ADR-049 | Satisfied |
| `REQ-API-11` | ADR-046 §3 | Satisfied |
| `REQ-API-12`, `REQ-API-13` | ADR-048 | Satisfied (13 requires R-07) |
| `REQ-API-14` | §4.2, ADR-047 §2, T-09, ADR-050 §1 (CI cross-check) | Satisfied direction |
| `REQ-API-15`~`REQ-API-21` | ADR-044 | Satisfied (20 not provided) |
| `REQ-API-22`~`REQ-API-25`, `REQ-API-29` | ADR-043 §1, §2 | Satisfied (24 requires R-01) |
| `REQ-API-26`~`REQ-API-28` | ADR-003, ADR-049, ADR-048 §3 | Satisfied |
| `REQ-API-30` | ADR-042 §2 | Satisfied |
| `REQ-API-31`, `REQ-API-32` | ADR-043 §4 | Satisfied (32 per R-09) |
| `REQ-API-33` | ADR-049 §2 | Partial (R-03) |
| `REQ-API-34` | ADR-041 §1 | Satisfied |
| `REQ-API-35` | ADR-049 §1, §15 | Satisfied |
| `REQ-API-36` | ADR-049 §3, §17 | Satisfied (R-10) |
| `REQ-MIG-01`~`REQ-MIG-05` | ADR-045, ADR-046 | Satisfied. 01 is partial, handed off (R-11; common dependency version alignment in Migration Plan §3.2, ADR-045 Consequence 5) |
| `REQ-MIG-06` | ADR-040 §4, migration guide | Kept as obligation |
| `REQ-MIG-07` | §11 | Satisfied (R-12) |
| `REQ-MIG-08`, `REQ-MIG-09`, `REQ-MIG-13`, `REQ-MIG-15`, `REQ-MIG-16` | None | Process Requirement (marked in requirements doc, Convention §7 exception). This design holds no decision; procedures live in the migration plan: `08` known-defects list, `09` legacy deprecation/changelog, `15` pinned-commit consumer build table (W-07), `16` verification evidence (W-12). Location of `13` was not verified by this document (Revision 8, Second Audit V2-C-02) |
| `REQ-MIG-10`, `REQ-MIG-11` | ADR-040 §3, §19 Constraint 5 | 10 is Satisfied (ADR-040 Revision 3: major version for all §2.0 "breaking" changes). 11 has a tension where warning-suppressing consumers see only the changelog (ADR-040) |
| `REQ-MIG-12`, `REQ-MIG-17` | ADR-045 §5, §19 | Process Requirement (marked in requirements doc). This design provides only recommendations and constraints |
| `REQ-MIG-14` | ADR-040 Consequence 1 | Satisfied |
| `REQ-RT-20` | ADR-041 | Satisfied in runtime style; tension in legacy style |
| `REQ-RT-22`~`REQ-RT-26` | ADR-041, ADR-048 §3 | Satisfied (requires K-01~K-03) |
| `REQ-TST-07`, `REQ-TST-09` | ADR-041, ADR-046 | Satisfied |
| `REQ-TST-10` | ADR-050 §3 | Satisfied |
| `REQ-SEC-02` | §14.1 (D10) | Satisfied in new API. Compat path follows D10 recommendation (pending user confirmation, AR-02) |
| `REQ-SEC-03` | ADR-050 §3, §14.1 | Satisfied in new API. Compat path follows D10 recommendation (pending user confirmation, AR-04) |
| `REQ-SEC-08` | ADR-050 §1 (CI cross-check) | Satisfied direction (together with SC-64) |
| `REQ-SEC-12` | ADR-050 §4, §10.5 | Satisfied for compat field `0` translation (Revision 9). New API side in ADR-023 §2 |
| `REQ-TLS-12`, `REQ-TLS-13` | ADR-043 §6, ADR-048 §4, T-07 | Satisfied |
| `REQ-TLS-20` | ADR-050 §2 | Satisfied |
| `REQ-BLD-06`, `REQ-BLD-10`, `REQ-BLD-13` | ADR-046 | Satisfied |

## 21. Low-Confidence Decisions

| Decision | Why Confidence Is Low | Verified By |
|----------|-----------------------|-------------|
| Handling legacy-style self-thread release via process termination (ADR-041 §4) | Whether consumers release components inside callbacks was not investigated. Evidence that legacy code also deadlocked is a static-reading suspicion (`R1-C155`(b)) | `PV-41` |
| Destruction delegation mechanism (ADR-041 §3, K-01) | Accepted by Core Design with modification to use a reaper thread (Revision 4). Absence of missed or false-positive cycle detections (F3) is a judgment. If Core Design `PV-14` fails, the mechanism is withdrawn and legacy-style release on another execution environment's thread also becomes F1 | Core Design `PV-14`, `PV-41` |
| Omitting disconnect notifications on stop (ADR-043 §6) | Legacy behavior was not verified. Consumer evidence leans heavily on `pacs_system` alone | `PV-40` |
| Compat-path saturation default "reject + disconnect" (ADR-044 §2) | Unknown whether consumers discard return values (`ASM-23`). Limit value is also provisional | `PV-44`, `REQ-SEC-04` row 21 finalization |
| Omitting `[[deprecated]]` on compat field `verify_certificate` (ADR-050 §1) | `REQ-MIG-11` requires `[[deprecated]]`. Claim that annotating the field warns even on lines specifying the default is a judgment. Consumer `-Werror` usage was not investigated | `PV-42` (record warning levels during corpus compilation) |
| Marking `http_facade::create_server` "Pre-Decision" (ADR-040 §3 exception). Also accepted by TLS design (§14.0) | Unverified whether `messaging_system`'s single `http_facade` usage is a server | `PV-42` |
| Inline namespace (ADR-045 §1) | Contrary note exists for `database_server` forward declarations (no claim ID). Language-rule reading has not been verified with a prototype | `PV-45` |
| Keeping `messaging_session` name (ADR-043 §3) | Setter signatures were not opened. The opposite option (removing the name) also satisfies requirements | `PV-48` |
| Per-session callback suppressing server callback (ADR-043 §3) | 784f226 behavior was not verified | `PV-48` |
| ABI stability across patches only (ADR-046 §3) | Unknown whether any consumer uses shared libraries (`ASM-64`) | `PV-46` |
| Replacing error categories (ADR-048 §1) | Consumer error-comparison code was not inspected (`ASM-22`) | `PV-49` |
| 1 pool worker per dedicated execution environment (ADR-041 §2) | Provisional value without empirical basis | `PV-41` measurements |

## Revision History

| Date | Changes | Reason |
|------|---------|--------|
| 2026-12-06 | Initial draft | - |
| 2026-12-06 | Revision 1: Incorporated Core Design Revisions 2 & 3, TLS & Protocols Design §16, and Security Plan R-11. Added ADR-050, §4.5, §10.4, §11 C-18~C-26, §14 T-13~T-17, §14.1 (D10), §14.2 (Security Plan cross-check), §16 per-layer categories, §19 Constraints 11~13. Revised ADR-043, 044, 048 | Team lead request (three input documents completed) |
| 2026-12-06 | Revision 2: Incorporated TLS Design §19 (rewritten §19.5 & §19.6, T-01~T-13 rulings). Added §14.0 rulings, updated ADR-046 target table (`kcenon::network_facade`), §4.3 `secure_session` S2 & security aliases S3, §4.5 HTTP server judgment, §7 termination outcomes, §11 B-20 merge & C-27~C-30, §12 R-07 (five constants), §16 category names (`network.runtime`, etc.), removed `handshake_timeout` from runtime category, added TLS/protocol value table, §14.0.1 (remaining plaintext `abort()` difference). Revised ADR-040, 043, 044, 046, 047, 048 | Team lead request (final round-trip with TLS design) |
| 2026-12-06 | Revision 2 addendum: Aligned with team lead's final value table. Updated and closed §14.0 T-05, T-07, T-11, T-13 with final values; closed §14.0.1. Verified category names, new constant names/targets, trust anchors, deadline values, and R-07 already matched final values | Team lead value freeze |
| 2026-12-06 | Revision 3: Aligned wording with Core Design Revision 4 (K-01~K-11 rulings) and TLS Design Revision 3 (RNG source). Updated §5 (reaper thread, 1~3 threads, Rulings (B)~(D)), §13 rulings summary, §11 C-08 & §12 R-10 (F3), §15 & §17 (F1 scope, F3), §18 `PV-41`, §21, §16.2 and C-22 area (RNG failure codes). Revised ADR-041, 043, 046, 047, 048, 049 Revision 3 | Team lead request (alignment) |
| 2026-12-06 | Revision 4: Added adopted-connection count limits to §9 (adoption-group-scoped SC-01 & SC-02; `H` and accept rate are application responsibility). Added `connection_limit_exceeded` to §16.1 runtime values. ADR-047 Revision 4 | Security Plan R-15 (TH-54) |
| 2026-12-06 | Revision 5: Processed this document's share of Migration Plan §17 R-01~R-11. Updated §19 Constraint 1 (five constants), Constraint 5 (`secure_session`, TCP pool), C-07 (1~3), C-09 & B-7 (QUIC is C-24), C-31~C-33 (TLS min version, WebSocket path 404, HTTP client timeout scope), §4.2 TCP pool S2, §4.4 & §4.6 HTTP client public elements, B-10 (compat path stays IPv4), added `PV-45` details and `PV-51` | Migration Plan R-01~R-04, R-06, R-07, R-09~R-11 |
| 2026-12-06 | Revision 6: Fixed TCP connection pool `acquire` timeout error value to `timeout` (-4) (§4.2, §16.2). Legacy value not in investigations | Gap in Test Plan `TST-INT-39` |
| 2026-12-06 | Revision 7: Explicitly marked §11.2 B-10 classification as "N/A (compat path)" (aligned with Revision 5 confirmation of "no change") | Migration Plan R-15 |
| 2026-12-06 | Revision 8: Processed second cross-audit. Added §4.0 (elements absent from initial release and consumers, V2-E-16). Updated §6, C-04, §3.1 table (`start` on finished client opens new connection, Ruling J8). Merged §11.1 B-9 into B-22; moved B-10 to §11.3 (V2-B-14). Marked `R2-C75` in C-31 as suspected (V2-A-06). Marked D10 and D11 in §5, §14.1, §20 as recommendations (Ruling J1). Added `error_kind` column to §16.1 runtime table, `crypto_random_failed` to `network.websocket`, and sync-only name rule. Updated §16.2 `wait_in_callback_context`, `operation_not_supported`, and `crypto_random` rows (Rulings J4, J5, V2-B-01, 19, 20). Fixed "four" to "five" in §3.1 table (V2-B-09). Updated §18 `PV-41`, `PV-43`. Added §13 K-12 (reap-path release counter, V2-D-02). Updated §20 process requirements (V2-C-02) | `reviews/v2-plan/dispositions/arch-api.md` |
| 2026-12-06 | Revision 9: Handled `0` in compat fields per `REQ-SEC-12`. Added §10.5, updated §4.2 TCP pool row, C-30, added C-34, updated §20 `REQ-SEC-12`. Decision in ADR-050 §4 | Team lead request (Requirements Revision 10, ADR-023 Revision 4) |
| 2026-12-06 | Revision 10: Moved C-19 from §11.1 to §11.2 and classified as "unobservable (visible in logs only)". Added log-only rule to §11 header | Migration Plan R-17 |
| 2026-12-06 | Revision 11: Added `PV-52` (legacy `0` handling in numeric fields, `ASM-35`) to §18 and linked it from C-34. ADR-050 Revision 5 | Migration Plan R-23 |
| 2026-12-06 | Revision 12: Added §10.6 (compatibility layer logging, ADR-050 §5) | Handoff from Core Design ADR-012 §6 (`TH-59`) |
| 2026-12-06 | Revision 13: Added C-35 (observer reason string, verification required) to §11.2 and appended check to `PV-40` (§18, targets 043 & 050). Referenced C-35 from §10.6 | Team lead review (consumer impact of logging-rule judgment) |
| 2026-12-06 | Revision 14: Aligned §20 `REQ-MIG-01` (partial, handed off) and `REQ-MIG-10` (satisfied) rows with ADR-045 Revision 6 and ADR-040 Revision 3. Confirmed no stale "four" remained in §3.1 table (fixed in Revision 8) | Team lead review (three strict-traceability tensions) |
| 2026-12-06 | Revision 15: Added C-36 (return value of internal `stop()`: success, meaning "stop accepted") to §11.2 and updated §3.1 row 049 and §18 `PV-50` | Team lead review (handoff from ADR-003 §2) |
