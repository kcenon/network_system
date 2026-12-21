---
doc_id: "NET-PERF-008"
doc_title: "Performance Baseline"
doc_version: "1.1.0"
doc_date: "2026-12-20"
doc_status: "Released"
project: "network_system"
category: "PERF"
---

# Performance Baseline

> **SSOT**: This document is the single source of truth for **network_system v1.0.0 Performance Baselines**.

> **Language:** **English** | [한국어](BASELINE.kr.md)

## Overview

All baselines below reflect the **Zero-Asio Generation 2** runtime (`KCENON_NETWORK_GENERATION == 2`) using native OS event loops (`kqueue` / `epoll` / `IOCP`), in-tree HTTP/WebSocket/HTTP2/gRPC/HTTP3 codecs, and OpenSSL 3.5+ (`KCENON_NETWORK_ENABLE_TLS=ON`).

## 1. Runtime & Protocol Microbenchmark Baseline (v1.1.0, `2026-12-20`)

### Environment

- **Commit**: `6cfb13a4` (PR `#1241`, refreshing Tier 0–3 optimizations from `2a42834d` vs `1e025c97`/`31978e9`)
- **Platform**: Apple M1 (`darwin-arm64`), macOS 27.2.1
- **Compiler & TLS**: Apple Clang 21.0.0 (`-O2` and `-O3 -DNDEBUG`), `kqueue` backend, OpenSSL 3.5.9
- **Protocol**: 1 warmup run + 5 measured rounds per configuration (median reported)
- **Harnesses**: [`tests/bench/bench_runtime.cpp`](../../tests/bench/bench_runtime.cpp) and [`tests/bench/bench_protocols.cpp`](../../tests/bench/bench_protocols.cpp)

### Post-Tier-3 Microbenchmark Results

| Benchmark | `-O2` | `-O3 -DNDEBUG` | Scope |
|---|---|---|---|
| `BM_TimerHeapScheduleFire` | `166.69 ns` | `165.93 ns` | `timer_heap` schedule + fire latency |
| `BM_SlotTableAllocLookupRelease` | `24.44 ns` | `24.21 ns` | `slot_table` token insert, lookup, remove, deferred reclaim |
| `BM_OsLoopOneWayP50` | `1.58 us` | `1.58 us` | OS event loop (`kqueue`) one-way wake P50 latency |
| `BM_OsLoopOneWayP99` | `1.75 us` | `1.75 us` | OS event loop (`kqueue`) one-way wake P99 latency |
| `BM_Http1Parse1KB` | `283.99 ns` | `271.90 ns` | HTTP/1.1 zero-copy parser (1 KB payload) |
| `BM_WebSocketMaskedCodec1KB` | `264.34 ns` | `262.76 ns` | RFC 6455 masked frame encode/decode (1 KB) |
| `BM_WsDeflate4KCodec` | `10.25 us` | `10.23 us` | RFC 7692 `permessage-deflate` in-tree codec (4 KB) |
| `BM_H2HpackRoundtrip` | `1.07 us` | `1.15 us` | RFC 7541 HPACK header-block encode/decode |
| `BM_H2Conn4KDuplex` | `1.90 us` | `1.91 us` | Sans-I/O HTTP/2 client-server 4 KB duplex round-trip |
| `BM_GrpcFrame4KCodec` | `199.23 ns` | `196.39 ns` | 5-byte LPM gRPC frame codec (4 KB) |
| `BM_GrpcGzip4KCodec` | `30.92 us` | `30.86 us` | In-tree RFC 1952 gzip codec for gRPC (4 KB) |
| `BM_H3QpackRoundtrip` | `1.51 us` | `1.50 us` | RFC 9204 QPACK header encode/decode |

Comparison against baseline `2a42834d`: **0 regressions, 12 neutral**.

### Optimization Delta Highlights (PR `#1239`, `5b442c85` -> Optimized)

| Benchmark | Before (`5b442c85`) | Optimized | Improvement |
|---|---|---|---|
| `BM_TimerHeapScheduleFire` | `31.40 us` | `167.07 ns` | `-99.5%` |
| `BM_WebSocketMaskedCodec1KB` | `1.67 us` | `255.98 ns` | `-84.6%` |
| `BM_H2HpackRoundtrip` | `2.55 us` | `1.06 us` | `-58.5%` |
| `BM_H2Conn4KDuplex` | `4.51 us` | `1.91 us` | `-57.6%` |
| `BM_OsLoopOneWayP99` | `3.79 us` | `1.79 us` | `-52.7%` |
| `BM_Http1Parse1KB` | `340.82 ns` | `282.62 ns` | `-17.1%` |
| `BM_OsLoopOneWayP50` | `1.88 us` | `1.58 us` | `-15.5%` |

## 2. Loopback Facade Revalidation

Measured under `-DKCENON_NETWORK_STRICT_DEPS=ON -DCMAKE_BUILD_TYPE=Release` (`-O2 -DNDEBUG`) on `darwin-arm64` with 64 B ping-pong payloads (100 warmup + 1,000 echo round-trips, 3-run median):

| Protocol Facade | Throughput | P50 Latency | P95 Latency | P99 Latency | Peak RSS |
|---|---|---|---|---|---|
| TCP (`tcp_facade`) | `36,063 msg/s` | `0.028 ms` | `0.033 ms` | `0.041 ms` | `2.44 MB` |
| UDP (`udp_facade`) | `37,895 msg/s` | `0.026 ms` | `0.032 ms` | `0.039 ms` | `2.73 MB` |
| WebSocket (`websocket_facade`) | `34,132 msg/s` | `0.029 ms` | `0.036 ms` | `0.042 ms` | `3.00 MB` |

## 3. Verification Matrix Status

| Matrix Profile | Result | Notes |
|---|---|---|
| Static + TLS + Examples | `16/16` CTest suites pass | Full protocol + example targets |
| Shared + TLS | `16/16` CTest suites pass | Shared libraries (`BUILD_SHARED_LIBS=ON`) |
| Standalone (`STRICT_DEPS=OFF`) | `16/16` CTest suites pass | Self-contained build |
| ASan + UBSan | `16/16` CTest suites pass | 0 findings + `4/4` PV checks |
| TSan | `16/16` CTest suites pass | 0 data races |
| `NO_TLS` (`ENABLE_TLS=OFF`) | `13/13` non-TLS suites pass | Plaintext TCP/UDP/HTTP1/WS + codecs |
| Install + Downstream Consumer | `2/2` pass | CMake `find_package` + `pkg-config` |

## 4. Reproducing These Measurements

Run the in-tree runtime and protocol benchmark harnesses via `Makefile`:

```bash
make bench
```

Or compile and invoke JSON output directly for regression comparison (as executed by [`.github/workflows/performance-regression.yml`](../../.github/workflows/performance-regression.yml) and [`.github/workflows/benchmarks.yml`](../../.github/workflows/benchmarks.yml)):

```bash
./build/bench/bench_runtime --json
./build/bench/bench_protocols --json
```

See also [Benchmarks Guide](../BENCHMARKS.md) and [PV Benchmark Report](../design/plan/execution/pv-reports/bench-baseline.md).
