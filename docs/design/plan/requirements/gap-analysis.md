---
doc_id: "NET-GUID-053"
doc_title: "Gap Index"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# Gap Index

> Status: Mechanically extracted from Section 1 (Gaps) of the four requirement documents. If this index differs from a source document, the source document is authoritative.
> Supporting evidence claims and "current state" details reside in the source documents.

## 1. Meaning of a Gap

A gap is a missing capability that must be built when constructing the new module. There are three kinds:

1. **Capabilities previously provided by `asio`.** Removing `asio` requires building or replacing them directly — e.g., event loop, multiplexing backends, timers, name resolution, and TLS stream wrappers.
2. **Capabilities absent from `thread_system` and `common_system`.** For example, I/O multiplexing: `thread_system` provides task execution, not OS I/O readiness/completion notifications.
3. **Capabilities absent from legacy `network_system`, or defined without enforcement.** Examples include send backpressure enforcement, idle session reaping, and hostname verification. First-round cross-verification confirmed that "defined", "has a call path", and "actually enforced" are distinct facts (`../../reviews/v1-research/summary.md` §3).

Closing the third kind of gap is counted as "new work", not "compatibility preservation" (`../../meta/plan-conventions.md` §6).

## 2. Relationship Between Gaps and Requirements

Each requirement lists related gap identifiers on its "Related" line. Multiple requirements may reference a single gap. Whether any gap has no associated requirement is audited during plan verification (`../../reviews/v2-plan/`).

## 3. Index

<!-- INDEX START -->

### Count by Area

| Area | Gap Count |
|------|----------:|
| `RT` | 11 |
| `IO` | 10 |
| `TMR` | 4 |
| `BUF` | 6 |
| `API` | 13 |
| `MIG` | 10 |
| `TLS` | 8 |
| `PRT` | 10 |
| `SEC` | 10 |
| `TST` | 10 |
| `BLD` | 9 |
| `OBS` | 4 |
| Total | 105 |

### `runtime.md`

| ID | Gap |
|----|-----|
| `GAP-RT-01` | I/O event loop, completion handler dispatch, work posting (`post`), and a keep-alive mechanism when idle |
| `GAP-RT-02` | Mechanism to wake a waiting loop from another thread |
| `GAP-RT-03` | Architecture where thread count does not scale with component count |
| `GAP-RT-04` | Per-connection serialization of read, write, and close (strand equivalent) |
| `GAP-RT-05` | Contract for per-connection callback serialization, ordering, and re-entrancy rules |
| `GAP-RT-06` | Behavior of `stop` called from inside a callback |
| `GAP-RT-07` | Clean shutdown and destruction ordering without workarounds |
| `GAP-RT-08` | Guarantee of "no callbacks after `stop` returns" |
| `GAP-RT-09` | Handling of exceptions thrown by pool jobs |
| `GAP-RT-10` | Stop and restart semantics |
| `GAP-RT-11` | Pool-less single-threaded execution, clock injection, and syscall layer injection |
| `GAP-IO-01` | Platform-specific multiplexing backends (epoll, kqueue, IOCP, etc.) |
| `GAP-IO-02` | Socket, acceptor, endpoint, and address types |
| `GAP-IO-03` | Platform handling of asynchronous connect and accept |
| `GAP-IO-04` | fd/handle lifetime: late events for closed fds, `close` errors, and pending operations on close |
| `GAP-IO-05` | Process-level pitfalls: SIGPIPE, EINTR, close-on-exec, fork |
| `GAP-IO-06` | Name resolution |
| `GAP-IO-07` | Synchronous blocking I/O inside the library |
| `GAP-IO-08` | Applying socket options |
| `GAP-IO-09` | Graceful close that flushes pending writes before closing |
| `GAP-IO-10` | Entry point to adopt an already-open socket |
| `GAP-TMR-01` | Cancellable timers that do not occupy worker threads |
| `GAP-TMR-02` | Per-connection deadlines (connect, read, write, idle) |
| `GAP-TMR-03` | Blocking waits used instead of timers |
| `GAP-TMR-04` | Rearmable timer supply (QUIC, DTLS) |
| `GAP-BUF-01` | Single write path and write queue per connection |
| `GAP-BUF-02` | Limit on pending send bytes |
| `GAP-BUF-03` | Byte-based limit on the receive queue |
| `GAP-BUF-04` | Upper bound on connection count |
| `GAP-BUF-05` | Backpressure independent of pool queues |
| `GAP-BUF-06` | Byte buffer ownership and partial-write handling |

