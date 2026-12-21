---
doc_id: "NET-ARCH-018"
doc_title: "corrections_R1. R1 Cross-Verification Correction Log"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# corrections_R1. R1 Cross-Verification Correction Log

- Target: `research/r01-existing-asio-coupling.md` (Verdict: `v1-r01.md`)
- Source repository: `network_system@784f226` (read-only). The prefix `network_system@784f226:` is omitted from line number citations.
- Method: Rather than copying the verifier's proposed corrections verbatim, the relevant source code was re-opened and verified item by item before editing. The pre-correction document is located at `/private/tmp/claude-501/s/091548306968/scratchpad/r1/R1_before_fix.md` (temporary path).
- Claim IDs were not renumbered, and no claims were withdrawn. New claims are `R1-C151`–`R1-C160` in Section 2.12 of the document.
- Summary: All 7 Major findings addressed, all 20 Partial Matches addressed (including 3 Major), 10 new claims added, 14 edits in the Design Implications section, and 5 reinforcements in Section 4 (Limitations). No verifier findings were rejected as incorrect. However, as noted under "Limitations of Corrections" below, several values were updated using newly recomputed figures rather than the verifier's counts.

## 1. Major Findings (7 Items)

### 1.1 R1-C104 (Callback and Threading Contract)

- Verdict: Partial Match (Major). "No promises were found regarding single-threading, ordering, or reentrancy" was incorrect.
- Before correction: "The thread on which user callbacks are invoked is documented only as 'I/O thread'. No promises were found regarding single-threading, ordering, or reentrancy."
- After correction: Documented the contract in six items with verbatim quotes and line numbers: (1) all public methods are thread-safe (`i_client.h:46`, `i_server.h:52`, `i_protocol_client.h:70`, `i_protocol_server.h:77`, `i_session.h:43-44`, `i_network_component.h:31-32`, `:66-67`, `:77-78`). (2) `send` is thread-safe and queueable (`i_client.h:102`, `i_session.h:87`); `i_protocol_client.h:188-189` states "Send operations are serialized internally." (3) `stop` may also be called from within callbacks (`i_protocol_client.h:161-162`, `i_protocol_server.h:184-185`, with the server side stating "blocks until shutdown is complete"); `i_client.h:87-88` and `i_server.h:96` do not specify whether calling from a callback is permitted. (4) Callbacks run on the I/O thread, callbacks for different sessions may execute concurrently (`i_protocol_server.h:304`), and callbacks must protect shared state themselves (`i_protocol_client.h:259`, `i_protocol_server.h:235`, observer `i_protocol_client.h:246`, `connection_observer.h:46`, `:162-163`). (5) Retained previously quoted internal socket/session statements. (6) Items for which no text was found: serialized execution within the same session (single-thread guarantee), ordering across callbacks, whether `send` can be called inside a callback, and reentrancy; search patterns were recorded.
- Verified evidence: Read line-by-line results of searching `interfaces/*.h` for `thread|concurren|callback|queued|blocks` (case-insensitive), and re-opened every cited line number via `sed`.
- Conflict notation: New claim `R1-C155`. (a) "Send operations are serialized internally." in `i_protocol_client.h:188-189` vs. `messaging_client::do_send_impl` (`src/core/messaging_client.cpp:517`) -> `tcp_socket::async_send`, which initiates `asio::async_write` per call without a queue (`libs/network-tcp/src/tcp_socket.cpp:351`). Because whether overlapping `async_write` calls on the same socket are allowed depends on asio semantics, this was recorded only as "potential conflict". (b) "Callable from within a callback" in `i_protocol_server.h:184-185` vs. `tcp_server_adapter::stop` (`src/adapters/tcp_server_adapter.cpp:72`) -> `io_context_future_.wait()` in `messaging_server::do_stop_impl` (`src/core/messaging_server.cpp:329-331`). Because callbacks are invoked on that `run()` thread, it reads as waiting for the current thread's own termination. Searches for code distinguishing the calling thread (`this_thread::get_id`, `running_in_this_thread`, `thread_id`) returned 0 hits in `startable_base.h`, `messaging_server.cpp`, and `messaging_client.cpp`. Both were noted in Section 4 item 13 as static code-reading judgments without execution.

### 1.2 R1-C96, R1-C114 (Work Submitted to the Pool)

