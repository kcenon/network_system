---
doc_id: "NET-GUID-057"
doc_title: "Product Requirements Document (PRD): `network_system`"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Product Requirements Document (PRD): `network_system`

> **Document Status**: Draft (2026-12-07). Product requirements specification authored from the research reports (`R1`–`R10`), first and second cross-verification reviews (`V1`, `V2`), and canonical requirements, architecture, security, and migration plans.
> **Canonical Sources**: The canonical sources for decisions, figures, and requirements are [`scope.md`](../charter/scope.md), [`plan/requirements/`](../requirements/index.md), [`plan/architecture/`](../architecture/README.md), [`plan/security/`](../security/security-plan.md), and [`plan/execution/`](../execution/roadmap.md). If this PRD diverges from those documents, the canonical sources take precedence.
> **Status (2026-12-07)**: All items in this document—`D1`–`D11`, `U-1`–`U-14`, the 10 open questions, `RISK-03`, and the performance regression criterion (0% regression allowed)—were **finalized via user Q&A on 2026-12-07**.

---

## 1. Product Overview and Background

### 1.1 Problem Statement

The legacy `kcenon/network_system` (`main` @ `784f226`) is built on top of the external `asio` library. The first-phase research (`R1`, `R2`, `R4`) and cross-verification review ([`summary.md`](../../reviews/v1-research/summary.md) §5) identified the following structural and security limitations:

1. **External `asio` Coupling and Leakage**: Public headers and build settings force downstream consumers (`messaging_system`, `file_trans_system`, `database_server`, etc.) to accumulate workarounds that directly include/link `asio` headers and propagate macros (`ASIO_STANDALONE`) (`[R4-C10]`, `[R4-C15]`, `[R4-C23]`).
2. **Defined but Unenforced Security and Resource Controls**: Send backpressure (`[R1-C161]`, `[R2-C88]`), idle session cleanup (`[R2-C91]`), rate limiting (`[R2-C90]`), connection count limits (`[R2-C89]`, `[R2-C49]`), and TLS configuration structs (`[R2-C77]`) exist in code but are never invoked or enforced.
3. **Critical Authentication and Encryption Gaps**: Plaintext is the default (`[R2-C82]`), `wss://` and `secure_ws_*` operate in plaintext (`[R2-C81]`, `[R2-C109]`), TLS clients lack hostname verification and SNI (`[R2-C79]`), and the QUIC client accepts all certificates without verification (`[R2-C80]`).
4. **Suspected Memory and Concurrency Defects**: Overlapping writes on a single connection (`pacs_system` carries a local patch `0001-serialize-tcp-socket-writes.patch` to work around this `[R4-C04]`, `[R4-C05]`), suspected stack variable access after a handshake timeout (`[R2-C116]`), and suspected integer overflow in WebSocket length calculation (`[R2-C114]`).
5. **Verification System Gaps**: Windows runs build-only CI without executing tests (`[R2-C67]`), and sanitizer, static analysis, and coverage failures do not block CI merges (`[R2-C68]`–`[R2-C70]`).

### 1.2 Product Goals

- **Complete Removal of `asio` Dependency (0 Occurrences)**: Enforce 0 `asio` includes and links across product targets, installed artifacts, and public headers (`TST-BLD-01`, `TST-BLD-02`, `TST-API-06`).
- **Ecosystem-Native Asynchronous Runtime**: Unify Linux (`epoll`), macOS (`kqueue`), and Windows (`IOCP`) behind a single abstraction, leveraging `common_system` (`Result<T>`, `ILogger`, `IExecutor`) and `thread_system`. (Confirmed under `D9`: conduct a design investigation first to extend `thread_system` itself with I/O multiplexing, timers, and serialized executors; if upstream extension is not feasible, fall back to a thin usage of `thread_base` + `thread_pool`.)
- **Effective Security Defaults and Resource Limits**: Bind every security control (`SC-01`–`SC-89`) to its configuration field, enforcement point (`CONTROL_POINT`), test, and documentation, and automatically verify effectiveness via CI mutation jobs (ADR-023).
- **Consumer-Centered Incremental Replacement**: Provide source compatibility at the public interface (`i_*`) level actually used by downstream consumers, and support phased migration via side-by-side packaging with the legacy module (ADR-045).

---

## 2. Target Consumers and Stakeholder Analysis

Static analysis of 12 downstream repositories ([`r04-downstream-consumers.md`](../../research/r04-downstream-consumers.md)) classifies actual consumers into 4 groups by dependency depth:

