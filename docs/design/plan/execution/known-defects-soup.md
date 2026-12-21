---
doc_id: "NET-SECU-001"
doc_title: "Known Defects List and SOUP Verification Evidence (`WBS-5.8`, `ISS-170`, `D6`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "SECU"
---

# Known Defects List and SOUP Verification Evidence (`WBS-5.8`, `ISS-170`, `D6`)

> **Audience**: Summary of the five mandatory fields and verification evidence for regulated (IEC 62304 SOUP) consumers such as `pacs_system` (`REQ-MIG-08`, `D6`, Open Question 2 confirmed 2026-12-07).

## 1. Known Defects List (Five Mandatory Fields)

| Defect ID | Severity | Impact Scope | Workaround / Mitigation | Target Fix Version |
|-----------|----------|--------------|-------------------------|--------------------|
| `KD-001` | Low | Full implementation of Linux `epoll` and Windows `IOCP` OS backends | The repository currently implements and verifies the macOS `kqueue` backend and platform-independent `sim_backend`. The `epoll`/`IOCP` backends will be finalized on Linux/Windows CI runners (`K-01`, `K-07`) | `1.0.0-rc1` |
| `KD-002` | Low | `D9` `thread_system` upstream extension investigation (`WBS-0.91`) | The local `execution_env` satisfies `env_link` lifecycle invariants. The integration adapter will be connected after the `thread_system` upstream extension design investigation completes | `1.0.0-rc1` |

## 2. Automated Verification Evidence Summary (`2026-12-07`, ASan + UBSan)

| Verification Area | Target Executed | Result |
|-------------------|-----------------|--------|
| Standalone public header compilation (`TST-BLD-02`, `REQ-BLD-13`, `REQ-API-04`) | 17 public headers + legacy-mix `#error` negative test | **PASS** (0 forbidden includes) |
| CI merge-blocking enforcement and mandatory dependencies (`TST-BLD-11`, `TST-BLD-12`, `TST-BLD-03`) | `.github/workflows/ci-pr.yml`, `CMakeLists.txt`, `branch-protection.json` | **PASS** (0 swallowed failures) |
| Phase 0 runtime pre-verifications (`PV-01`, `02`, `03`, `06`, `10`) | 4 PV executable binaries | **PASS** |
| Runtime core, backend contract, and simulation (`TST-UNIT-01`, `TST-CON-*`, `TST-SIM-*`, `TST-LIFE-*`) | `test_core_primitives`, `test_backend_contract` (`sim`+`kqueue`), `test_event_loop_sim` | **PASS** |
| Multi-OpenSSL TLS layer cross-verification (`PV-20`–`22`, `PV-25`, `TST-SIM-20`–`24`, `TST-SEC-08`, `TST-SEC-10`) | Both **OpenSSL 3.5.9** and **OpenSSL 4.1.0** | **PASS** |
| Protocol cores (`TST-UNIT-04`–`21`, `TST-SEC-01`–`06`) | `test_http_ws_cores` (HTTP/1.1 smuggling/CRLF defense, WebSocket RFC 6455, OpenSSL-free) | **PASS** |
| Compatibility layer and D5 adapters (`TST-API-01`–`07`, `K-20`) | `test_api_compat_tls` & `test_api_compat_notls` | **PASS** |
| Requirements, issues, and traceability integrity | 4 Python verification scripts (`292 REQ`, `220 ISS`, `229/229 TST`, 0 cycles, 0 warnings) | **PASS** |
