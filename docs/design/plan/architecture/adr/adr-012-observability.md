---
doc_id: "NET-ADR-014"
doc_title: "ADR-012 Observability: Where to Place Logging, Metrics, and Tracing"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-012 Observability: Where to Place Logging, Metrics, and Tracing

- Status: Proposed (2026-12-06, Revision 5)
- Hard to reverse: No (as marked in the requirements document)
- Related: `runtime-architecture.md` §10. ADR-006, ADR-009, ADR-011. Test document Decision 11. `index.md` §3.2 X-05

## Context

- Existing metric events are published through common_system `EventBus`, and the 11 metric call sites exist only in the TCP server, QUIC server, and sessions (`R2-C26`). Three tracing exporters print "not implemented" and fall back to console output (`R2-C27`). Some logging calls were removed to avoid heap corruption during static destruction (`R2-C53`). Singletons are intentionally leaked and masked with LSan suppressions (`R2-C30`).
- common_system `event_bus::publish` executes handlers synchronously on the calling thread (`R3-C91`). Publishing from a loop thread lets subscribers block the loop (X-05).
- common_system `ILogger` defines level-based `log`, `is_enabled`, `set_level`, and `flush` (`R3-C89`). `IMonitor` (`R3-C90`) is an unverified claim in cross-validation (`v1-r03-r04.md`). The default constructor of thread_system `thread_context` queries the global logger registry (`R3-C61`).
- Requirements: `REQ-OBS-01` (per-instance logger injection; no logging when omitted), `REQ-OBS-02` (logging safety on shutdown paths), `REQ-OBS-03` (observability calls do not synchronously run subscriber code on I/O threads), `REQ-OBS-04` (unified naming scheme), `REQ-OBS-05` (per-limit counters), `REQ-OBS-06` (missing exporter is a configuration error), `REQ-SEC-09` (no secrets in logs), `REQ-TST-07`.

## Options

### (a) The library directly includes exporters such as OTLP
- Trade-offs: Increases dependencies and attack surface (judgment). Even in the existing codebase, only 2 of 5 exporters were implemented (`R2-C27`).

### (b) The library exposes only hooks and interfaces; exporters live on the consumer side (e.g., monitoring_system)
- Benefits: Keeps the runtime small. Decouples exporter lifecycle and failures from the runtime.
- Trade-offs: Consumers must write or wire an adapter.

### Where Logging Calls Execute
- (L1) Call the injected `ILogger` directly on the loop thread. Trade-off: A slow logger blocks the loop (tension with `REQ-OBS-03`).
- (L2) Loop threads enqueue records into a bounded queue and a dedicated thread drains them to the logger. Trade-offs: Adds one thread (increases the constant in `REQ-RT-20`), and records must be dropped when the queue is full.

### Where Metrics Are Exposed
- (M1) Invoke subscribers on every event (`event_bus` model). Conflicts with `REQ-OBS-03`.
- (M2) The runtime only updates counters and gauges; consumers pull a snapshot on demand.

## Decision

1. **Option (b).** The runtime contains no exporters. Because tracing exporter names are not accepted as configuration, the "missing exporter" case of `REQ-OBS-06` does not arise.
2. **Logging uses (L1) with conditions.**
   - A runtime instance accepts an `ILogger` at construction. If none is provided, it logs nothing. It never queries a global registry (`REQ-OBS-01`, ADR-009 Item 4).
   - When logging on a loop thread, check `is_enabled(level)` first and format the message string only if enabled.
   - Repeated warnings of the same kind (accept resource errors, callback exceptions, etc.) are rate-limited per connection or per listener (provisional value: 1 per second per kind, with the suppressed count included in the next emitted record; no empirical basis; finalized by measuring log volume in load tests under the test plan). The rate limit is configurable via runtime options. TLS and protocol layers use the same mechanism (Revision 4, `REQ-OBS-09`).
   - Public documentation states as a contract: "An injected `ILogger` must not block the calling thread."
   - For consumers whose logger can block, the integration layer provides a queued logger adapter. The adapter uses a fixed-size queue and a user-owned consumer thread, and counts dropped records when the queue is full. The runtime core has no knowledge of this adapter.
   - For logging, this decision satisfies `REQ-OBS-03` by contract rather than runtime enforcement. Record this as a tension and feed it back.
