---
doc_id: "NET-QUAL-004"
doc_title: "Unit Test Plan: `network_system`"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "QUAL"
---

# Unit Test Plan: `network_system`

> **Document Status**: Draft (2026-12-07). Defines the detailed execution plan for pure logic and protocol-core unit tests (`UNIT`) and adjacent deterministic verification layers (`CON`, `FLT`, `SIM`), based on [`test-plan.md`](../test/test-plan.md), [`test-items.md`](../test/test-items.md) §§1–4, [ADR-011](../architecture/adr/adr-011-test-seams.md), and [ADR-024](../architecture/adr/adr-024-protocol-layer-structure.md).
> **Normative Relationship**: [`test-items.md`](../test/test-items.md) is the normative source for individual test pass criteria, and [`test-plan.md`](../test/test-plan.md) §4.2 is the normative source for CI matrix cell assignments.

---

## 1. Unit Test Strategy and Scope

### 1.1 Objectives and Design Principles

1. **Deterministic, High-Speed Verification**: Every `UNIT` test runs without real sockets, threads, system clocks, or network I/O, using pure in-memory input (`core.feed(span)`) and an injectable fake clock (`clock_source`). The same seed always produces byte-identical results.
2. **Fault-Discrimination Focus**: Quality is measured not by test count, but by whether each test decisively distinguishes a defective implementation that would otherwise pass (verified via mutation and bad-implementation switches `S-1`–`S-19`).
3. **Pre-Allocation Boundary and Overflow Checks**: Remote length and count fields are validated before allocation (`L1`–`L5`), and every `UNIT` item must report 0 memory or integer-overflow findings under Linux/macOS ASan+UBSan (`A`) and Windows MSVC debug heap (`K-07`).
4. **Test Code Isolation (`REQ-TST-09`, `TST-BLD-18`)**: `sim_backend`, the `sys_api` injection decorator, `fake_clock`, `fake_resolver`, the test `crypto_random` translation unit, and bad-implementation switches `S-1`–`S-19` exist solely in test-support targets and are strictly excluded from product and installed artifacts.

### 1.2 Test Doubles and Fixture Architecture

| Test Seam / Double | Applicable Layers | Role and Injectable Faults |
|---|---|---|
| `core.feed(span, now)` | `UNIT`, `FUZ` | Drives pure HTTP/1.1 and WebSocket cores directly without I/O, threads, clocks, or global state |
| `fake_clock` (`clock_source`) | `UNIT`, `SIM`, `FLT` | Advances the monotonic clock arbitrarily (e.g., testing 30s or 1h timeouts in under 1s wall time) |
| `sim_backend` (`io_backend`) | `CON`, `SIM`, `UNIT` (adapter) | Caller-driven execution (`run_once`/`run_until_idle`), 1-byte fragmentation, receive stalls, fixed-seed event scheduling |
| `sys_api` fault-injection decorator | `FLT` | `EAGAIN`, `EINTR`, `EINTR` on `close`, transient `accept` errors, 1–7B short writes, `ECONNRESET`, `EMFILE`/`ENFILE`, Nth-syscall failure |
| Test `crypto_random` translation unit | `FLT-13` | Link-time substitution to inject OS randomness failures and short returns (excluded from product builds) |
| `CONTROL_POINT` / switches `S-1`–`S-19` | `SEC`, nightly mutation (`K-13`) | Cross-verifies that target tests actually fail when security predicates are mutated or intentional defects are enabled |

---

## 2. Detailed Unit Test Items (`TST-UNIT-01` – `TST-UNIT-26`)

A total of 25 unit test items (**24 Enabled**, **1 Deferred: `TST-UNIT-08`** — activated when J-1 opens) are grouped into four functional categories with detailed scenarios and pass criteria.

### 2.1 Timers, Configuration Validation, and Error Taxonomy (4 Items)