### `api-migration.md`

| ID | Gap |
|----|-----|
| `GAP-API-01` | The implementation does not honor the send contract documented in the public headers |
| `GAP-API-02` | Callback execution rules have gaps |
| `GAP-API-03` | Shutdown and lifetime contracts are missing or contradict the implementation |
| `GAP-API-04` | Public headers and installed internal headers expose asio types |
| `GAP-API-05` | The boundary of the public surface is undefined |
| `GAP-API-06` | Facade return types and start behavior diverge from consumer assumptions |
| `GAP-API-07` | Per-session callbacks cannot be attached through the public interface |
| `GAP-API-08` | The contract for consumer-implemented interfaces is undefined |
| `GAP-API-09` | The only entry point for adopting an externally accepted connection uses an asio type |
| `GAP-API-10` | The error model shifts with build macros and integer literals |
| `GAP-API-11` | Configuration fields are accepted with no effect |
| `GAP-API-12` | Documentation of receive framing contradicts itself |
| `GAP-API-13` | There is no migration path for consumers depending on concrete classes |
| `GAP-MIG-01` | Version numbers cannot identify the actual contents |
| `GAP-MIG-02` | Package and target names vary across consumers |
| `GAP-MIG-03` | Consumer builds rely on the provider's build directory and asio propagation |
| `GAP-MIG-04` | Changelogs and known-defect lists cannot be trusted |
| `GAP-MIG-05` | Breaking changes were introduced without a deprecation procedure |
| `GAP-MIG-06` | Unpinned consumers immediately receive changes on the provider's default branch |
| `GAP-MIG-07` | There is no mechanism to use the legacy module and the new module together |
| `GAP-MIG-08` | Impact analysis stops at string search |
| `GAP-MIG-09` | There is no catalog of places where fixing defects changes behavior |
| `GAP-MIG-10` | There is no verification evidence to supply to consumers managing the module as SOUP |

### `tls-protocol-security.md`

