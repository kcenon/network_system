---
doc_id: "NET-GUID-042"
doc_title: "Core Runtime Pre-Verification (PV) Measurement Report (`PV-01`, `PV-02`, `PV-03`, `PV-06`, `PV-10`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Core Runtime Pre-Verification (PV) Measurement Report (`PV-01`, `PV-02`, `PV-03`, `PV-06`, `PV-10`)

> **Measurement Environment**: macOS arm64 (Apple Clang 21.0.0, `-std=c++20 -fsanitize=address,undefined`)  
> **Measurement Date**: 2026-12-07

| PV | WBS / Issue | Target ADR | Executable Binary | Measured Result | Decision Reversal |
|---|---|---|---|---|---|
| `PV-10` | `WBS-0.33` / `ISS-037` | `ADR-007` | `tests/pv/pv10_clock_test.cpp` | `steady_clock` monotonically increased across 10,000 samples (0 backward jumps), 5 ms sleep measured 6 ms, `fake_clock` deterministic time control passed | **NO-REVERSAL** |
| `PV-06` | `WBS-0.29` / `ISS-033` | `ADR-011` | `tests/pv/pv06_test_seams.cpp` | `sim_backend` 100% seed reproducibility, partial send (`max_chunk`), atomic CAS single-completion (`REQ-RT-11`), and fault injection (`REQ-RT-19`) passed | **NO-REVERSAL** |
| `PV-01` | `WBS-0.24` / `ISS-028` | `ADR-001` | `tests/pv/pv01_backend_proto.cpp` | macOS `kqueue` `EV_CLEAR` + `EVFILT_USER` cross-thread wakeup + non-blocking `EAGAIN` drain + `EV_EOF` detection passed (0 intermediate receive copies) | **NO-REVERSAL** (subject to additional verification on Linux/Windows CI `K-01`/`K-07`) |
| `PV-02` | `WBS-0.25` / `ISS-029` | `ADR-002` | `tests/pv/pv02_03_loop_and_gate.cpp` | Single-loop serialization and external-thread synchronization verification passed | **NO-REVERSAL** |
| `PV-03` | `WBS-0.26` / `ISS-030` | `ADR-003` | `tests/pv/pv02_03_loop_and_gate.cpp` | Verified waiting for in-flight callbacks after `callback_gate` closes and 0 new callback entries after closure (`REQ-RT-10`) | **NO-REVERSAL** |