| ID | Target Module / REQ · Control | Test Cases and Input Scenarios | Pass Criteria | CI Cells |
|---|---|---|---|---|
| **TST-UNIT-01** | `timer_heap`<br>`REQ-TMR-02`, `03` | Randomly mix timer add, cancel, and reset over 100,000 fixed-seed operations, then advance `fake_clock` | 100% match between cancel return value and handler delivery kind. 0 expirations delivered for pre-reset schedules | `K-01`, `02`, `04`, `05`, `07`, `08`, `10` |
| **TST-UNIT-02** | Config validator<br>`REQ-API-14`, `10` / `SC-39`, `65` | Invoke factory functions with unsupported values (unimplemented TLS version string, non-empty `cipher_list`) and out-of-range/contradictory values (negative timeout, conflicting combinations) | Unsupported -> `operation_not_supported`; out-of-range/contradictory -> `invalid_argument` (Judgment J5). 0 exceptions | `K-01`, `02`, `04`, `05`, `07`, `08`, `10` |
| **TST-UNIT-03** | Public error codes<br>`REQ-API-12`, `19` | Enumerate all public error values, inspect `message()`, and compare send-limit error vs. connection-closed error | Every `message()` is non-empty. Send-limit error != connection-closed error | `K-01`, `02`, `04`, `05`, `07`, `08` |
| **TST-UNIT-22** | 4 `errc` categories<br>`REQ-API-12`, `19` | Verify `std::errc` and `error_kind` mappings for all enumerators in `network.runtime`, `network.tls`, `network.http1`, `network.websocket`, and separation of sync-only errors | 100% match with `api-compatibility.md` §§16.1–16.2 tables. 0 sync-only names leaked into async categories. `crypto_random_failed` exists only in `network.websocket` (Judgment J4) | `K-01`, `02`, `04`, `05`, `07`, `08` |

### 2.2 HTTP/1.1 Request Parser and Serializer (7 Items — 1 Deferred)

| ID | Target Module / REQ · Control | Test Cases and Input Scenarios | Pass Criteria | CI Cells |
|---|---|---|---|---|
| **TST-UNIT-04** | `http1_request_parser`<br>`REQ-PRT-03`, `02` / `SC-52` | TE+CL coexistence, non-final `chunked`, malformed CL, HTTP/1.0+TE with case/whitespace/list variants (`Chunked`, `gzip, chunked`, `10, 20`), valid control (`Content-Length: 10, 10`), CL overflow (`2^63`, `2^64-1`, max minus header length) | All violations/variants: `400` + `send_then_close`. `10, 10` accepted as length 10. All 4 overflow cases fail before allocation, 0 UBSan findings | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |
| **TST-UNIT-05** | `http1_request_parser`<br>`REQ-PRT-05` / `SC-53` | Whitespace between field name and colon, blank line after request line, CR/LF/NUL in value, obs-fold, bare CR | `400` + `send_then_close` in all cases | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |
| **TST-UNIT-06** | `http1_request_parser`<br>`REQ-PRT-06` / `SC-53` | Missing `Host`, duplicate `Host`, malformed `Host`, `Host` differing from `absolute-form` target | First 3 cases -> `400`. `absolute-form` delivers the target host in the event | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |
| **TST-UNIT-07** | `http1_request_parser`<br>`REQ-PRT-07`, `02`, `REQ-SEC-04` / `SC-03`–`05`, `28`, `55` | Feed request line, header section, field count, and chunk-extension length at `limit` and `limit+1` | `limit` succeeds. `limit+1` -> `414`/`4xx` + close, core allocation <= limit | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |
| **TST-UNIT-08** *(Deferred: J-1)* | `http1_request_parser`<br>`REQ-PRT-04` / `SC-52` | Deliver EOF mid-`Content-Length` body | "Incomplete" event + `close_now`, 0 complete events (activated when J-1 opens) | Deferred (`J-1`) |
| **TST-UNIT-24** | WS server handshake<br>ADR-024 / `SC-52` | Handshake requests containing `Content-Length > 0` or `Transfer-Encoding` vs. `Content-Length: 0` control | First 2 cases -> `400` + `send_then_close`, 0 upgrades. Control upgrades successfully | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |
| **TST-UNIT-09** | `http1_serializer` · WS handshake<br>`REQ-PRT-08`, `54`, `57` / `SC-52`, `53` | Field names/values containing CR/LF/NUL, simultaneous TE+CL, method or request target containing CR/LF/NUL/SP | Synchronous `invalid_argument` (`details: invalid_field`), 0 output bytes, connection preserved | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |

### 2.3 HTTP/1.1 Response Parser (6 Items)

| ID | Target Module / REQ · Control | Test Cases and Input Scenarios | Pass Criteria | CI Cells |
|---|---|---|---|---|
| **TST-UNIT-10** | `http1_response_parser`<br>`REQ-PRT-48` / `SC-52` | Feed a `TE: chunked` + mismatched CL response followed immediately by bytes of a second response | `malformed` + `close_now`, 0 success responses, 0 second-response events | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |
| **TST-UNIT-11** | `http1_response_parser`<br>`REQ-PRT-49`, `02` / `SC-52`, `84` | CL (`abc`, `-1`, `10, 20`, `2^63`, `2^64-1`, `2^64`, `10, 10`), chunk-size (`FFFFFFFFFFFFFFFF`, `10000000000000000`, 20 leading zeros + `A`, limit+1, non-hex), test chunk-line cap `L` vs. `L+1` | Malformed/overflow CL or chunk-size -> pre-allocation `malformed` + `close_now`. Body limit+1 or line `L+1` -> `limit_exceeded` + `close_now`. `10, 10` and leading zeros + `A` accepted. 0 UBSan findings, allocation <= limit + 4 KiB | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |
| **TST-UNIT-12** | `http1_response_parser`<br>`REQ-PRT-50` / `SC-52` | Deliver EOF mid-response body | `connection_closed_mid_message` + `close_now`, 0 complete responses | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |
| **TST-UNIT-13** | `http1_response_parser`<br>`REQ-PRT-51` / `SC-53` | Blank line after status line, CR/LF/NUL in header value, bare CR, bare LF | `malformed` + `close_now` in all cases, 0 response events | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |
| **TST-UNIT-14** | `http1_response_parser`<br>`REQ-PRT-52` / `SC-52` | HTTP/1.0 status line + `TE: chunked` (both with and without CL) | `malformed` + `close_now` in both cases, 0 connection reuse | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |
| **TST-UNIT-15** | `http1_response_parser`<br>`REQ-PRT-53`, `REQ-SEC-04` / `SC-55`, `79`–`82`, `84` | Status line, header section, field count, body, and chunk extension at `limit` vs. `limit+1` | `limit` passes. `limit+1` -> `limit_exceeded` + `close_now`. Peak ASan allocation <= limit + 4 KiB (provisional) | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |

### 2.4 WebSocket Core and Adapter Unit Tests (8 Items)