| Consumer Group | Target Repositories | Current API Layer Used | Key Migration Requirements & Constraints |
|---|---|---|---|
| **Group 1: Interface / Facade Consumers** | `database_server`, `messaging_system`, `common_game_server` | `facade/*`, `i_protocol_client/server`, `i_session`, `connection_observer` | `i_*` source compatibility (D5). `common_game_server` requires verifying fragment-boundary assumptions (`ASM-25`) and UDP wire behavior (`ASM-34`). If `messaging_system` uses `http_facade` as a server, it coexists until `J-1`. |
| **Group 2: Interface + Partial Internal/Session Consumers** | `pacs_system`, `dicom_viewer` (indirect) | `facade/*`, `interfaces/*`, `messaging_session` casts/aliases, `pacs_system` SOUP-006 patch | Medical-device SOUP change-control support (D6, `[R4-C104]`). Built-in per-connection write serialization removes the SOUP-006 patch. `dicom_viewer` migrates alongside/coordinated with `pacs_system`. |
| **Group 3: Concrete Class & Direct `asio` Consumers** | `pacs_bridge`, `file_trans_system` | `messaging_server/client`, `secure_messaging_client`, `http_client`, `thread_pool_interface`, direct `asio` socket passing, QUIC (default OFF) | Provide deprecated compatibility adapters for concrete classes (confirmed under D5) plus migration guide and `adopt_stream_socket` (ADR-047). `file_trans_system` QUIC follows the `J-3` gate decision. |
| **Group 4: Optional / Unused Repositories & Registry** | `monitoring_system` (default OFF), `vcpkg-registry`, (`database_system`, `logger_system`, `container_system` unused) | `vcpkg-registry` port definition, `monitoring_system` legacy `http_client`/`udp_client` | Register new vcpkg port first (Wave 0). Handle `monitoring_system` separately based on actual deployment status (`ASM-30`). |

---

## 3. Product Scope

### 3.1 First-Release Scope (MVP)

1. **Asynchronous Runtime Core**: OS multiplexing (`epoll`, `kqueue`, `IOCP`), per-connection serialization, single write queue with send/receive backpressure, monotonic-clock connection deadlines (connect, read idle, write stall, total idle, close wait), non-blocking name resolution, and safe shutdown/cancellation (`stop`, `close`, `abort`).
2. **TLS Transport Security**: OpenSSL 3.5 LTS or newer (3.5 / 4.0 / 4.1 supported, D3 recommendation), non-blocking BIO-pair `stream_tls_transform`, single `policy_compiler`, mandatory server certificate/hostname verification and SNI, plaintext rejection for `wss://`/`https://`/`use_ssl=true`, key-logging prevention (`SC-62`), and `secret_bytes`.
3. **Protocols (Pure I/O-Free Cores + Adapters)**: HTTP/1.1 client (parser, serializer, adapter), WebSocket client and server (handshake, frame codec, UTF-8, reassembly, Close handling, Origin allowlist).
4. **Public API & Compatibility Layer**: `kcenon::network` (`inline namespace abi`), `i_*` interface source compatibility, legacy-style creation path (`create_client(cfg)` — D11 recommendation) and new runtime-injected API (`create_client(cfg, rt)`), `adopt_stream_socket`, 4 `errc` error categories, and an install tree capable of coexisting with the legacy module.
5. **Tier-1 Platform Support**: Linux (GCC 13+, Clang 17+), macOS (AppleClang / system Clang), and **Windows 10/11+** (MSVC 2022+, Tier-1 support including test execution — confirmed under D4 & D8).

### 3.2 Post-Decision-Gate Scope (Post-MVP, ADR-025)

| Decision Gate | Target Feature | Trigger & Default Conclusion |
|---|---|---|
| **J-1** | HTTP/1.1 server, HTTP & WebSocket compression (`permessage-deflate`) | Decided after reviewing the `PV-42` corpus results. **Excluded** if unused by consumers; if used, implement server directly and use zlib/LZ4 with output caps for compression. |
| **J-2** | HTTP/2, gRPC | Opened only if consumer demand is confirmed (none found in current research). **Excluded** without demand; if needed, prioritize `nghttp2`. |
| **J-3** | QUIC | Check `ASM-30` (actual deployment). If undeployed, **excluded** without running `PV-29` (unblocks archiving the legacy repo); if deployed, evaluate OpenSSL QUIC. |
| **J-4** | DTLS | Opened only if consumer demand is confirmed (none currently). **Excluded** without demand; if needed, use OpenSSL DTLS 1.2. |

### 3.3 Explicit Exclusions (Removals)

- Plaintext HTTP/2 (`h2c`) and reliable UDP (`reliable_udp`)
- Unused `unified_*` concrete classes (note: consumer-used concrete classes `messaging_server`, `messaging_client`, `secure_messaging_client`, `http_client`, and `messaging_udp_client` receive deprecated compatibility adapters per confirmed D5)
- Constructors accepting `asio` sockets directly and any exposure of `asio` types in public headers
- Global initialization/shutdown (`network_system::initialize/shutdown`) and global `namespace network_system`
- Direct modification of the legacy `network_system` repository and absolute performance targets (only baseline-relative measurement and comparison are in scope; [`scope.md`](../charter/scope.md) §7)

---

## 4. Core User Scenarios and Compatibility Policy

![Public API, Compatibility Layer, and Runtime Architecture](../assets/diagrams/api-compat-layers.svg)

