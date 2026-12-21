---
doc_id: "NET-ARCH-004"
doc_title: "plan/architecture Index"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# plan/architecture Index

This is the index of the architecture design document set and ADRs. All ADRs are in "Proposed" status, and adoption conditions follow the adoption process in `../execution/roadmap.md` (Second Verification Judgment J11). Each ADR owns its decision wording, and the design documents reference it.

| Document | Scope |
|---|---|
| [`runtime-architecture.md`](runtime-architecture.md) | Core runtime: thread model, event loop, backends, timers, backpressure, shutdown, thread_system seam |
| [`tls-and-protocols.md`](tls-and-protocols.md) | TLS integration and protocol layer (HTTP/1.1, WebSocket), protocols behind decision points |
| [`api-compatibility.md`](api-compatibility.md) | Public API, compatibility layer, behavioral changes, items deferred from the first release (§4.0) |

This table was extracted by script from the first line and "Status" field of each ADR (2026-12-06).

| ADR | Title | Status |
|---|---|---|
| [ADR-001](adr/adr-001-multiplexing-backend.md) | ADR-001 Multiplexing Backends and Their Abstraction | Proposed (2026-12-06, Revision 1) |
| [ADR-002](adr/adr-002-thread-model.md) | ADR-002 Thread Model, Callback Execution Thread, and Per-Connection Serialization | Proposed (2026-12-06, Revision 5) |
| [ADR-003](adr/adr-003-shutdown-and-cancellation.md) | ADR-003 Shutdown and Cancellation Semantics, and Blocking Calls Permitted in the Public API | Proposed (2026-12-06, Revision 5) |
| [ADR-004](adr/adr-004-handle-lifetime-stale-events.md) | ADR-004 Handle Lifetime and Stale-Event Defense for Closed fds | Proposed (2026-12-06) |
| [ADR-005](adr/adr-005-buffer-ownership-write-path.md) | ADR-005 Buffer Ownership, Send/Receive Forms, and Single Write Path per Connection | Proposed (2026-12-06, Revision 5) |
| [ADR-006](adr/adr-006-limits-and-backpressure.md) | ADR-006 Limits, Backpressure Mechanisms, and Behavior at Limit | Proposed (2026-12-06, Revision 4) |
| [ADR-007](adr/adr-007-timers-clock-deadlines.md) | ADR-007 Timer Data Structure, Clock Injection, and Per-Connection Deadlines | Proposed (2026-12-06, Revision 5) |
| [ADR-008](adr/adr-008-name-resolution.md) | ADR-008 Name Resolution | Proposed (2026-12-06, Revision 5) |
| [ADR-009](adr/adr-009-thread-system-integration-exceptions.md) | ADR-009 Scope of thread_system Usage, Executor Integration, and User Callback Exceptions | Proposed (2026-12-06, Revision 5) |
| [ADR-010](adr/adr-010-completion-delivery-form.md) | ADR-010 Completion Delivery Forms (Callbacks, Futures, Coroutines, Senders) | Proposed (2026-12-06) |
| [ADR-011](adr/adr-011-test-seams.md) | ADR-011 Test Seams: Socket Layer Placement, Step Driving, Deterministic Simulation, and Synchronization Wrappers | Proposed (2026-12-06, Revision 5) |
| [ADR-012](adr/adr-012-observability.md) | ADR-012 Observability: Where to Place Logs, Metrics, and Traces | Proposed (2026-12-06, Revision 5) |
| [ADR-020](adr/adr-020-tls-coupling-and-engine.md) | ADR-020 TLS Coupling Model, Backend Abstraction, and Operations Permitted During `WANT_WRITE` | Proposed (2026-12-06, Revision 2) |
| [ADR-021](adr/adr-021-openssl-minimum-version.md) | ADR-021 Minimum OpenSSL Version and Cross-Version Branching | Proposed (2026-12-06) |
| [ADR-022](adr/adr-022-tls-policy-and-secure-defaults.md) | ADR-022 TLS Policy and Secure Defaults: Minimum Version, Verification, Session Resumption, Revocation Checks, and Plaintext Handling | Proposed (2026-12-06, Revision 4) |
| [ADR-023](adr/adr-023-bind-defaults-and-limits-surface.md) | ADR-023 Default Bind Address, Limits Configuration Surface, and Linkage Between Controls, Configuration, and Tests | Proposed (2026-12-06, Revision 5) |
| [ADR-024](adr/adr-024-protocol-layer-structure.md) | ADR-024 Protocol Layer Structure: Sans-I/O Core, Limit Enforcement Points, and Error Handling | Proposed (2026-12-06, Revision 1) |
| [ADR-025](adr/adr-025-protocol-scope-and-implementation.md) | ADR-025 Protocol Scope and Implementation Strategy: In-House, External Library, or Excluded | Proposed (2026-12-06, Revision 4) |
| [ADR-026](adr/adr-026-protocol-detail-policies.md) | ADR-026 Protocol Detail Policies: Oversized HTTP/2 Field Blocks and Prohibited Characters | Proposed (2026-12-06) |
| [ADR-027](adr/adr-027-secrets-random-and-keylog.md) | ADR-027 Secrets and Cryptographic Randomness: Key Material Lifetime, No-Log Policy, Randomness Source, and Key Logging | Proposed (2026-12-06) |
| [ADR-040](adr/adr-040-compat-baseline-and-levels.md) | ADR-040 Compatibility Baseline and Levels, Classification of Breaking Changes, and Concrete-Class Consumers | Proposed (2026-12-06, Revision 2) |
| [ADR-041](adr/adr-041-legacy-runtime-and-execution-env.md) | ADR-041 Runtime and Execution Environment for Legacy Creation Paths, and Runtime Injection | Proposed (2026-12-06, Revision 4) |
| [ADR-042](adr/adr-042-facade-return-start-sync.md) | ADR-042 Facade Return Types, Start Rules, and Synchronous Adapters | Proposed (2026-12-06, Revision 1) |
| [ADR-043](adr/adr-043-callback-contract.md) | ADR-043 Public Callback Contract: Threading and Ordering, Setters, Per-Session Callbacks and Session Types, Exceptions, and Stop Notifications | Proposed (2026-12-06, Revision 5) |
| [ADR-044](adr/adr-044-send-contract.md) | ADR-044 Public Send Contract: Saturation Errors, Preventing Silent Drops, and Sends on Close/Stop | Proposed (2026-12-06, Revision 3) |
| [ADR-045](adr/adr-045-names-headers-packages-coexistence.md) | ADR-045 Header Paths, Namespaces, Package Names, and Coexistence with Legacy Modules | Proposed (2026-12-06, Revision 5) |
| [ADR-046](adr/adr-046-distribution-and-abi.md) | ADR-046 Distribution Form, ABI Policy, and Public Visibility of Injection Seams | Proposed (2026-12-06, Revision 7) |
| [ADR-047](adr/adr-047-socket-adoption-and-pool-injection.md) | ADR-047 External Socket Adoption Entry Point and Handling of Legacy Pool Injection APIs | Proposed (2026-12-06, Revision 5) |
| [ADR-048](adr/adr-048-error-values.md) | ADR-048 Error Value System: Callback `std::error_code` and `Result` Error Codes | Proposed (2026-12-06, Revision 5) |
| [ADR-049](adr/adr-049-blocking-rules-and-unsupported-use.md) | ADR-049 Public Blocking Rules, `wait_for_stop` Return Type, and Unsupported Uses | Proposed (2026-12-06, Revision 5) |
| [ADR-050](adr/adr-050-security-facing-config-surface.md) | ADR-050 Security-Facing Public Configuration Surface: Control Markers on Config Fields, Verification-Disable Entry Points, and Effective Bind Address Query | Proposed (2026-12-06, Revision 7) |