| ID | Target Module / REQ · Control | Test Cases and Input Scenarios | Pass Criteria | CI Cells |
|---|---|---|---|---|
| **TST-UNIT-16** | `ws_frame_codec`<br>`REQ-PRT-24`, `02`, `REQ-TST-06` / `SC-54`, `55` | 64-bit length MSB=1, non-minimal encoding, unnegotiated RSV bits, unknown opcode, >125B or fragmented control frame, `payload_len >= 2^64-14` | Connection failure action in all cases, 0 UBSan/ASan findings (prevents `R2-C114` regression) | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |
| **TST-UNIT-17** | `ws_frame_codec` · `ws_conn`<br>`REQ-PRT-23` / `SC-54`, `63` | Unmasked frame to server, masked frame to client. Send 1,000 client frames via `ws_conn` (sim) and collect masking keys (including TLS-disabled `N` build) | Both role violations fail connection; 0 masked server frames. >= 999 unique keys out of 1,000, >= 500 unique consecutive differences (mod 2^32) | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12`, `K-20(N)` |
| **TST-UNIT-18** | `ws_utf8`<br>`REQ-PRT-25` / `SC-54` | Invalid UTF-8 in text/Close reason vs. valid multi-byte characters split across frame boundaries | Invalid UTF-8 fails connection immediately. Boundary-split valid characters delivered intact | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |
| **TST-UNIT-19** | `ws_message_assembler`<br>`REQ-PRT-26`, `REQ-SEC-04` / `SC-07`, `08`, `55` | Feed single frame and reassembled message at `limit` and `limit+1` | `limit` delivered; `limit+1` fails connection. Assembler buffered bytes <= limit | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |
| **TST-UNIT-20** | `ws_close` · `ws_conn`<br>`REQ-PRT-27`, `56`, `REQ-SEC-04` / `SC-27`, `54` | Data after Close, attempt to send 1005/1006/1015, Ping rate at limit+1, receiving 1-byte or 1005/1006/1015 Close (core+adapter) vs. empty Close and 1000 Close controls | 0 RFC 6455 §5.5.1 output violations. Ping limit+1 fails connection. Illegal Close receipt triggers `Close 1002` + `send_then_close`. Controls exchange normally | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |
| **TST-UNIT-21** | `ws_handshake`<br>`REQ-PRT-28` / `SC-54` | Client: wrong `Accept`/Upgrade/Connection, unsolicited extension/subprotocol. Server: malformed request or unsupported version | Client fails connection; server responds with HTTP error and aborts (`ASM-58` to be verified) | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |
| **TST-UNIT-25** | `ws_message_assembler` · `ws_conn`<br>`REQ-PRT-55` / `SC-54` | (1) Continuation without initial frame, (2) new text frame after FIN=0 text, (3) new text frame after FIN=0 binary vs. interleaved Ping control (core+adapter) | (1)–(3) all trigger `Close 1002` + `send_then_close`, 0 app deliveries. Control yields 1 Pong + 1 intact message | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |
| **TST-UNIT-26** | `ws_handshake` · `ws_conn`<br>Recommended `REQ-PRT-30` / `SC-89` | Server with Origin allowlist: allowed / missing header / case-variant / omitted default port vs. wrong port/scheme / malformed / path-included / duplicate header / `null`; unparseable allowlist at server creation; no-allowlist control | 4 allowed cases -> `101`; 6 violating cases -> `403` + close (0 connection callbacks). Unparseable allowlist -> `invalid_argument` at creation. Default (no list) -> `101` for all (`AR-13`) | `K-01`, `02`, `04`, `05`, `07`, `08`, `10`, `12` |

---

## 3. Summary of Adjacent Deterministic Test Layers (`CON`, `FLT`, `SIM`)

These three layers execute alongside unit tests on every developer PR (`K-01`–`K-07`) to deterministically verify runtime, backend, and TLS semantics. Detailed item tables are in [`test-items.md`](../test/test-items.md) §§2–4.

| Layer | Item Count | Primary Verification Target | Representative Items |
|---|---|---|---|
| **Backend Contract (`CON`)** | 9 (`TST-CON-01`–`09`) | Uniform contract compliance across `epoll`, `kqueue`, `IOCP`, and `sim_backend` | `CON-02` (edge-triggered drain), `CON-03`/`04` (EOF with unread data & drain-before-close), `CON-05`/`06` (Windows `AcceptEx`/`ConnectEx` context), `CON-08` (100k cancel/close/destroy races), `CON-09` (`O_NONBLOCK`/`FD_CLOEXEC`) |
| **Syscall Fault Injection (`FLT`)** | 13 (`TST-FLT-01`–`13`) | Rare OS error paths via `sys_api` decoration and link-time substitution | `FLT-01`–`04` (`EAGAIN`/`EINTR`/single `close`/transient `accept` errors), `FLT-05` (1–7B short writes), `FLT-07` (generation defense on closed-fd reuse), `FLT-08` (IOCP lifetime with/without completion), `FLT-09`/`12` (Nth-call & allocation-failure torture), `FLT-13` (`crypto_random` failure injection) |
| **Deterministic Simulation (`SIM`)** | 39 (`TST-SIM-01`–`39`) | Single-loop caller-driven execution + `sim_backend` + `fake_clock` + `fake_resolver` | `SIM-01` (0 threads, byte-identical replay), `SIM-03` (5 deadline types), `SIM-07`–`09` (receive/send/connection limits and backpressure), `SIM-10`–`16` (callback ordering, re-entrancy, `stop` deadlock prevention), `SIM-17` (exception isolation), `SIM-20`–`28` (TLS `WANT_*`, `SSL_shutdown`, KeyUpdate, truncation, control budget `K_max`) |

---

## 4. Unit Test Quality Assurance: Mutation and Coverage Criteria

- **Bad-Implementation Switches (`S-1`–`S-19`, Nightly `K-13`)**: Independent builds enabling any of the 19 switches — including `S-1` (overlapping callbacks), `S-2` (borrowing send buffer by reference), `S-3` (single-read edge-triggered drain), `S-5` (disabling generation check), `S-6` (removing `catch(...)`), `S-7` (calling SSL after `failed`), `S-10` (fixed randomness), `S-15` (disabling secure-name TLS enforcement), and `S-16` (disabling `secret_bytes` zeroing) — must cause their corresponding tests to fail ([`test-plan.md`](../test/test-plan.md) §3.4).
- **Core MSan Verification (`K-12`, Weekly)**: Dependency-free protocol-core `UNIT` tests and fuzz corpus replay (`TST-FUZ-08`) run under Linux Clang MSan to detect uninitialized memory reads.
- **Error-Path Coverage (`K-10`, `TST-SEC-07`)**: Protocol-core coverage is measured on every PR; full-project coverage is aggregated nightly.
- **Known Limitation**: Because 86 mandatory requirements are currently covered by only a single enabled test (`test-plan.md` §2.2), code reviews must verify that each such test's pass criteria cover every normative clause of its requirement.

---

## 5. Extended Testing Techniques for Unit and Deterministic Layers (Linked to `test-plan.md` §14)

To close blind spots in the existing `UNIT`, `CON`, `FLT`, `SIM`, and `FUZ` layers, the following five techniques are phased in (see [`test-plan.md`](../test/test-plan.md) §14 for priorities and adoption rules):

| Technique | Blind Spot Addressed | Target Modules and Concrete Scenarios | Recommended Tool · Cadence |
|---|---|---|---|
| **Differential Testing** | Semantic gap in `FUZ` (non-crashing parser misinterpretation) | Compare `http1_request_parser` and `http1_response_parser` against reference parsers (`llhttp`, `picohttpparser`, etc.) on identical inputs; verify 0 discrepancies in header, body-length, or chunk-boundary interpretation (smuggling vectors) | Reference parser harness · Phase 3 nightly |
| **Property-Based Testing** | State/operation combinations missed by manual boundary cases | (1) `timer_heap`: arbitrary add/cancel/reset sequence invariants; (2) `send_queue`: queued bytes <= cap and reserve/deduct sum conservation; (3) `stream_conn` & `stream_tls_transform`: 0 forbidden state transitions under arbitrary event sequences; (4) HTTP/WS `parse(serialize(m)) == m` round-trip | `RapidCheck` (with minimal counterexample shrinking) · Phases 1–3 PR/nightly |
| **Structure-Aware Fuzzing** | Depth limit of raw byte-mutation fuzzing in deep state machines | Mutate valid HTTP/1.1 and WebSocket grammars (duplicate headers, boundary chunk sequences, interleaved fragmented control frames) to exercise deep core and adapter branches | `libprotobuf-mutator` + libFuzzer · Phase 3 batch/nightly |
| **Stateless Model Checking** | Schedule-sensitivity of TSan and absence of TSan on Windows | Exhaustively explore atomic memory-ordering (`acquire`/`release`/`seq_cst`) bugs in `op_table` `CAS(pending->completed)`, `stop()` gate (`seq_cst`), `slot_table` generation tokens, and `post_queue` | `Relacy`, `CDSChecker` · Phase 1 weekly |
| **Automated Mutation Testing** | Assertion strength for the 86 single-test mandatory requirements and invariants outside `S-1`–`S-19` | Automatically mutate comparison operators (`<`<->`<=`), boundary constants (`±1`), and logical operators in protocol and runtime cores; measure Mutation Score and add unit tests for surviving mutants | `Mull` (LLVM-based) · Phases 1–4 weekly/pre-release |