- Verdict: R1-C96 Partial Match (Major), R1-C114 Partial Match (Minor).
- Before correction (C96): Table listed four categories (`io_context::run()`, UDP retransmission loop, memory profiler `submit_delayed_task`, gRPC client `submit_task`) as "work submitted to the pool".
- After correction (C96): Added an "Included in Library Build" column to the table. `run()` is Yes. gRPC async calls appear in the source list (`cmake/network_system_targets.cmake:127`), but line 1346 is inside the `#else // !NETWORK_GRPC_OFFICIAL` branch (`src/protocols/grpc/client.cpp:633`–`:1644`), so it builds only when official gRPC is disabled. Both copies of the UDP retransmission loop (`src/experimental/reliable_udp_client.cpp:557` and `libs/network-udp/experimental/src/`) are absent from all CMake source lists (`cmake/network_system_targets.cmake:54`, `tests/CMakeLists.txt:4690` comment). The memory profiler is included only in test executables at `tests/CMakeLists.txt:2921`, `:5313` (comment `:5310`). The only `submit_delayed` call site is `memory_profiler.cpp:93`, while `common_system_adapter.h:91` is an `override` with no callers found. Conclusion: items directly submitted to the pool inside the library are `run()`, `health_monitor` (`submit_task`), and conditional gRPC calls, with no consumer of delayed submission in the library.
- After correction (C114): Noted that `submit_delayed` (`thread_integration.cpp:114`) is inside the `#if defined(THREAD_HAS_COMMON_EXECUTOR)` branch (`:113`–`:115`), aligning with `R1-C96` that there is no consumer in the library build.
- Verified evidence: Ran `grep -rn 'reliable_udp_client.cpp\|memory_profiler.cpp\|protocols/grpc/client.cpp'` across CMake files, and `grep -rn 'submit_delayed'`, `submit_task(`, `->submit(` across `src libs include`, reading all call sites. Also verified absence of `GLOB`/`aux_source_directory` for source lists.

### 1.3 R1-C125 (SNI and Verification Mode)

- Verdict: Partial Match (Major). "Only the HTTP/2 client sets SNI" and "verification mode is set to either `verify_peer` or `verify_none`" were incorrect.
- Before correction: "Verification mode is set to either `verify_peer` or `verify_none`. ... Only the HTTP/2 client sets SNI."
- After correction: SNI is set by the HTTP/2 client (`http2_client.cpp:137`) and the QUIC crypto layer (`crypto.cpp:835`, when `server_name` is non-empty); `secure_messaging_client`, `unified_messaging_client`, and the DTLS client have no `SSL_set_tlsext_host_name` matches. Added server-side `verify_peer | verify_fail_if_no_peer_cert` (`unified_messaging_server.inl:115-116`, `http2_server.cpp:107`) to verification modes and listed client locations. Retained "0 hostname verification sites" while listing all 14 searched identifier variants. Also noted that the word `verify` does not appear in `crypto.cpp` (`grep -c` is 0).
- Verified evidence: Searched `src libs include` in one pass for all 14 variants plus `SSL_set_tlsext_host_name`, confirming only two SNI match lines. Searched `verify_(peer|none|fail_if_no_peer_cert)` separately to collect locations. Opened `crypto.cpp:831-836` and `http2_server.cpp:105-109` to check conditions.

### 1.4 N1 (Backpressure) -> New Claim R1-C151

- Verdict: Omission (Major).
- After correction: Documented `tcp_socket`'s `pending_bytes_` counter (`tcp_socket.cpp:286`), high-water mark entry (`:298-312`), decrement on completion and low-water mark release (`:356`, `:366-379`), `try_send` rejection (`:425-433`), defaults (`common_defs.h:38`, `:47`, `:57`: 0 unlimited, 1 MiB, 256 KiB), and header declarations (`tcp_socket.h:211`, `:231`, `:87`). Relationship to "no write queue": there is no separate FIFO; each call starts `async_write` and retains its buffer until completion, with pending bytes equal to their sum. Additional verified fact: all five socket creation sites in the library use the single-argument constructor (default configuration), and no calls to `try_send`, `set_backpressure_callback`, or `attach_observer` were found outside `tcp_socket`. Thus, under default configuration, `async_send` is not blocked even above 1 MiB. Added cross-reference sentences to `R1-C103` and `R1-C102`, and rewrote Implication 4 citing this claim (removing `R1-C28`).
- Verified evidence: Inspected `tcp_socket.cpp` lines 276–316, 355–385, 414–440; `socket_config` in `common_defs.h`. Call sites searched with `grep -rn 'try_send\|set_backpressure_callback\|attach_observer'` and `make_shared<.*tcp_socket>`.