3. **Metrics use (M2).** Each loop maintains its own counters and gauges (plain integers where only the loop thread writes, and relaxed atomics for values read by other threads) and aggregates them in `metrics_snapshot()`. Subscribers are never called per event (`REQ-OBS-03`).
   - Fields: connection counts (open, cumulative closed), bytes sent/received, error counts by category, deadline expirations by kind, limit activations by kind (ADR-006 Item 7, `REQ-OBS-05`), pending operations count, post queue length, queued name resolutions, in-flight resolutions and the longest elapsed time among them (per execution environment, ADR-008 Item 5, Revision 5), close-wrapper error count (ADR-004 Item 5), and callback exception count. Per execution environment: count of created threads not yet joined (ADR-011 Item 7), reclamation list length, reclaimed count, reclamation thread creation failure count (ADR-009 Item 3-10) (Revision 4), and cumulative releases enqueued onto the reclamation list (ADR-009 Item 3-10, `api-compatibility.md` K-12, Revision 5).
   - Naming follows `component.metric` with protocol and role attached as labels (`REQ-OBS-04`). Protocol layers (TLS, HTTP, etc.) contribute their own entries to the same snapshot.
   - **Slot for layer metrics (Revision 3).** The snapshot holds both runtime metrics and layer metrics. Transform and protocol layers register their metrics per connection or per component. Registered entries are updated as plain integers on the loop thread and collected during snapshot assembly. Entry names and lists are defined by each layer's design (`tls-and-protocols.md` §15 Item 8: handshake failures by reason, truncation, incomplete shutdown, shutdown timeout, key-logging environment rejection, protocol format errors, and per-limit rejections) and follow the naming scheme above.
   - An adapter exporting to common_system `IMonitor` will be placed in the integration layer after verifying `R3-C90` (`PV-12`).
4. **Tracing.** The runtime emits connection lifecycle events (created, connected, closing, closed) with the connection ID via a hook. The hook is injected through runtime options and called on the loop thread. It carries the same contract as the logger ("must not block the calling thread"). Protocol-level trace context such as W3C `traceparent` belongs to the protocol design.
5. **Do not use `event_bus`.** Neither the runtime core nor the integration layer publishes to `event_bus` (X-05). Consumers relying on legacy metric events migrate to snapshots or adapters per the migration guide.
6. **Restrictions on logged data.** Runtime logs include only fixed fields (connection ID, loop index, address, byte count, error code, limit kind). No logging path accepts payload bytes as a log field (`REQ-SEC-09`). The runtime does not handle TLS secrets or authorization headers; logging rules for those belong to the TLS/protocol design.
   - **Handling remote-controlled values (Revision 5, Security Plan R-18, `TH-59`).** Judgment: the research baseline has no evidentiary claim for log forging (forging lines via newlines or control characters). The following is a design judgment.
     - Runtime-generated fields (connection ID, loop index, numbers, error codes, limit kinds, enum values) need no sanitization: even if a remote peer influences the value, the character set is fixed by the runtime.
     - Address fields are formatted numerically by the runtime from binary address types (dotted IPv4, hexadecimal IPv6, numeric port, numeric IPv6 zone index only). Strings received from peers are never copied into address fields, so control characters cannot enter.
     - Only three other fields carry strings: user-supplied hostnames (which may originate from remote input), callback exception `what()` messages (ADR-009 Item 5), and OS/resolver error strings. These three enter logs exclusively through a single "text field" type; log calls do not accept raw strings (enforced by the type system).
     - A single function sanitizes every text field at construction: (1) length cap of 256 bytes (provisional, no empirical basis; finalized by measuring actual field lengths in log tests under the test plan). Values exceeding the cap are truncated at a UTF-8 character boundary with a "truncated" marker and the original length appended. (2) Bytes `0x00`–`0x1F` and `0x7F`, invalid UTF-8 bytes, C1 control characters (`U+0080`–`U+009F`), and line/paragraph separators (`U+2028`, `U+2029`) are escaped as `\xHH`. Backslashes themselves are escaped as `\\` so the original bytes remain unambiguous. Judgment: this blocks both line-splitting and terminal control characters while preserving lossless recovery of the original bytes.
     - This rule applies at all log levels, including debug.
     - Centralization: TLS and protocol layers apply a stricter rule that excludes remote strings from log fields altogether (ADR-027 Item 2). Certificate subjects and SANs logged at debug level are strings and therefore use this text-field rule (handed off to the TLS design). Logs in the API compatibility layer also use this text-field type (handed off to the API design).
