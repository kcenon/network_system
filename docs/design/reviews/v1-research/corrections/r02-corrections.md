---
doc_id: "NET-ARCH-019"
doc_title: "corrections_R2. R2 Cross-Verification Correction Log"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# corrections_R2. R2 Cross-Verification Correction Log

Target: `research/r02-existing-api-tests-security.md`. Verification report: `reviews/v1-research/v1-r02.md`. Source repository: `scratchpad/refs/network_system` (main @ 784f226, read-only, no build or execution). Written 2026-12-06.

For every item, rather than copying the verifier's proposed correction verbatim, the source code was re-opened and checked before editing. The "Before Correction" text is a summary. Exact line numbers are recorded throughout the R2 document body.

## 1. Blocking

| ID / Section | Verdict | Before Correction | After Correction | Verified Evidence |
|--------------|---------|-------------------|------------------|-------------------|
| R2-C91 | Blocking, finding valid | "`session_manager_base` performs idle session cleanup (5 minutes)" | The cleanup function and `idle_timeout`/`cleanup_interval` are only defined and never operate. What the server timer removes are only already-stopped sessions. The QUIC unified path has idle close via `on_timeout()` (the facade path is unverified). Updated 3.3-6 as well | Global `grep` for `cleanup_idle_sessions`, `cleanup_interval`, `idle_timeout`: 0 calls (definitions at `session_manager_base.h:273`, `unified_session_manager.cpp:193,398`, comment example `session_manager.h:71`). Timer at `messaging_server.cpp:204-210,450,535-576` runs `cleanup_dead_sessions` (removes `is_stopped` only). `websocket_server.cpp` has 0 `cleanup`/`idle` strings. `connection.cpp:1282-1296`, `quic_connection_adapter.cpp:390`, `quic_listener_adapter.cpp:501` |
| R2-C40 | Blocking, finding valid | "Supports only TLS+ALPN `h2`" | Client is TLS 1.3 only; server has two paths: plaintext h2c `start(port)` and TLS `start_tls`. Custom gRPC server `start(port)` is plaintext. Reflected in 3.3-3 | `http2_server.h:131-147` (h2c comment "Prefer start_tls() for production"), `http2_server.cpp:47-53` (`use_tls_ = false`), `:134-136` (`use_tls_ = true`), `grpc/server.cpp:637,944-949`, `http2_client.cpp:118` |

## 2. Major Claims

| ID | Verdict | Before Correction | After Correction | Verified Evidence |
|----|---------|-------------------|------------------|-------------------|
| R2-C75 | Finding valid | Unified client: "`tlsv12_client`, no min/max version calls" | asio sets min=max=TLS 1.2 -> TLS 1.2 only. Unified/secure servers are TLS 1.3 only, so there is no common version (static inference, high confidence). HTTP/2 client pinned to 1.3. Added unified UDP/DTLS path (min version unset, client `verify_peer`). Updated TLS row in Section 4.2 table | Fetched and opened asio 1.30.2 `context.ipp:236-243,282-288` from `raw.githubusercontent.com` ([S-01]). `unified_messaging_client.inl:300-304`, `unified_messaging_server.inl:84-91`, `unified_udp_messaging_{client,server}.inl:604,612,511,519` |
| R2-C92 | Finding valid | "No IPv6 support" | Server listeners and UDP/DTLS/QUIC clients are IPv4-only; TCP-family clients are unrestricted (static inference, no test evidence). Listed lines per file | `messaging_server.cpp:200-201`, `secure_messaging_server.cpp:230`, `unified_messaging_server.inl:344`, `websocket_server.cpp:373`, `http2_server.cpp:51,134`, `quic_server.cpp:139`, `secure_messaging_udp_server.cpp:134`; clients `messaging_udp_client.cpp:155,232,250`, `secure_messaging_udp_client.cpp:277,297`, `quic_client.cpp:548`; TCP clients `messaging_client.cpp:392-393,425-428`, `secure_messaging_client.cpp:229-230`, `websocket_client.cpp:332-333`, `http2_client.cpp:130-131`. WS URL parser IPv6 `[`: `ws_connection_adapter.cpp:299-305` |
| R2-C83 | Finding valid | Bypass check if a header exceeding 64 KiB arrives in one chunk | Excess is less than one chunk (4,096 bytes), not an unbounded bypass. Separate defect on the over-limit path is C112 | `http_server.cpp:41-62`; `tcp_socket.h:309-310` (`array<uint8_t,4096>`); `messaging_session.cpp:165-173` (per-chunk queuing) |
| R2-C43 | Finding valid | "Authoritative copy is on the `libs/*/src` side" | Per-component table (11 rows): TCP/TLS sockets in `libs`, plain UDP messaging compiled on both sides, DTLS messaging in `libs`, WebSocket/HTTP2/QUIC/gRPC authoritative in `src` (`libs` are stubs), root `core/ internal/ session/` and some `src` copies are dead. Updated Section 4.1 item | Searched filenames across all `CMakeLists.txt`/`*.cmake`. `libs/network-tcp/CMakeLists.txt:32-35,60`, `libs/network-udp/CMakeLists.txt:35-41`, `targets.cmake:42-46,205-209,234,392-403`, `integration_objects.cmake:48-62`. Stub line counts via `wc -l` (24, 25–27, 14) |
| R2-C73 | Finding valid | "`exit 1` if PR throughput is below 90% of baseline" | Branch exists, but due to executable name/target mismatch and `|| true`, no comparison occurs in the current setup (static inference, high confidence, logs not checked). Reflected in 3.2-7 | `performance-regression.yml:30-57,80-112`, `benchmarks/CMakeLists.txt:18` (target `network_benchmarks`, no `OUTPUT_NAME`/`RUNTIME_OUTPUT_DIRECTORY`), `tests/performance/benchmark.cpp:422` (not in any CMake) |