### 1.5 N2 (Scope of Serialization) -> New Claim R1-C152

- Verdict: Omission (Major).
- After correction: Listed all 8 `asio::post` call sites in library code (`tcp_socket.cpp:85`, `:122`, `:325`, `messaging_client.cpp:295`, `:493`, `unified_messaging_client.inl:386`, `http2_client.cpp:626`, `:1280`), stating that serialization onto the socket executor exists only in plain `tcp_socket`. Documented on which threads `secure_tcp_socket` (`:245`, `:76-92`, `:63-68`), `udp_socket` (`:131`, `:46-54`, lock only for callbacks), `dtls_socket` (`ssl_mutex_`, `:386`, `:471`), `quic_socket` (three mutexes, `:1110`, `:1114`), and `websocket_socket` (delegates to `tcp_socket_`, `:80`, `:207`, `:226`) perform writes and closes. Added a qualifying sentence to `R1-C102`. Revised Implication 3 to "handle plain and TLS separately". Added multi-thread safety of `asio::ssl::stream` as unverified under Section 4 item 1(f) because it depends on asio semantics.
- Verified evidence: `grep -rn 'asio::post' src libs include`, read corresponding function bodies in each socket file, and `quic_socket.cpp:1104-1114`.

### 1.6 N3 (HTTP/2 Server Writes) -> New Claim R1-C153

- Verdict: Omission (Major).
- After correction: Documented that `http2_server_connection::send_frame` writes without a lock or queue using `asio::write` (TLS `:724`, plaintext `:726`) (`http2_server.cpp:718-727`), across 8 call sites (`:581`, `:623`, `:851`, `:880`, `:892`, `:896`, `:925`, `:991`). Noted that `:991` is a send callback passed to the stream, whose invoking thread was not inspected. Categorized write patterns into five types: `post` to socket executor (`tcp_socket`), direct `async_write` from calling thread (`secure_tcp_socket`), direct `async_send_to` (udp/dtls/quic), queue + `post` (`http2_client`, using synchronous `asio::write` `:616-619` right after connection when `!io_active_`), and synchronous `asio::write` (`http2_server`).
- Verified evidence: `http2_server.cpp:714-730`, `:984-994`, `grep -n 'send_frame('`, `http2_client.cpp:606-660`.

### 1.7 Implications Omission (Synchronous Operations) -> New Claim R1-C154, Section 3.1 Item 16

- Verdict: Omission (Major).
- After correction: Listed by category and location: 8 synchronous `resolver.resolve` sites, 2 synchronous `asio::connect` sites (`secure_messaging_client.cpp:237`, `http2_client.cpp:140`), synchronous UDP `connect` (`quic_server.cpp:523`), 4 synchronous `asio::write` sites (`http2_client.cpp:527`, `:619`, `http2_server.cpp:724`, `:726`), synchronous TLS handshake (`http2_client.cpp:143`), `restart()+run()` on calling thread (`http2_client.cpp:212-213`), and blocking/wait operations (`R1-C114`, etc.). Added Item 16 to Section 3.1.
- Verified evidence: Ran `grep -rnE '\.resolve\(|asio::connect\(|asio::write\(|asio::read\(|\.handshake\(|\.read_some\(|\.send_to\(|\.receive_from\(|\.connect\(|io_context_->(restart|run|poll)\('` across `src libs include` and opened `http2_client.cpp:143`, `:239`, `:1267` and `quic_server.cpp:519-525`. Added UDP `connect` (`quic_server.cpp:523`), which was absent from the verifier's list.

## 2. Partial Matches (17 Minor Items)