7. **Logging on shutdown paths.** The runtime instance holds the logger via shared ownership, keeping it alive until the runtime's final cleanup completes. Because the runtime has no static objects, static destruction order issues cannot occur (`REQ-OBS-02`, `REQ-TST-07`).

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-OBS-01` | Satisfied |
| `REQ-OBS-02` | Satisfied (Item 7) |
| `REQ-OBS-03` | Tension — Satisfied for metrics and events; satisfied by contract only for logging and tracing hooks |
| `REQ-OBS-04` | Satisfied in direction (Item 3); protocol layers must follow the same naming scheme |
| `REQ-OBS-05` | Satisfied (Item 3, ADR-006 Item 7) |
| `REQ-OBS-06` | N/A (no exporters) |
| `REQ-SEC-09` | Satisfied for the runtime portion (Item 6) |
| (`TH-59` log forging, no requirement) | Satisfied (addressed by the text-field rule in Item 6; relies on design judgment) |
| `REQ-TST-07` | Satisfied (no static objects) |
| `REQ-OBS-09` | Satisfied (rate limiting and suppressed-count recording in Item 2, configurable via options; protocol layers use the same mechanism, `runtime-architecture.md` §15.1 Item 9) |
| `REQ-OBS-10` | Satisfied (in-flight resolution count and longest elapsed time in Item 3; recording method in ADR-008 Item 5) |

## Consequences (Obligations and Constraints)

1. Runtime options accept `ILogger`, a tracing hook, and a callback exception handler (ADR-009) per instance.
2. Protocol layers expose metrics by contributing to the snapshot and never publish to `event_bus`.
3. Migration of consumers using legacy metric/tracing APIs is covered by the API design and migration guide.

## Cost of Reversal

Low. Switching logging to (L2) changes only a single internal logging entry point in the runtime.

## Pre-Verification

- `PV-12` Observability verification. (1) Cross-check `R3-C90` (`IMonitor`) against the upstream source and update the verification status in the research document. (2) Measure loop timer latency when a logger sleeps 1 ms per call (test for `REQ-OBS-03`). If latency exceeds the test plan's budget, propose making the queued logger adapter the default wiring.

## Conditions to Revisit

- If a majority of consumers turn out to use blocking loggers (switch logging to L2).
- If consumers are confirmed to require built-in tracing exporters from this library alone.

## Revision History

- **Revision 1 (2026-12-06).** Updated the rationale reference in Item 1 from `ADR-009 Item 2` to `ADR-009 Item 4` (X-01) after ADR-009 Revision 1 renumbered items. Decision unchanged.
- **Revision 3 (2026-12-06).** Incorporated feedback from the TLS/protocol design (`tls-and-protocols.md` §15 Item 8). Added the layer-metric registration slot in Item 3.
- **Revision 4 (2026-12-06).** Added per-execution-environment live thread count (ADR-011 Item 7, Test Plan §12 R-17) and reclamation instrumentation (ADR-009 Item 3-10) to snapshot fields.
  - In the same revision, made the rate limit in Item 2 configurable via runtime options and added `REQ-OBS-09` to the requirements table (traceability gap cleanup).
- **Revision 5 (2026-12-06).** Main-session disposition for second cross-validation J9: added in-flight resolution count and longest elapsed time to snapshot fields (ADR-008 Item 5). Disposition recorded in `reviews/v2-plan/dispositions/arch-core.md`.
  - Same day: added `REQ-OBS-10` (instrumentation of in-flight name resolutions) to the requirements table.
  - Same day: added cumulative releases enqueued onto the reclamation list (K-12) to the snapshot fields in Item 3.
  - Same day (Security Plan R-18, `TH-59`): added logging rules for remote-controlled values in Item 6 (numeric addresses, three text-field types, provisional 256-byte cap, control-character escaping).
