# Runtime & Protocol Performance Baseline (`ISS-099` / `WBS-5.23` / `REQ-PER-01`)

> Measurement date: 2026-12-07 | Platform: macOS arm64 (`Apple clang 21.0.0`, `-std=c++20 -O2`)  
> Harness: [`tests/bench/bench_runtime.cpp`](../../../../tests/bench/bench_runtime.cpp) (`make bench`)  
> Gate criterion: **0% performance regression tolerance** (confirmed user decision)

## Measured Baseline (`kqueue` Backend)

| Benchmark | Value | Unit | Notes |
|---|---:|---|---|
| `slot_table` insert/lookup/remove/reclaim | `31.39` | M ops/s | Includes generation token checks + deferred reclamation |
| `timer_heap` schedule + fire | `3.97` | M ops/s | 100,000 batch registrations and expirations |
| HTTP/1.1 response parser (`http1_response_parser`) | `1812.42` | MB/s | Includes 1 KiB body + header validation |
| WebSocket RFC 6455 masked send/receive (`ws_frame`) | `456.55` | MB/s | Includes OS CSPRNG masking + unmasking |
| `event_loop` + `kqueue` one-way latency (p50) | `2.12` | µs | 2,000 real-socket `stream_conn` round-trips |
| `event_loop` + `kqueue` one-way latency (p99) | `5.46` | µs | 2,000 real-socket `stream_conn` round-trips |

## CI Integration
- The `K-16 (Performance 0% Regression Gate REQ-PER-01)` job in the nightly workflow [`.github/workflows/ci-nightly.yml`](../../../../.github/workflows/ci-nightly.yml) runs `make bench` and collects JSON metrics.