| ID | Before Correction | After Correction | Verified Evidence |
|----|-------------------|------------------|-------------------|
| R1-C05 | "13 entries in source lists across all CMake files lack paths" | "...13 entries in library target source lists (`cmake/*.cmake`, `CMakeLists.txt`, `libs/*/CMakeLists.txt`). `memory_profiler.cpp` is compiled at `tests/CMakeLists.txt:2921`, `:5313`, making it 12 if broadened." Added absence of `GLOB`/`aux_source_directory` for source lists | `grep -rn 'GLOB\|aux_source_directory'` matched only `cmake/KcenonDependencyOptions.cmake:5` (`include_guard(GLOBAL)`) and `network_system_integration.cmake:165` |
| R1-C06 | "`.cpp` files in `network-quic`, `-grpc`, `-websocket` are forwarding stubs" | Added `network-http2` to the list and noted exception `libs/network-grpc/src/grpc_frame.cpp` (161 lines, differing from `src/protocols/grpc/frame.cpp` only on lines 2 and 5). The remaining 4 grpc files and 3 `network-http2` files are 24-line stubs | `diff`, `wc -l` |
| R1-C86 | "25 headers contain asio types in code" | Counting transitive includes gives 42 of 117 headers/inls in `src/internal`; added list of 17 headers reached only transitively | Re-aggregated include graph output (`closure2.tsv`): 25 direct and 42 transitive out of 117. List of 17 matches the verifier's list |
| R1-C95 | `get_active_worker_count` missing from `thread_system` API list | Added (`thread_integration.cpp:161`, `thread_system_adapter.cpp:122`) | Inspected both lines |
| R1-C97 | gRPC absent from out-of-pool threads | Added `std::thread` at `grpc/client.cpp:538`, `server.cpp:223`, `:340`, noting `#if NETWORK_GRPC_OFFICIAL` branch | `grep -n 'std::thread'`, checked `#if/#else/#endif` lines (client 31–633, server 27–587) |
| R1-C101 | mutex src 693, atomic src 157 | mutex src 696, atomic src 158 (noted counted without word boundaries) | Re-counting script (`std::(recursive_)?(shared_)?(timed_)?mutex\b` 696, `std::atomic` 158). Other columns (`include`, `libs`, `tests`) unchanged |
| R1-C106 | `shared_from_this` src 81 / include 3 / libs 27 / tests 5 (without noting `esft` inclusion), `esft` src 32 | Substring (including `esft`) src 82/3/27/5, `esft` src 33/3/10/3, calls only `\bshared_from_this\b` src 49/0/17/2 | Re-counted. Matches verifier's counts (49/0/17/2), and updated existing 81/32 to 82/33 per recomputation |
| R1-C107 | Second citation for "timer: cancel then reset" lacked reset | `messaging_server` cancels then resets (`:55-56`), whereas `quic_socket` only cancels two timers in its destructor (`:71-72`) | Inspected `quic_socket.cpp:66-74` |
| R1-C110 | Destructor range `:26-64`, stating `impl` destructor executes | Range `:26-74` (`catch (...)` `:70`). Added that `impl` is constructed with a no-op deleter (`io_context_thread_manager.cpp:238`), so the destructor body does not run on the normal path | Inspected both files |
| R1-C118 | "Erased after connection" | "Erased inside the resolve completion handler only when matching the same resolver (`:402-408`, `async_connect` `:427`)" | Inspected `messaging_client.cpp:400-410` |
| R1-C123 | "Includes only three OpenSSL headers" | Direct includes are three (`crypto.cpp:9-11`), while `openssl_compat.h` (`:7`) pulls in `ssl.h` and `err.h` (`openssl_compat.h:20-23`) | Inspected both files |
| R1-C127 | "Only checks for coroutine support" | When supported, executes `add_definitions(-DHAS_STD_COROUTINE)` (`features.cmake:88`), and no sources under `src include libs network-core tests` use this macro | `grep -rn HAS_STD_COROUTINE` returned 0 hits |
| R1-C133 | quic 19 `.cpp` files, 6,184 header lines (also 19 in Section 3.2) | 18 `.cpp` files, 18 headers totaling 5,421 lines. Noted 6,184 had included HTTP/2 `frame.h` (488) and `hpack.h` (275). Updated 19 to 18 in Section 3.2 as well | `ls ... \| wc -l` gave 18; `cat ... \| wc -l` gave 8,642 and 5,421 |
| R1-C140 | `thread_integration.cpp` 543, `container_integration.cpp` 285 | 542, 284 | `wc -l` |
| R1-C144 | `http2_server_stream.cpp` directly uses asio types | Only `http2_client.cpp` and `http2_server.cpp` use them directly; `http2_server_stream.cpp` and its header have 0 `asio` tokens, reaching asio only via `http2_client.h` included at `http2_server_stream.h:9` | `grep -c asio` returned 0 for each; inspected header include list |
| R1-C147 | "Emits an error message if too low" | "Emits `message(WARNING ...)` and the build continues" | Inspected `network_system_dependencies.cmake:66-74` |