## 3. Major Implications

| Section | Verdict | Before Correction | After Correction | Verified Evidence |
|---------|---------|-------------------|------------------|-------------------|
| 3.1-1 | Finding valid | Defined minimal compatible surface using a single consumer (`pacs_system`) | Rewrote using R4's per-consumer API usage (7 repositories). Specified 3 divergences (`detail/` direct include, `use_ssl` rejection, `Result` return type vs. `shared_ptr` usage). Corrected R2-C32 as well and added to Section 4.2 table | R4-C32, C36–C39, C44, C45, C48, C72, C78, C79, C96–C100, §3.1 table. Because R4 values were verified by opening consumer repos directly, they were cited without re-opening in R2 (noted in 4.1) |
| 3.1-2 | Finding valid | "Introducing send completion notifications breaks the contract" | Quoted the contract verbatim and stated only what follows: error return and blocking are within contract, adding completion notification is additive and safe, while breaking changes are altering return-value semantics, throwing exceptions, or removing serialization guarantees. Recorded implementation-vs-contract mismatches as C115 | `i_protocol_client.h:166-192` ("Queues data...", "May block if send queue is full", "Returns error if send buffer is full", "Send operations are serialized internally"), `i_session.h:76-90`, `i_client.h:46-47` |
| 3.2-1 | Finding valid | "`tests/support` is largely independent of asio" | 19 of 28 code files reference asio/`io_context`; listed line counts per file and separated reusable files (3 byte-logic files among 9 with 0 asio) from files needing rewrites (peers, TLS listeners, loopback fixtures, fault-injector write calls) | Per-file `grep -cE "asio|io_context"` in `tests/support/*`. `mock_h2_server_peer.h:68-69` include, `frame_injector.h:51-52,214-270`, `mock_udp_peer.h:31-32` |
| 3.2-2 (Minor) | Finding valid | Component tests are "independent of sockets" | Corrected to 33 of 177 in `tests/unit` referencing asio, and 6 of 35 in `quic*` | `grep -lE "asio|io_context" tests/unit/*`, `ls tests/unit \| grep -c ^quic` |
| 3.2-6 (Minor) | Finding valid | No mention of asio version differences | Noted CI sanitizer job asio 1.32.0 vs. `ubsan.supp` 1.28.1 vs. release 1.30.2 | `ci.yml:308-314`, `sanitizers.yml:62-70`, `ubsan.supp:14-15` |
| 3.3-1,2,3,4,5,6 | Finding valid | Did not reflect changes in C79/C80/C81/C91/C88 | Reflected HTTP/2 and gRPC, QUIC acceptance scope, `secure_ws_*` and plaintext h2c, rationale that consumers must set version floor (`secure_messaging_server.cpp:43-51`), limit corrections (10 MiB / 64 KiB are enforced), and idle-cleanup/backpressure unreachability across items | Evidence for each claim above and `secure_messaging_server.cpp:43-51` comment |