1. **Scenario A — Minimal-Diff Migration for Existing Interface Consumers**: Consumers such as `database_server`, `messaging_system`, and `pacs_system` keep `kcenon/network/facade/*` and `i_protocol_*` spellings while linking against the new package. However, they must review every row of the behavior-change catalog (`B-1`–`B-24`, `C-01`–`C-36`) before switching—covering removal of plaintext fallback on `use_ssl=true`, immediate error on saturation, callback exception isolation, and similar changes ([`migration.md`](../execution/migration.md) §6).
2. **Scenario B — Secure-by-Default Construction for New Services**: New code explicitly injects `execution_environment` and `runtime`, and passes `transport_security` (requiring explicit `plaintext()` to opt out of TLS) and a bind address as mandatory arguments (ADR-022, ADR-023).
3. **Scenario C — External Socket Adoption (`pacs_bridge`, etc.)**: Instead of passing `asio` sockets, consumers transfer OS native descriptors via `adopt_stream_socket` (ADR-047).
4. **Scenario D — Deterministic Unit & Simulation Testing**: Both consumers and library developers use caller-driven execution (`run_once`, `run_until_idle`), `sim_backend`, fake clocks, and fake resolvers to deterministically reproduce and test network protocols and timeouts with zero threads.

---

## 5. Release Criteria and Success Metrics

### 5.1 First-Release Gates (`G-1`–`G-11`)

The first-release tag is cut only when all 11 gates in [`security-plan.md`](../security/security-plan.md) §5.2 pass.

| Gate | Pass Condition |
|---|---|
| **G-1 ~ G-3** | Tests pass on all supported OSes (Linux/macOS/Windows) (`SC-72`), ASan+UBSan and TSan pass (`SC-67`), 0 new static analysis warnings (`SC-66`) |
| **G-4** | At least 600s (PR) / 72 hours (Phase 3) per fuzz target, 0 new crashes, no coverage regression (`SC-68`) |
| **G-5** | All 3 security-control linkage CI jobs (cross-check, mutation, config effectiveness) pass (`SC-64`) |
| **G-6** | 0 banned patterns, 0 excluded-protocol symbols, 0 occurrences of `SSL_CTX_set_keylog_callback` across installed artifacts, 0 test hooks/macros (`SC-49`, `61`, `73`, `85`) |
| **G-7 ~ G-8** | 0 unresolved medium-or-higher SCA vulnerabilities disclosed >60 days ago (`SC-78`); human review of allocation-failure injection (`TST-FLT-12`) results |
| **G-9 ~ G-11** | SBOM, Sigstore signatures, and SLSA provenance attached (`SC-76`, `77`); release notes include CVEs and behavior changes; threat model up to date |

### 5.2 Consumer Migration Completion & Legacy Repository Archival Criteria (`P-6`)

- Every consumer must complete all 5 stages of [`migration.md`](../execution/migration.md) §4.3 (Pre-Check -> Build Switch -> Source & Behavior Verification -> 7 consecutive nightly passes in parallel legacy/new operation + 1 consumer release -> Legacy dependency removal).
- In the performance comparison table against the legacy module (`WBS-5.23`), all metrics—throughput, latency (p99), and memory—must be **equal or better (0% regression allowed, confirmed 2026-12-07)**.
- The legacy repository may be archived (`WBS-6.15`) only after the conclusions for decision gates `J-1` and `J-3` (`WBS-J1.4`, `WBS-J3.5`) are completed.

---

## 6. Pre-Kickoff User Decisions (Open Decisions)

Before starting implementation (Phase 0 `P-0`), the user must finalize the key decisions below. The complete catalog and impact scope are compiled in [`README.md`](../../../README.md) §4.

1. **D9 (`thread_system` Scope)**: Whether to accept thin coupling using only the thread wrapper (`thread_base`) and blocking pool, or pursue upstream extension of `thread_system`.
2. **D10 / U-13 / U-7 (Compatibility-Layer Security Defaults)**: Whether to accept keeping plaintext default and all-interface binding on legacy-style APIs (`AR-02`, `AR-04` ratification condition).
3. **D11 / U-12 (Legacy-Style Last-Handle Release)**: Whether to accept process termination on self-callback last-handle release or reaper-thread cycle (`F1`/`F3`, remotely triggerable `TH-53`) (`AR-10` ratification condition).
4. **D1–D8 and U-1–U-14**: Repository structure (new repository), OpenSSL 3.5 LTS floor, Windows Tier-1 support, compatibility level (`i_*`), SOUP regulatory support, target design scale (provisional 10k connections), FIPS, revocation checking, key logging, direct implementation (`U-8`), and performance regression tolerance.

---

## 7. Roadmap and Effort Overview

- **Total Tasks**: 220 (`WBS-0.1`–`WBS-6.17`, `WBS-J1.1`–`WBS-J4.3`)
- **Total Effort Range**: **197.3–490.6 person-weeks** (**170.9–417.6 person-weeks** excluding post-decision-gate items; [`traceability.md`](../execution/traceability.md) Table 4)
- **Critical Path**: **47.1–110.8 person-weeks** (sum of effort, not calendar duration; [`roadmap.md`](../execution/roadmap.md) §11)
- **Estimation Limits**: 81 tasks lack code-backed effort evidence and will be re-estimated in `WBS-0.96` following Phase 0 prototype measurements (`WBS-0.24`, `0.29`, `0.41`).