The 3 Major items (`R1-C96`, `R1-C104`, `R1-C125`) are in Section 1. The 20 Partial Matches = 3 Major + 17 Minor (16 rows in the table above + `R1-C114`, covered in Section 1.2). The table has 16 rows because `R1-C114` among the 17 Minor items was handled in Section 1.2.

## 3. Corrections to Design Implications (Section 3)

| Item | Before Correction | After Correction | Notes |
|------|-------------------|------------------|-------|
| 3.1-1 | "All current asynchronous I/O is" | "Current asynchronous I/O using asio is (with the two QUIC adapters as exceptions, `R1-C99`)" | Phrasing that conflicted with `R1-C99` |
| 3.1-2 | "On the `thread_system` side, only `submit` and `submit_delayed` are used" | Library submissions use `submit` and `submit_task`, with no `submit_delayed` consumer in the library (`R1-C96`); other APIs are in `R1-C95` | Phrasing that conflicted with `R1-C95` list |
| 3.1-3 | Described only serialization guarantees | Added public contract (`R1-C104`), separate plain vs. TLS (`R1-C152`), contract-vs-implementation conflict (`R1-C155`), and contract-permitted concurrency vs. actual single `run()` thread (`R1-C92`) | Added `R1-C152` and `R1-C155` to cited IDs |
| 3.1-4 | "(queue, partial write, backpressure)... Supporting claims: `R1-C103`, `R1-C27`, `R1-C28`" | Rewrote to describe existing backpressure mechanism and five write patterns. Cited `R1-C103`, `R1-C27`, `R1-C151`, `R1-C152`, `R1-C153` | Removed `R1-C28` as it is a read operation |
| 3.1-5 | Sockets and addresses | Added open/bind/listen via constructor, `remote_endpoint()`/`local_endpoint()`, and IPv4-only (`R1-C156`) | N4, N5 |
| 3.1-6 | Name resolution | Added free-function `async_connect`/`connect` forms taking endpoint ranges (`R1-C29`, `R1-C37`). Marked whether ranges are tried sequentially as unverified (asio semantics) | |
| 3.1-7 | "Connection deadline" | "HTTP/2 client deadline for receiving server SETTINGS", no timer deadline on TCP connection itself (`R1-C115`), no DTLS retransmission timer calls (`R1-C157`) | Aligned with `R1-C112`, `R1-C115` |
| 3.1-9 | Buffers | Added `asio::async_read` free-function "read exact N bytes" paired with "write all" (`R1-C26`) | |
| 3.1-11 | TLS streams | Added synchronous handshake (`R1-C154`) and absence of TLS shutdown procedure (`R1-C157`) | |
| 3.1-12 | Public API | "25 (42 including transitive)", 4 internal headers directly included by the umbrella header (`R1-C158`) | |
| 3.1-13 | Options | Added WebSocket `ping_interval` (`R1-C157`) | |
| 3.1-16 (New) | None | Replacement of synchronous (blocking) operations | 1.7 |
| 3.2 | "19" | "18", `http2_server_stream.cpp` candidate (`R1-C144`), no socket I/O in prototype gRPC server (`R1-C159`) | N8 |
| 3.3 | Copies need cleanup | Added that both copies of `messaging_udp_{client,server}.cpp` are built (`R1-C160`) | N9 |

Final check: Verified one by one that each claim ID cited in Section 3.1 contains the stated content. Aside from removing `R1-C28` (a read operation) from write evidence in Item 4, there were no misaligned citations.

## 4. Reflection of Missed Facts (N4–N9)

