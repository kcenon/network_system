---
doc_id: "NET-PERF-002"
doc_title: "Benchmarks Guide"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "PERF"
---

# Benchmarks Guide

> **SSOT**: This document is the single source of truth for **network_system Benchmarks**.

> **Language:** **English** | [한국어](BENCHMARKS.kr.md)

## Overview

`network_system` v1.0.0 uses **in-tree, dependency-free C++20 benchmark harnesses** under [`tests/bench/`](../tests/bench/) instead of external Google Benchmark or `benchmarks/` targets. Both microbenchmark suites emit human-readable tables as well as `--json` output for automated CI regression checks.

## Benchmark Harnesses

| Target | Source | Measured Paths |
|---|---|---|
| `bench_runtime` | [`tests/bench/bench_runtime.cpp`](../tests/bench/bench_runtime.cpp) | `slot_table` token ops, `timer_heap` schedule/fire, OS backend (`kqueue`/`epoll`/`IOCP`) one-way P50/P99 latency, HTTP/1.1 parser, WebSocket RFC 6455 masked codec, RFC 7692 `permessage-deflate` |
| `bench_protocols` | [`tests/bench/bench_protocols.cpp`](../tests/bench/bench_protocols.cpp) | HTTP/2 HPACK encode/decode, sans-I/O `h2_connection` 4 KB duplex throughput, 5-byte LPM gRPC framing, RFC 1952 gRPC gzip codec, HTTP/3 QPACK encode/decode |

Additional end-to-end protocol facade and loopback validation suites live under [`tests/e2e/`](../tests/e2e/).

## Running Benchmarks Locally

Build and run both runtime and protocol harnesses using the root [`Makefile`](../Makefile):

```bash
make bench
```

To collect structured JSON metrics (as used in CI regression comparison):

```bash
make bench
./build/bench/bench_runtime --json > build/runtime.json
./build/bench/bench_protocols --json > build/protocols.json
```

## Published Baseline Results (`v1.1.0`, `2026-12-20`)

See the [Performance Baseline](performance/BASELINE.md) for the complete dataset. Key verified numbers (`darwin-arm64`, `-O2` / `-O3 -DNDEBUG`, commit `6cfb13a4`):

- `BM_TimerHeapScheduleFire`: `166.69 ns` (`-O2`) / `165.93 ns` (`-O3 -DNDEBUG`)
- `BM_SlotTableAllocLookupRelease`: `24.44 ns` / `24.21 ns`
- `BM_OsLoopOneWayP50` / `P99`: `1.58 us` / `1.75 us`
- `BM_Http1Parse1KB`: `283.99 ns` / `271.90 ns`
- `BM_WebSocketMaskedCodec1KB`: `264.34 ns` / `262.76 ns`
- `BM_H2HpackRoundtrip`: `1.07 us` / `1.15 us`
- `BM_H2Conn4KDuplex`: `1.90 us` / `1.91 us`
- `BM_GrpcFrame4KCodec`: `199.23 ns` / `196.39 ns`
- `BM_H3QpackRoundtrip`: `1.51 us` / `1.50 us`
- Loopback facade median throughput (64 B ping-pong): TCP `36,063 msg/s`, UDP `37,895 msg/s`, WebSocket `34,132 msg/s`

## Continuous Integration Workflows

- [`.github/workflows/benchmarks.yml`](../.github/workflows/benchmarks.yml): Runs `make bench` on pull requests and `main` pushes.
- [`.github/workflows/performance-regression.yml`](../.github/workflows/performance-regression.yml): Compares `bench_runtime --json` and `bench_protocols --json` against recorded thresholds.
- [`.github/workflows/network-load-tests.yml`](../.github/workflows/network-load-tests.yml): Executes sustained protocol load and E2E stress tests.

## See Also

- [Performance Baseline](performance/BASELINE.md)
- [PV Benchmark Report](design/plan/execution/pv-reports/bench-baseline.md)
- [Facade API Guide](FACADE_GUIDE.md)