## 4. Minor Items and Reinforcements

| ID | Verdict | Before Correction | After Correction | Verified Evidence |
|----|---------|-------------------|------------------|-------------------|
| R2-C09 | Valid | `on_disconnected` lacked "(pure)" | All 4 are pure | `connection_observer.h:103-104` (`= 0`) |
| R2-C14 | Valid | Cited only the fallback branch as evidence for error code table | Separated fallback (`#else`) branch and common aliases, with owner `common_system` | `result_types.h:71,177-186`, `common_system@9edf2e5` `error_codes.h:65,198,226,239,244` |
| R2-C26 | Valid | "20 call sites" | Of 20 search hits, 9 are definitions and 11 are calls (3+3+2+3) | `grep metric_reporter::report_` aggregated by file excluding `network_metrics.cpp` |
| R2-C28 | Valid | `v1.0-api-surface.md:257-262` | `:255-264` | `docs/v1.0-api-surface.md:255,264` |
| R2-C33(b) | Valid | Recorded as a conflict | Because the same line (:218) states inheritance accurately, lowered to "descriptive wording could mislead" | `docs/v1.0-api-surface.md:218` |
| R2-C42 | Valid | 5 files of 24 lines in `libs/network-grpc` | 4 files of 24 lines, `grpc_frame.cpp` 161 lines | `wc -l` |
| R2-C49 | Valid | Used by WebSocket server and `unified_session_manager` | Only WebSocket server uses the session manager | `grep -l` on referencing files: `unified_session_manager` appears only in its own files and `forward.h` |
| R2-C50 | Valid | Metrics reside in `network_system` target | Linked via OBJECT library `network-integration-objects` | `integration_objects.cmake:48-62`, `network-tcp/CMakeLists.txt:46-50`, `targets.cmake:392-403` |
| R2-C64 | Valid | `GTEST_SKIP` 83 sites | 85 sites | `grep -rn GTEST_SKIP tests integration_tests \| wc -l` = 85 |
| R2-C65 | Valid | `no_sanitizer` label 1 site | 3 sites; WebSocket/QUIC E2E also excluded from sanitizers | `integration_tests/CMakeLists.txt:346`, `tests/integration/CMakeLists.txt:175,233` |
| R2-C72 | Valid | No path filters or failure judgment | Added `paths:` filter and "Check for crashes" step; `http_parser*`/`websocket_frame*` referenced by the filter have no fuzz targets | `fuzzing.yml:4-14,200-215` |
| R2-C76 | Valid | `PROTOCOL_SUPPORT.md:22` | `:23` | Opened file |
| R2-C81 | Valid | Title "`wss://` and HTTPS are plaintext" | "`wss://` is silently plaintext; HTTPS is rejected" | `http_client.cpp:186-190`, `ws_connection_adapter.cpp:131-150` |
| R2-C85 | Valid | "Rejects control frames exceeding 125 bytes" | Silently drops after receiving full frame (connection kept open). UTF-8 failure also discards only the message | `websocket_protocol.cpp:117-121,179-184` |
| R2-C86 | Valid | "rg 0 hits: `max_header_list_size`" | Corrected to advertised/stored only with no enforcement; check at `frame.cpp:65` can never become true | `http2_client.cpp:552-553,589-590`, `http2_server.cpp:610-611`, `frame.cpp:14,60-67` |
| R2-C88 | Reinforced | "Only `try_send` checks limit" | Split into (a) defined, (b) no public API call path, (c) unbounded accumulation on normal path. All 5 `tcp_socket` creations use default config. Also verified built `libs/network-tcp` copy has no write queue (`R4-C103` inspected dead copy) | `libs/network-tcp/src/tcp_socket.cpp:265-352,413-447`; caller searches (`try_send`, `set_backpressure_callback`, `is_backpressure_active`, `on_backpressure`, `add_observer`); `messaging_session.cpp:115`, `messaging_client.cpp:517`; 5 `tcp_socket` creations |
| R2-C93 | Reinforced | `PATH_CHALLENGE` only in retransmission branch | On receive, returns `ok()` without responding | `connection.cpp:754-766` |
| R2-C84 | Reinforced | CORS search explanation | Note that case-insensitive search hits an HPACK static table entry | `hpack.cpp:36` |
| R2-C01 | Reinforced | Omitted `core/`, `experimental/`, `http/` | Noted as README-only directories | `ls include/kcenon/network/{core,experimental,http}` |
| R2-C16 | Resolved 4.1 unverified | Left asio exception overloads and `http2_client` throws unverified | Verified `throw_error` in asio source; unified server constructor has no `try`; client is inside `try` in `do_start_impl`; `http2_client` throws are inside `try`/`catch` | asio `context.ipp:532-537,812-817,894-900` ([S-01]), `unified_messaging_server.inl:73-111,136`, `http2_client.cpp:103,214-232,253` |
| R2-C17 | Resolved / reinforced | Described only the 10-second wait | Preceding synchronous resolve/connect have no timeout | `secure_messaging_client.cpp:229-236` |
| R2-C79 | Reinforced | Described only TCP TLS | Included HTTP/2 client and gRPC client | `http2_client.cpp:118-137`, `grpc/client.cpp:1091-1095` |
| R2-C80 | Resolved 4.1 unverified | Stopped at "no verification code" | Upgraded to "accepts any server certificate" | Fetched and opened OpenSSL 3.4.1 `ssl_lib.c:3924`, `SSL_CTX_set_verify.pod:92-95` ([S-02], [S-03]) |