| Finding | Action | New Claim | Verified Evidence |
|---------|--------|-----------|-------------------|
| N4 No socket open calls | Reflected | `R1-C156` | `grep -rnE '\.(open\|bind\|listen)\('` returned 0 hits (excluding unbuilt copies); inspected 3 constructor citations. Implicit constructor behavior placed in Section 4 item 1(e) since asio sources were not opened |
| N5 No IPv6 code | Reflected | `R1-C156` | 0 hits for `(tcp\|udp)::v6`, `address_v6`, `AF_INET6`, `is_v6`, `v6_only`. My regex for `remote_endpoint(`/`local_endpoint(` returned 47 lines (verifier had 46), so I recorded my count and stated the regex scope |
| N6 Missing timers and shutdown procedures | Reflected | `R1-C157` | 0 hits for DTLS timer/cookie identifiers; `ping_interval_` member is never read (`grep -rn 'ping_interval_'` shows only declaration and initialization); `SSL_shutdown` appears only once at `dtls_socket.cpp:95`. 0 `verify` hits in `crypto.cpp` recorded in `R1-C125` |
| N7 Umbrella header | Reflected | `R1-C158`, reinforced `R1-C83` | Inspected `network_system.h:27-36`; 5 of 65 files in `include/` reach asio (per my graph) |
| N8 Prototype gRPC server | Reflected | `R1-C159` | Inspected `server.cpp:587`, `:666-669` |
| N9 Relationship between duplicate copies | Reflected | `R1-C160`, revised Section 4 item 11 | `cmp`, `diff` line counts (`tcp_socket.cpp` 502, `secure_tcp_socket.cpp` 103, `messaging_udp_*` 4), CMake list lines |

## 5. Reinforcements to Section 4 (Unverified Items and Limitations)

- Added (e) implicit behavior of socket/acceptor constructors and (f) multi-thread safety of `asio::ssl::stream` to Item 1.
- Added to Item 5 that cross-verification reported checking startup code across 17 sites in `src`, while noting that this document did not independently verify all of them.
- Revised Item 11 from "did not read the content of differences" to "verified differing line counts and build relationships, but did not read the diff contents of diverged files".
- Item 13 (New): Conflicts in `R1-C155` are static code-reading judgments and were not executed.
- Item 14 (New): The significance of `verify` being absent in the QUIC crypto layer falls under R7's scope and was not verified.

## 6. Supplements Added to Previously Matching Claims

- R1-C149: Inspected `libs/network-tcp/CMakeLists.txt:102`, `cmake/network_system_integration_objects.cmake:83`, and `cmake/network_system_targets.cmake:393-399` to verify the verifier's supplement (in the build tree, include paths propagate via PUBLIC `asio::asio` on `network-tcp` and `network-integration-objects` and PUBLIC linkage on `network_system`), and added the sentence. Because the corresponding line in `network-udp` was not opened, its name appears only in the statement that `network_system` links it PUBLIC. Noted that propagation from installed packages was not checked.
- R1-C92: Although the verifier reported filling in the "not exhaustively verified" gap in Section 4 item 5, this document retained its directly inspected scope in the main text and noted the verifier's report in Section 4 item 5.

## 7. Unapplied Findings and Reasons

- Verifier findings judged incorrect and rejected: None.
- Cases where phrasing differed from the verifier's proposed correction: (a) For `R1-C96`, the proposed correction read "gRPC client async calls (non-official gRPC branch)"; I directly verified source-list inclusion (`targets.cmake:127`) and branch range (`:633`–`:1644`) and included both. (b) For `R1-C106` and `R1-C101`, I recorded my own recomputed counts instead of copying the verifier's figures (since existing `R1-C106` counts 81 and 32 recomputed to 82 and 33, I updated those unflagged figures too). (c) The verifier's interpretive sentence under N2 ("equivalence test baselines must also separate plain and TLS") is an interpretation, so it was placed only in Implication 3.1-3 rather than the Facts section.

## 8. Limitations of Corrections

- Unverified items: asio semantics overall (definition of overlapping `async_write`, thread safety of `ssl::stream`, implicit constructor behavior, whether `asio::connect` tries endpoint ranges sequentially). Related claims are marked only as "unverified" or "potential conflict".
- Both conflicts in `R1-C155` are static code-reading judgments and were not confirmed by execution.
- The thread invoking the `:991` send callback in `R1-C153` was not inspected.
- All 136 line citations in the new claims (Section 2.12, `R1-C96`, `R1-C104`, `R1-C125`) were checked by script for file existence and line bounds, with representative lines inspected visually. Three misaligned line numbers found in that check (`http2_client.cpp:616-619`, `messaging_server.cpp:329-331`, `tcp_socket.cpp:15-19`) were corrected during the process.

