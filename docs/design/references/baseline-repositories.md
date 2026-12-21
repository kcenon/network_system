---
doc_id: "NET-PERF-034"
doc_title: "Baseline Repositories and Commit List (`baseline-repositories`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "PERF"
---

# Baseline Repositories and Commit List (`baseline-repositories`)

> **Canonical Sources**: [`plan/charter/scope.md`](../plan/charter/scope.md) Section 2, [`research/r03-thread-system-common-system.md`](../research/r03-thread-system-common-system.md) Section 1.1, [`research/r04-downstream-consumers.md`](../research/r04-downstream-consumers.md) Section 1, [`README.md`](../../README.md) Section 6.
> **Note**: Actual repository clones and plain-text RFC copies resided in a volatile temporary directory (`/private/tmp/claude-501/...`) during the research sessions and are not included in this repository. Checking out the pinned commit SHAs below reproduces the exact same source trees.

---

## 1. Provider and Core Ecosystem Repositories (3)

| Target | Role | Baseline Commit / Branch | Referencing Research Docs | Notes & Reproduction Details |
|---|---|---|---|---|
| `kcenon/network_system` | Target provider to replace | `main` @ `784f2260d379879e8e41db7d41b66efb54eb50a2` (2026-10-11) | [`r01`](../research/r01-existing-asio-coupling.md), [`r02`](../research/r02-existing-api-tests-security.md), [`r04`](../research/r04-downstream-consumers.md) | `main` is used as baseline because `develop` (`cf755691`) lags behind `main`. Version `0.1.1` per `CMakeLists.txt` |
| `thread_system` | Concurrency ecosystem | `b06b66df` (inspected via `git show b06b66df:<path>`) | [`r03`](../research/r03-thread-system-common-system.md) | Read-only inspection of local working copy (`/Users/raphael/Sources/thread_system`). Sits on unmerged fix branches (`fix/773`–`fix/776`) 2 commits ahead of `develop` (`8cbb9460`). Baseline re-verification required before implementation starts (`WBS-0.32`, `PV-09`) |
| `common_system` | Common result, error, and interface types | `9edf2e5b91461353c296821e33fff1df4a2395e2` (2026-11-09) | [`r03`](../research/r03-thread-system-common-system.md), [`r04`](../research/r04-downstream-consumers.md) | Baseline for `Result<T>`, `VoidResult`, `error_info`, `ILogger`, and `IExecutor` |

---

## 2. Downstream Consumer and Registry Repositories (12)

Based on the latest commit on each repository's default branch as of 2026-12-06 ([`r04-downstream-consumers.md`](../research/r04-downstream-consumers.md) Sections 1 and 2.1).

| Repository | Baseline SHA | `network_system` Dependency | Usage Layer Summary |
|---|---|---|---|
| `pacs_system` | `047a8c1` | Required (`SOUP-006` patch applied) | `facade` + `interfaces` + `messaging_session` cast/alias |
| `messaging_system` | `2f19c99` | Optional (default ON) | `facade` + `i_protocol_client` + `connection_observer` (`PIMPL`) |
| `file_trans_system` | `14e384c` | Required (forced ON) | Concrete classes `messaging_server/client`, `QUIC` (default OFF), `http_client`, thread pool |
| `monitoring_system` | `abc366b` | Optional (default OFF) | Concrete classes `http_client`, `udp_client` (legacy namespace) |
| `pacs_bridge` | `7f42911` | Indirect in non-standalone builds | Concrete classes `messaging_client`, `secure_messaging_client`, `messaging_session` + asio socket forwarding |
| `database_server` | `cbe6b74` | Required | `facade` + `i_protocol_server` + `i_session` |
| `common_game_server` | `6c2c1a4` | Required (`FetchContent`, `main`) | `facade` (TCP/UDP/WebSocket) + `interfaces` + `connection_observer` |
| `dicom_viewer` | `0fd0eb3` | Indirect (static library name) | No code includes (links `NetworkSystem` static library via `pacs_system`) |
| `vcpkg-registry` | `6ad6c4b` | Holds port definition | `kcenon-network-system` port and e2e tests |
| `database_system` | `6e94695` | None | Unused in code and build files |
| `logger_system` | `8d391d6` | None | Unused in code and build files |
| `container_system` | `888fcaa` | None | Unused in code and build files |

---

## 3. Notes on Reproduction and Updates

1. **Limitation of Shallow Clones**: Historical `network_system` commits pinned by consumers (e.g., `pacs_system` `093691d9`, `file_trans_system` `52d4947e`, `database_server` `1876675d`) were not present in shallow clones and could not be inspected (`r04` Section 1.2).
2. **Pre-Migration Re-Extraction (`WBS-5.24`)**: Because consumer code may change between the research baseline commit and actual consumer migration (Phase 6), re-extract the corpus (`PV-42`) and build matrix (`REQ-MIG-15`) from the latest commit on each consumer's default branch immediately prior to migration ([`migration.md`](../plan/execution/migration.md) Section 4.1, Item 7).
3. **Local-Code-Only Research Documents**: [`r01`](../research/r01-existing-asio-coupling.md), [`r03`](../research/r03-thread-system-common-system.md), and [`r04`](../research/r04-downstream-consumers.md) were authored solely by reading local source code from the baseline repositories above, with no external web sources.