| ID | Gap |
|----|-----|
| `GAP-TLS-01` | No layer exists to drive TLS without asio |
| `GAP-TLS-02` | TLS clients lack hostname verification and send SNI only on some paths |
| `GAP-TLS-03` | QUIC client does not verify server certificates |
| `GAP-TLS-04` | TLS policy varies across transports (minimum version, meaning of `verify_peer`, server client-auth) |
| `GAP-TLS-05` | TLS configuration struct fields are unread |
| `GAP-TLS-06` | DTLS lacks cookie exchange and minimum DTLS version enforcement |
| `GAP-TLS-07` | No cleanup after TLS handshake timeout |
| `GAP-TLS-08` | OpenSSL version in use is outside the supported window |
| `GAP-PRT-01` | HTTP/1.1 parser lacks standards-mandated receive validation |
| `GAP-PRT-02` | HTTP/1.1 limit-exceeded path reads a cleared buffer |
| `GAP-PRT-03` | WebSocket receive defenses are insufficient |
| `GAP-PRT-04` | WebSocket frame length calculation can overflow |
| `GAP-PRT-05` | HTTP/2 server does not enforce advertised limits |
| `GAP-PRT-06` | QUIC lacks address validation, amplification limit, and path validation responses |
| `GAP-PRT-07` | Custom gRPC server is a non-receiving stub and client TLS settings are unread |
| `GAP-PRT-08` | gzip/deflate decompression has no output size cap |
| `GAP-PRT-09` | HTTP/1.1 client response body-length rules lacking R8 basis claims: HEAD and 1xx/204/304 responses have no body (RFC 9112 §6.3 item 1), ignoring Content-Length and Transfer-Encoding on 2xx CONNECT responses (item 2), reading until connection close when chunked is not the final coding or when no length is declared (items 4, 8), and user agent closing the connection and discarding a response with invalid Content-Length (second part of item 5). Client-side MUSTs will be filled from the exhaustive `PV-32` list |
| `GAP-PRT-10` | HTTP/1.1 client response header handling and connection management rules lacking R8 basis claims: response obs-fold handling, whitespace between field name and colon in responses (R8-C176 covers server requests only), request/response matching (whether pipelining is used), and prohibiting connection reuse after a response with `Connection: close`. Client-side MUSTs will be filled from the exhaustive `PV-32` list |
| `GAP-SEC-01` | Plaintext is the default, and security-implying names operate in plaintext |
| `GAP-SEC-02` | Multiple controls are defined but inactive |
| `GAP-SEC-03` | TCP server and HTTP/1.1 server have no connection count limit |
| `GAP-SEC-04` | Plaintext TCP family lacks connect, read, write, and idle timeouts |
| `GAP-SEC-05` | Send queue has no byte limit enforced |
| `GAP-SEC-06` | Rate limiter is not wired into servers |
| `GAP-SEC-07` | Listeners ignore the bind address |
| `GAP-SEC-08` | Documentation claims security features that do not exist |
| `GAP-SEC-09` | Security policy lacks a threat model and hardening guide |
| `GAP-SEC-10` | HTTP/1.1, WebSocket, QUIC packets, and TLS/DTLS handshakes are not fuzz targets |

### `testability-build.md`

| ID | Gap |
|----|-----|
| `GAP-TST-01` | Tests rely on real loopback sockets and real wall-clock time. No socket or clock replacement seams are documented in the research |
| `GAP-TST-02` | Global singletons and intentional memory leaks exist |
| `GAP-TST-03` | Test injection relies on `friend` injection and a `PUBLIC` compile definition; tests cannot reach private asynchronous paths |
| `GAP-TST-04` | Several parsers handling untrusted input lack fuzz targets |
| `GAP-TST-05` | Test port allocation is racy or hardcoded, and servers do not return their actual bound address |
| `GAP-TST-06` | Tests are excluded from sanitizer runs and project code is suppressed |
| `GAP-TST-07` | No CI workflow runs protocol conformance tools |
| `GAP-TST-08` | No conformance tool for testing HTTP/2 client implementations was found within the research scope |
| `GAP-TST-09` | No performance baseline exists, and some benchmarks measure mock objects |
| `GAP-TST-10` | Coverage measurement excludes much of the implementation, and target values differ across documents |
| `GAP-BLD-01` | Tests are not executed on Windows |
| `GAP-BLD-02` | Windows lacks runtime sanitizers for data races and memory leaks |
| `GAP-BLD-03` | Quality gates do not block merges on failure |
| `GAP-BLD-04` | Some tests and checks never actually run |
| `GAP-BLD-05` | Build proceeds even when core dependencies (`common_system`, `thread_system`) are missing |
| `GAP-BLD-06` | Minimum OpenSSL version is end-of-life |
| `GAP-BLD-07` | Install rules alone do not produce a self-contained set of public headers |
| `GAP-BLD-08` | Version identifiers diverge across artifacts |
| `GAP-BLD-09` | Support policy states only "Latest" |
| `GAP-OBS-01` | Only a subset of components emit metrics |
| `GAP-OBS-02` | Configured but unimplemented trace exporters silently fall back to console output |
| `GAP-OBS-03` | Log calls were removed to avoid lifetime defects, and logger integration is off by default |
| `GAP-OBS-04` | Some observability components and protective controls are defined but never wired up |

<!-- INDEX END -->