## 5. Newly Added Claims (`R2-C109`–`R2-C117`)

| ID | Summary | Verification Method | Confidence |
|----|---------|---------------------|------------|
| R2-C109 | `secure_ws_client/server` are aliases for plaintext classes | Inspected header and test `static_assert` | High |
| R2-C110 | TCP/UDP/WebSocket listener adapters ignore bind address | Inspected 3 adapters and QUIC adapter; server `v4(), port` | High |
| R2-C111 | `verify_peer` differs between TCP server (required) and DTLS server (request only) | Two `.inl` files and OpenSSL manual | Medium (static inference, manual reading) |
| R2-C112 | Use-after-free on HTTP/1.1 server over-limit path; 413 branch unreachable | Ordering in `http_server.cpp:160-190` | High (static inference) |
| R2-C113 | gRPC client channel TLS settings are never read | Field reference search across lines 633–1644 | High |
| R2-C114 | Integer overflow in WebSocket 64-bit length calculation | Arithmetic and `decode_payload` inspection | High (static inference, unexecuted) |
| R2-C115 | Mismatch between interface send contract documentation and implementation | Comparison of contract wording and implementation | High |
| R2-C116 | Reference to stack promise after TLS client handshake timeout | Code ordering | Medium (static inference) |
| R2-C117 | Unbounded memory via HTTP/2 server receive buffering and `WINDOW_UPDATE` | Code inspection | Medium (static inference) |

Addressed all 7 missed facts from the verifier: `secure_ws` alias (C109), ignored bind address (C110), HTTP/1.1 over-limit path (C112), WebSocket length calculation (C114), gRPC/HTTP/2 client TLS settings and hostname verification (C79, C113), `verify_peer` interpretation difference (C111), and no callers for send backpressure (C88). All 7 were re-opened and verified directly in the code. Additionally added C115, C116, and C117.

## 6. Unapplied Findings

