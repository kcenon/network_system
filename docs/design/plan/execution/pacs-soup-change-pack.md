---
doc_id: "NET-SECU-002"
doc_title: "`pacs_system` SOUP Change Evidence Package (`ISS-183`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "SECU"
---

# `pacs_system` SOUP Change Evidence Package (`ISS-183`)

- **Issue / WBS**: `ISS-183` (`WBS-5.21`)
- **Traceability**: `REQ-MIG-07`, `REQ-MIG-08`, `REQ-MIG-16`, `ASM-27`, `D6`
- **Target Consumer**: `pacs_system` (medical imaging / DICOM platform, IEC 62304 SOUP lifecycle)
- **SOUP Item**: `kcenon_network` `1.0.0` (replacing legacy `asio`-based `network_system`)
- **Date**: 2026-12-07

## 1. Consolidated Behavior-Change Catalog

| Area | Legacy (`asio`-based) | New (`kcenon_network` `1.0.0`) | Impact on `pacs_system` |
|------|-----------------------|--------------------------------|-------------------------|
| Event loop & I/O | `asio::io_context` | Native `kqueue` / `epoll` / `IOCP` 5-phase `event_loop` with generational `slot_table` | Eliminates `asio` SOUP dependency; deterministic teardown via `callback_gate` |
| Backpressure | Unbounded or caller-managed buffers | Bounded `send_queue` (1 MiB data default + 64 KiB `K_max` control budget), non-blocking `error_code::backpressure_saturated` | Prevents OOM under slow DICOM/HTTP peers; requires handling `backpressure_saturated` |
| Stalled peers | Indefinite write wait unless manually timed out | 30s write-stall deadline & 60s read-idle timeout (`REQ-SEC-12`, zero values rejected) | Protects worker capacity against stalled clinical workstations |
| TLS engine | `asio::ssl::stream` | OpenSSL 3.5+ / 4.x memory BIO-pair (`tls_bio_engine` + `tls_stream_conn`), TLS 1.2/1.3 only, `SSLKEYLOGFILE` rejected | Verified on both OpenSSL 3.5.9 and 4.1.0; zero OpenSSL headers in public API |
| Public API & ABI | Legacy concrete classes + mixed headers | 20 standalone public headers in `kcenon::network::abi`, legacy mixing `#error` guard (`ADR-045`), `D5` `[[deprecated]]` adapters | Staged migration supported without symbol collision |

## 2. Verification Evidence Summary

All local verification gates pass with **0 compiler warnings (`-Wall -Wextra -Wpedantic`)**, **0 ASan/UBSan findings**, and **0 traceability warnings**:

| Verification Category | Command / Target | Evidence Result |
|-----------------------|------------------|-----------------|
| Public Header Hygiene (`TST-BLD-02`) | `make check-headers` | 20/20 standalone C++20 headers compile cleanly; 0 forbidden (`asio`/OpenSSL/OS) includes; legacy mixing guard `#error` verified |
| CI & Static Gates (`TST-BLD-11..18`, `TST-SEC-09`) | `make check-ci`, `make check-gates` | 3 workflows checked (0 failure-swallowing patterns); 0 banned APIs; 0 excluded protocol symbols; 4-way version consistency (`1.0.0`) |
| Pre-Verification Prototypes (`PV-01..03, 06, 10`) | `make test-pv` | Monotonic/fake clock, seeded `sim_backend`, `kqueue`, `callback_gate` PASS under ASan+UBSan |
| Core, Transport & Protocol Suites | `make test-core`, `test-transport`, `test-protocol`, `test-api` | `slot_table`, `timer_heap`, `send_queue`, 5-phase `event_loop`, `stream_conn`, `listener`, `datagram_sock`, HTTP/1.1, WebSocket RFC 6455, TLS/No-TLS API compat PASS |
| Dual-OpenSSL TLS 1.3 + HTTPS/WSS | `make test-tls` | Real-socket TLS 1.3 handshake, HTTPS, WSS, `close_notify`, handshake timeout PASS on **both OpenSSL 3.5.9 and OpenSSL 4.1.0** |
| Fuzzing & Corpus Regression (`TST-FUZ-08`) | `make test-fuzz` | 4,021 deterministic HTTP/1.1 + WebSocket mutations PASS under ASan+UBSan |
| OOM Fault Injection & Soak (`TST-FLT-12`, `ISS-176`) | `make test-fault` | 12 injected `std::bad_alloc` triggers (0 invariant breaks after fixing `DEF-OOM-01..03`), 2,000+ churn cycles, 100 real-socket cycles with 0 FD/slot/timer leaks |
| Traceability Audit | `make check-docs` | 292 REQ (211 Mandatory), 220 ISS, 229/229 TST, 89/89 SC, 45 PV, 0 cycles, 0 warnings |

## 3. Known Defects & Residual Risks

- **Known Defects Register**: see `docs/plan/execution/known-defects-soup.md` (`ISS-170`, `D6`).
- **Allocation-Failure Review (`G-8`)**: see `docs/plan/execution/g8-alloc-failure-review.md` (`DEF-OOM-01..03` fixed and verified; independent second-reviewer sign-off pending release PR).
- **Cross-Platform CI (`K-01`–`K-20`)**: Linux GCC/Clang (ASan/TSan/Release/No-TLS) and Windows MSVC (`_WIN32_WINNT=0x0A00`) workflows are authored in `.github/workflows/` and require remote GitHub Actions execution prior to production tagging.
- **Performance Regression Baseline (`REQ-PER-01`)**: `make bench` provides `-O2` microbenchmarks; final 0% regression sign-off requires side-by-side execution against legacy `network_system` on reference hardware.

## 4. `pacs_system` Owner Sign-Off Checklist

- [ ] Review consolidated behavior-change catalog (§1) and `migration-guide.md`.
- [ ] Review `known-defects-soup.md` and `g8-alloc-failure-review.md` for IEC 62304 anomaly evaluation.
- [ ] Confirm remote CI (`K-01`–`K-20`) and CycloneDX SBOM artifact (`ci-weekly.yml`) pass on release tag `v1.0.0`.
- [ ] Record SOUP version update (`kcenon_network 1.0.0`) in `pacs_system` Software Configuration Management (SCM) log.
