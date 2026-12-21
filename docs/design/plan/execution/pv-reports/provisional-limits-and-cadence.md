---
doc_id: "NET-GUID-041"
doc_title: "Phase 0 Provisional Limits and Security Review Cadence Confirmation Record (`ISS-021`, `ISS-027`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Phase 0 Provisional Limits and Security Review Cadence Confirmation Record (`ISS-021`, `ISS-027`)

> **Basis**: `WBS-0.17` (`ISS-021`), `WBS-0.23` (`ISS-027`), `REQ-SEC-04`, `security-plan.md` §6.  
> **Confirmation Date**: 2026-12-07

## 1. Write-Stall Deadline Provisional Defaults (`ISS-021` / `WBS-0.17` / `REQ-SEC-04` Row 38)

| Item | Provisional Default | Configurable | Basis & Notes |
|------|---------------------|--------------|---------------|
| Write-stall deadline (`write_stall_timeout`) | **30 s (30,000 ms)** | Configurable via runtime/connection options | Balances blocking Slowloris/Slow Read attacks against tolerating legitimate slow WAN links; re-verified in `WBS-0.19` confirmation measurements |
| Read-idle deadline (`read_idle_timeout`) | **60 s (60,000 ms)** | Configurable via options | Upper bound on resource occupancy by idle connections |
| Connection establishment deadline (`connect_timeout`) | **10 s (10,000 ms)** | Configurable via options | Upper bound on asynchronous connect response delay |
| TLS handshake deadline (`handshake_timeout`) | **10 s (10,000 ms)** | Configurable via options | Prevents CPU-asymmetric handshake exhaustion (`R-10`) |
| Send queue upper bound (`max_send_queue_bytes`) | **1 MiB (1,048,576 B)** | Configurable via options | Per-connection backpressure upper bound (`ADR-006`) |
| Control-frame queue upper bound (`K_max`) | **64 KiB (65,536 B)** | Configurable via options | Separate budget for control frames such as Close/Pong (`ADR-006` §1-1) |

## 2. Security Plan §6 Operational & Review Cadence Confirmation (`ISS-027` / `WBS-0.23`)

| Activity | Confirmed Cadence | Owner / Automation | Notes |
|----------|-------------------|--------------------|-------|
| Vulnerability & dependency scan (OpenSSL, common_system, thread_system) | **Weekly (every Monday 00:00 UTC) + on dependency-changing PRs** | CI (`K-13`, `K-14`) | Automatically opens an issue upon CVE detection |
| Batch fuzzing (HTTP/1.1, WebSocket, TLS BIO) | **3,600 s every 6 hours (600 s per target on PRs)** | CI (`K-11`) | Complies with `SC-68` |
| Multi-version OpenSSL compatibility & conformance (`tlsfuzzer`/Autobahn) | **Nightly (daily) + on protocol/TLS PRs** | CI (`K-15`, `K-21`) | Verified across 3 versions: 3.5 / 4.0 / 4.1 |
| TLS session ticket key rotation (`U-5`) | **7 days (provisional, confirmed 2026-12-07)** | Runtime ticket key management | Implemented in `WBS-2.5` |
| Threat model (`threat-model.md`) review | **Every minor release or upon adding public APIs/protocols** | Security & architecture leads | `WBS-5.12` |