| Finding | Reason |
|---------|--------|
| Line range in R2-C16 supplement "`unified_messaging_server.inl:98-111` has no `try`" | Same conclusion as verifier, but since the constructor starts at `:73`, cited `:73-111,136`. The finding itself was reflected |
| R2-C50 | Reflected. Kept `health_monitor` statements as-is (verifier also rated them Match) |
| Verifier Section 4 K (HTTP/2 server receive flow) and I (TLS client promise) | Reflected, but lowered confidence to "Medium". Not executed, and for I, did not trace all the way to confirm whether `io_context` continues running outside `start` |
| 3.2-2 "`quic_*` 6 of 35; hpack/http2/grpc/http_parser/websocket 8 of 31" | Counted and reflected the overall 33/177 and `quic*` 6/35 directly. Because the classification criteria for the 8 of 31 were absent from the report, that count was not reproduced or reflected |
| Verdict summary "document line numbers misaligned at `C28`, `C76`" | Fixed both. Additionally fixed `PROTOCOL_SUPPORT.md` line numbers elsewhere in the body (`C34`, `C36`, `C37`, etc.) to inspected values (21, 22, 30) |

## 7. Remaining Limitations

- Consumer repositories were not re-opened while authoring R2; values verified in R4 were cited.
- `src/internal/tcp_socket.cpp` read by `R4-C103` is an unbuilt copy. While it was directly verified that the built `libs/network-tcp` copy also lacks a write queue, whether overlapping `asio::async_write` calls actually interleave was not tested by execution. asio's concurrent `async_write` rules were not re-opened this time.
- Idle handling on the QUIC facade path (`quic_socket`).
- Official gRPC wrapper path.

## Post-Re-Verification Corrections (2026-12-06, Main Session)

Two items remaining Unresolved in narrow re-verification (`v1-r02.md` Section 6) and two confidence-level notations were directly opened and fixed in the code by the main session. Per protocol, re-verification runs once, so these were not returned to the verifier. Neither built nor executed.

| Location | Before Correction | After Correction | Verified Evidence |
|----------|-------------------|------------------|-------------------|
| `R2-C40`, `R2-C42`, Implication 3.3-3, Section 4.2 "Plaintext path" row (Major) | Custom implementation gRPC server `start(port)` is plaintext | `start` and `start_tls` in the custom implementation block are stubs that open no sockets and do not listen on the network. Plaintext listening exists only in the official gRPC wrapper block | Preprocessor block `:587` (`#else // !NETWORK_GRPC_OFFICIAL`)–`:925` in `src/protocols/grpc/server.cpp`; `start(port)` body `:666-672` (after comments, `port_ = port; running_.store(true);`); `start_tls` body `:700-706`. Searching `http2|asio|socket|accept|listen` in this block returned only two comment lines. Official wrapper block `:187-188`: `AddListeningPort(server_address, ::grpc::InsecureServerCredentials(), ...)` |
| `R2-C49`, `R2-C88` (Minor) | Listed `enable_backpressure=true` and `backpressure_threshold=0.8` only as default values | Added that these values only populate statistics structs and are not used in acceptance decisions | `src/internal/core/session_manager_base.h:104-106` (`can_accept_connection` compares only `max_sessions`), `:112-120`, `:450`, `src/core/unified_session_manager.cpp:300`. `.cpp` calls to `is_backpressure_active` are only statistics assignment and forwarding functions |
| `R2-C116` confidence level | Static inference, Medium confidence | Static inference, High confidence, no execution reproduction | `src/core/secure_messaging_client.cpp:263-264` (`[&handshake_promise]` capture by reference), `:280-284` (`io_context_->run()` on pool thread), `:295-302` (timeout branch returns without cleanup), `:100-103` (`mark_stopped()` only), `:108-111` and `:64-67` (skips cleanup if `is_running()` is false) |
| `R2-C117` annotation | No annotation | Added "Static inference, no execution reproduction" and recorded the two points verified by the re-verifier | Re-verification report (`v1-r02.md` Section 6). Main session did not re-open those two line ranges |

Root cause: The gRPC server sentence had been copied by the author from a correction proposed by the verifier in initial verification based solely on a trace attribute line (`:637`). The verifier read the function bodies during re-verification and self-corrected.

Left unedited: Among the notational issues in Section 6.3 of the re-verification report, the evidence line in the `R2-C43` table, the facade name in Implication 3.1-1(c), "in call order" in 3.1-2, one file classification in 3.2-1, the line range in `R2-C115`, and source attribution in a Section 4.2 row. The verifier noted none of these affect the verdict. When planning documents cite these points as evidence, consult `v1-r02.md` Section 6.3 alongside.