## 9. Additional Instruction: Distinguishing Reachability of the Backpressure Mechanism (Reconciliation with R2 Verifier's "No Callers" Report) -> New Claim R1-C161

- Verdict: Additional instruction from team lead. R1 verifier (N1: the mechanism exists) and R2 verifier (no callers for `try_send` and `set_backpressure_callback`) both hold simultaneously.
- Before correction: `R1-C151` described the definition and behavior and noted only "no external callers found". Implication 4 called it "an existing contract requiring compatibility".
- After correction: `R1-C161` separated (a) defined (yes), (b) reachable from public API (no via send path; socket member and `get_socket()` are private: `messaging_client.h:338`, `:369`, `messaging_session.h:249`, `:252`; exposed via installed headers so a consumer constructing directly could use it, actual use unverified), and (c) actually enforces limits (`async_send` checks only closed state `tcp_socket.cpp:269-276` and queues without limit `:286`; water marks only update state/metrics/callback notification, with no callbacks or observers attached; `max_pending_bytes` is checked only in `try_send` `:425-433`). The read copy is `libs/network-tcp/src/tcp_socket.cpp`, which is the copy used in builds. Revised Implication 4 to "code that is only defined and unenforced; a requirement to define anew; direct consumer usage checked in R4".
- Verified evidence: Inspected `tcp_socket.cpp` lines 258–316, `public:`/`private:` section boundaries in `messaging_client.h` and `messaging_session.h`, and `network_system_install.cmake:40-48`.

## 10. Post-Re-Verification Corrections (2026-12-06, Main Session)

Three items remaining Unresolved (Minor) in narrow re-verification (`v1-r01.md` Section 6) and two phrasing mismatches were directly verified against code and fixed by the main session. Per protocol, re-verification runs once, so these were not returned to the verifier.

| Location | Before Correction | After Correction | Verified Evidence |
|----------|-------------------|------------------|-------------------|
| `R1-C156` endpoint queries | 47 lines calling `remote_endpoint(`/`local_endpoint(` | 47 lines is the line count of word occurrences, mostly wrapper getters; actual asio socket queries are 3 `remote_endpoint` sites and 0 `local_endpoint` sites | Among 5 lines matching `(\.|->)(remote_endpoint|local_endpoint)\(`, 3 are asio socket calls (`messaging_server.cpp:436`, `websocket_server.cpp:558`, `quic_socket.cpp:1107`) and 2 are wrapper calls |
| `R1-C156`, Implication 3.1-5 "IPv4-only" | IPv4-only | IPv4 pinning is limited to server binds, UDP socket creation, and UDP name resolution; TCP client name resolution does not specify a protocol | `tcp::v4()`/`udp::v4()` search results (server binds and UDP only); inspected `messaging_client.cpp:392-393`, `secure_messaging_client.cpp:230` |
| Implication 3.1-4 citation | "This mechanism exists only in plain `tcp_socket` (`R1-C152`)" | Moved the supporting sentence into `R1-C151` and updated the citation to `R1-C151`. Closed direct consumer usage via `R4-C107` | Search for `pending_bytes|backpressure|water_mark|try_send` returned 0 hits in other socket wrappers and HTTP/2 files |
| `R1-C151` first sentence, `R1-C103` | "Enforces backpressure" | "Defines a send backpressure mechanism, but the normal send path does not enforce the limit" | Aligned phrasing with `R1-C161`'s conclusion |
| Added to `R1-C151` | None | Distinction that two other mechanisms named "backpressure" (session receive-queue limit and session-manager connection count threshold) are separate | Inspected `src/session/messaging_session.cpp:163-169`, `src/internal/core/session_manager_base.h:34-35`, `:112`. This sentence did not undergo cross-verification |

The interpretation written by the verifier under N1 in initial verification ("backpressure is an existing contract requiring compatibility") was withdrawn by the verifier (`v1-r01.md` Section 6.6). The planning documents use the conclusion of `R1-C161`.
