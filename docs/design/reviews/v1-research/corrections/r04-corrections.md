---
doc_id: "NET-ARCH-021"
doc_title: "R4 Cross-Verification Correction Log"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# R4 Cross-Verification Correction Log

Target: `research/r04-downstream-consumers.md`. Verification report: `reviews/v1-research/v1-r03-r04.md` (R4 portion). Correction date: 2026-12-06.
Each item records (1) claim ID or section, (2) verifier verdict, (3) sentence before correction, (4) sentence after correction, and (5) directly verified evidence. Evidence was re-opened under `scratchpad/refs/` rather than copying the verifier's proposed corrections verbatim. New claims are `[R4-C95]`–`[R4-C106]` collected in §2.10. Existing claim IDs were neither renumbered nor withdrawn.

## 1. Implication 3 (R4-M1, Major)

- Verdict: Mismatch for `messaging_session`, Partial Match for the rest. Finding valid; reflected.
- Before correction: "Concrete classes (`messaging_server`, `messaging_client`, `messaging_session`) and their header paths are already not part of the public API. At 784f226, these headers are not in `include/` but in `src/internal/`. ... Upon replacement, these consumers only need to edit a few adapter files."
- After correction: "Among concrete classes, the headers for `messaging_server`, `messaging_client`, and `secure_messaging_client` lie outside the public include tree (`src/internal/`) at 784f226, whereas `messaging_session` is inside the public tree." Then cited per-repo concrete-type dependencies (casts, instantiation, method calls) and touch-point file counts, narrowing the conclusion to "the statement that only a few adapter files need changing fits `pacs_bridge`, but lacks support for `pacs_system` and `file_trans_system`".
- New claims: `[R4-C95]` (public tree location), `[R4-C96]` (`pacs_system`), `[R4-C97]` (`file_trans_system`), `[R4-C98]` (`pacs_bridge`), `[R4-C99]` (three repositories not using concrete types), `[R4-C100]` (touch-point file counts per repository).
- Evidence: `messaging_session` class is at `network_system@784f226:include/kcenon/network/detail/session/messaging_session.h:77` (namespace `:42`) and included by `session/session.h:42-44`. The only pure virtual functions in `i_session.h` are `id`, `is_connected`, `send`, and `close` at `:69,75,89,97`. In `pacs_system` `dicom_server_v2.cpp:47-50`, `:609-638`: cast and callback replacement, returning false on cast failure `:611-613`. `file_trans_system` `transfer_listener.cpp:15-24`, `:27`, `:36`, `:44`, `:51`, `tcp_transport.cpp:46`, `:186`, `:229`, `:273`. `pacs_bridge` `network_adapter.cpp:40-43`, `:70-95`, `network_system_mllp_server.cpp:334-336`, `:345`, `:47`, `:57`, `:64`, `:126`, `:133`, `:153`. Confirmed `grep -n -E 'messaging_session|messaging_server|messaging_client'` returned empty in the three repositories (`messaging_system`, `database_server`, `common_game_server`). Touch-point file counts recomputed per §1.3 definition match (12, 14, 3).
- Note: The internal contradiction (between C36's "present" list and Implication 3) was resolved by editing the Implications side. C36 and C37 are accurate and left unchanged.

## 2. §3.1 Synthesis Table, Implication 1, C45 (R4-M2, Major)

- Verdict: Partial Match. Finding valid; reflected.
- Before correction: Table Rank 4 `i_protocol_client` had repository count "2 (+pacs forward declaration)" and repositories "`messaging_system`, `common_game_server`". The table was not sorted by repository count (Rank 6 with 3 appeared below Ranks 4 and 5 with 2; `Result` (3) at Rank 16; `secure_*` (2) below Ranks 10 and 11 (1)). Implication 1: "`i_protocol_client` and observer are used by 2 repositories."
- After correction: Updated Rank 4 repository count to 3, repositories to "`messaging_system`, `common_game_server`, `pacs_system`", and added individual callback setters to methods. Re-sorted the table in descending order of repository count (3 repos: Ranks 1–6, 2 repos: 7–11, 1 repo: 12–16) and added a sentence stating the sort key. Updated Implication 1 to "`i_protocol_client` is also used by 3 repositories", distinguished observer (2 repositories) from individual callback setters (`pacs_system`, `file_trans_system`, `pacs_bridge`), and added "client-side individual callback setters and `start(host, port)`/`stop()`" to the minimal compatibility set. Added the lines where `pacs_system` receives via `auto` and calls them to C45. Updated §2.4 table Rank 4 as well.
- Evidence: `pacs_system@047a8c1:src/integration/network_adapter.cpp:87` (`facade.create_client`), `:103`, `:107`, `:119`, `:127`, `:134`. Verified that `i_protocol_client.h:267` (`set_connected_callback`) and `:279` (`set_error_callback`) on the provider side are pure virtual functions. `create_client` returns `Result<shared_ptr<i_protocol_client>>` (`tcp_facade.h:167-168`).
- Note: The verifier asked to "re-judge whether individual callback setters belong in the minimal compatibility set". They do. However, because the individual setters in `file_trans_system` and `pacs_bridge` belong to the concrete class (`messaging_client`) rather than `i_protocol_client`, the text distinguishes that what is needed as an interface contract are the two setters on `pacs_system`'s side (`set_connected_callback`, `set_error_callback`), while the rest are kept under Implication 3 as concrete-class compatibility issues.

## 3. C70, Implication 11 (R4-M3, Major)

- Verdict: Partial Match. Finding valid; reflected.
- Before correction (C70): "The provider's `messaging_session` is described as \"length-prefixed message framing\". Whether consumers rely on this framing or treat it purely as a byte stream varies by consumer (`pacs_system` appears to be the latter)."
- After correction (C70): Marked a **conflict** stating that while the header comment describes length-prefixed framing, the implementation does not do so, pointing to `[R4-C101]`. Stated that this comment is not used as evidence for a framing contract.
- Before correction (Implication 11): "A byte-stream contract that does not preserve chunk boundaries is safe." (Evidence: `[R4-C70]`)
- After correction (Implication 11): Changed evidence to `[R4-C101]`, revising to "Because the provider implementation delivers read chunks verbatim without prepending a length prefix, a byte-stream contract matches consumer usage. The header comment states the opposite and conflicts."
- New claim `[R4-C101]`. Evidence: `network_system@784f226:src/session/messaging_session.cpp:103-119` ("Send data directly without pipeline transformation", direct `socket_->async_send` call `:115`), `:125-140` (`send` rejects empty data then delegates to `send_packet`), receive `:173` (`pending_messages_.emplace_back(data.begin(), data.end())`) and `:204-231` (`receive_callback_(message)`), `grep -n -E 'prefix|length'` returned none, header comment `messaging_session.h:16`.
- Limitation: Read only the session class and did not inspect framing in the underlying socket layer; stated in the claim and §5.

## 4. Implication 14 (R4-M4, Major)

- Verdict: Partial Match. Finding valid; reflected.
- Before correction: "Consumers are already pinning revisions due to provider changes: `pacs_system` (093691d9), `file_trans_system` (52d4947e), `database_server` (1876675d), `dicom_viewer` (c1f2c750e7f9)."
- After correction: Retitled to "Pinning practices split into two, and migration risk also splits into two", stating that reasons verified by evidence exist only for `pacs_system` (`[R4-C05]`) and `dicom_viewer` (`[R4-C31]`), while reasons were not confirmed for `file_trans_system` and `database_server`. Added the risk that unpinned consumers (`common_game_server` `GIT_TAG main`, `pacs_bridge` `GIT_TAG main` and CI) are immediately affected by changes on provider `main`.
- New claims: `[R4-C104]` (per-consumer pinning method and whether rationale was verified), `[R4-C105]` (unpinned consumers and dates).
- Evidence: `pacs_system` `cmake/dependencies.cmake:391`, `dependency-manifest.json:72-78`. `file_trans_system` `cmake/dependency-revisions.json:6`, `.github/workflows/sanitizers.yml:29`, `CMakeLists.txt:35`, `:443` (comment describes properties of the pinned copy, not the reason for pinning). `database_server` `deps/kcenon-versions.json:30-34`. `dicom_viewer` `.github/workflows/ci.yml:71-76`. `common_game_server` `cmake/kcenon_deps.cmake:34-38`. `pacs_bridge` `cmake/FindPacsSystem.cmake:156` (`GIT_TAG main`), `.github/workflows/ci.yml:115`, `:290`. `messaging_system` `cmake/UnifiedDependencies.cmake:227-228` (default `main`). Commit dates via `git log -1 --format=%cs`: `common_game_server` 2026-09-11, `network_system` 2026-10-11.
- Note: Although the verifier did not mention `messaging_system`, default `GIT_TAG main` was verified in the same file and included in `[R4-C105]`. Because whether the fallback path is actually exercised was not verified, noted in Limitations.

## 5. Partial Matches (5 Items)

### 5.1 R4-C03
- Verdict: Partial Match (Minor). Reflected.
- Before correction: "1. Environment variable / sibling directory path ... `add_subdirectory`, 2. existing target .... In any case, the consumer creates and uses an INTERFACE wrapper target named `network_system`."
- After correction: Corrected order to 1. existing target, 2. path and `add_subdirectory`, 3. `find_package(network_system)`, 4. `find_package(NetworkSystem)`, and revised to "uses an INTERFACE wrapper when found via package, and uses the provider target directly when included via `add_subdirectory`".
- Evidence: `pacs_system@047a8c1:cmake/dependencies.cmake:872-879`, `:881-888`, `:893-901`, `:907-913`, `:917-921`.

### 5.2 R4-C09
- Verdict: Partial Match (Minor). Reflected.
- Before correction: "Target name candidates: `NetworkSystem::network`, `network_system`, package name `NetworkSystem`."
- After correction: "Four candidates: `network`, `network_system`, `NetworkSystem::network`, `NetworkSystem` (`:89-93`). Package name is `NetworkSystem` (`:124`)."
- Evidence: `messaging_system@2f19c99:cmake/UnifiedDependencies.cmake:89-93`.

### 5.3 R4-C27
- Verdict: Partial Match (Minor). Reflected.
- Before correction: "Nowhere in CMake is there a line finding or fetching `network_system` (appears only in comments, source file lists, and warning messages)."
- After correction: Revised parenthetical to "(appears only in comments, source file lists, warning messages, and conditional linkage of module targets)" and added conditional linkage of `kcenon::network_modules` at `CMakeLists.txt:681-682`.
- Evidence: `pacs_bridge@7f42911:CMakeLists.txt:681-682`, `network_system@784f226:cmake/network_system_modules.cmake:30` (`add_library(kcenon::network_modules ALIAS ...)`).

### 5.4 R4-C38
- Verdict: Partial Match (Minor). Reflected.
- Before correction: "`Result` is an alias for `common::Result<T>` (`types/result.h:57-58`)."
- After correction: "When `KCENON_WITH_COMMON_SYSTEM` is enabled (`detail/utils/result_types.h:33`), it is an alias for `common::Result<T>` (`:56-59`, `:64-67`; `types/result.h:27` includes this file). When disabled, its own `Result` class (`:113` onward) is used. Connects to ABI alignment in C16 and C24."
- Evidence: `result_types.h:31-34` (`#if KCENON_WITH_COMMON_SYSTEM`, `:33`), `:56-59`, `:64-67` (aliases in `namespace internal`), `:113-114` (`#else` and comment "Fallback: Simple Result<T> implementation", directly opened and verified), `types/result.h:25-27` (include).

### 5.5 R4-C54
- Verdict: Partial Match (Minor). Reflected.
- Before correction: Listed 4 files.
- After correction: Added `scripted_http_peer.h`, `test_fixtures.h`, and `test_public_transport.cpp` for a total of 7.
- Evidence: `grep -rIl asio file_trans_system/tests` returned 7 files (`test_s3_failures.cpp`, `test_error_advanced_scenarios.cpp`, `protocol_peer.h`, `test_cloud_http_client.cpp`, `test_fixtures.h`, `test_public_transport.cpp`, `scripted_http_peer.h`).

## 6. Unnumbered Table (R4 §3.1)

- Handled together under M2 (Section 2 above).

## 7. Remaining 5 of 8 Implication Partial Matches

### 7.1 Implication 6
- Verdict: Partial Match (Minor). Reflected.
- Before correction: "If not provided, `pacs_system`'s `tls_server.cpp` uses asio, so it must be rewritten after removing asio."
- After correction: "To remove asio across the entire ecosystem, a rewrite is required. If the interfaces are preserved, `pacs_system` also has the option of keeping asio as its own dependency (it already has a separate path securing asio for Crow, `[R4-C56]`)."
- Evidence: `pacs_system@047a8c1:src/network/detail/tls_server.cpp:5-8` (depends only on `network_system` interface headers and asio), `cmake/dependencies.cmake:962-981`.

### 7.2 Implication 7
- Verdict: Partial Match (Minor). Reflected.
- Before correction: "Wrote code relying on 'no late callbacks after callback clearing'."
- After correction: "Relies on 'session callbacks do not execute after server `stop()` returns' (`[R4-C106]`; the same consumer also keeps defensive code waiting an extra 50ms after `stop()`)." Added `[R4-C106]` to supporting claims.
- New claim `[R4-C106]`. Evidence: `pacs_system@047a8c1:src/network/v2/dicom_server_v2.cpp:615-616`, `:291-292`.

### 7.3 Implication 8
- Verdict: Partial Match (Minor). Reflected.
- Before correction: "Write serialization and backpressure are compatibility requirements. ... The new runtime must ... specify guarantees."
- After correction: Retitled to "Write serialization is a contract required by consumers", noting that this is not behavior currently provided by the provider but behavior obtained by a consumer patch, and that no write queue is visible on the one checked path (`[R4-C103]`). Noted that no evidence was found for a consumer requirement on backpressure.
- Evidence: `[R4-C04]`, `[R4-C05]`, and `[R4-C103]` evidence in Section 8 below. Quoted text (`features.json:456`, `:1660`) states "overlapping writes corrupt PDU frames" and contains no backpressure requirement.

### 7.4 Implication 10
- Verdict: Partial Match (Minor). Reflected.
- Before correction: "Retries and reconnection are the consumer's responsibility, so providing them by default in the new runtime has minor compatibility impact."
- After correction: "At the one inspected site (`messaging_system`), the consumer implements retries and reconnection itself. Because other consumers were not verified, ... do not generalize."
- Evidence: `messaging_system@2f19c99:src/impl/adapters/websocket_transport.cpp:420-465`. Already stated in §5 that retries in other consumers were not checked.

### 7.5 Implication 12 (Direct Use of asio)
- Verdict: Partial Match (Minor). Reflected.
- Before correction: "Consumers' direct use of asio (tests, Crow, `container_system` examples) is independent of replacing `network_system`."
- After correction: Distinguished that only tests and `container_system` examples are independent, whereas `pacs_system`'s Crow uses the asio copy fetched by `network_system` if present, and `file_trans_system` searches for asio because of `network_system` headers.
- Evidence: `pacs_system@047a8c1:cmake/dependencies.cmake:962-981`, `file_trans_system@14e384c:cmake/FileTransDependencies.cmake:198-202` (lines flagged by verifier; also confirmed by comment at `:11` of the same file: "Find ASIO (required for network_system headers)").

### 7.6 Implications 1, 11, 14
- Handled in Sections 2, 3, and 4 above.

### 7.7 Implication 9 (Not counted as Partial Match by verifier, but edited due to N1)
- Before correction: "... the new runtime defines facade start timing and .... Supporting claim: `[R4-C65]`."
- After correction: Added "the provider side also differs by facade (`[R4-C102]`)" and added `[R4-C102]` to supporting claims.

## 8. "Missed Facts" in Verification Report §4 (R4)

- N1 (inconsistent auto-start across facades): Added as new claim `[R4-C102]`. Existing `[R4-C65]` noted only auto-start in the tcp client and UDP server, omitting that tcp server and websocket/http/quic facades have no `start` calls. Direct verification: in `network_system@784f226`, `grep -n -E '->start|\.start\(' src/facade/*.cpp` returned three lines (`udp_facade.cpp:86`, `:114`, `tcp_facade.cpp:114`; otherwise only `create_server` definition lines appeared). Noted that the scope read was this call-line search and whether objects returned by each facade are started via another path was not examined.
- N2 (no write queue visible on TCP send path): Added as new claim `[R4-C103]`. Direct verification: `src/session/messaging_session.cpp:115` (`socket_->async_send`), `src/internal/tcp_socket.cpp:253-334` (`async_write` `:332`), and search for `queue|writing|pending_write|write_queue` across the whole file returned none. Noted that the scope read was this single path, and upper-layer serialization and whether the other copy under `libs/network-tcp` is built were not checked. `secure_tcp_socket::async_send` cited by the verifier was not opened and therefore not included in the claim.
- N3: Same as `[R4-C101]` under Implication 11. Did not assign a separate ID.
- N4: Reflected in `[R4-C96]` (`route_session_events` returns false on cast failure, `dicom_server_v2.cpp:611-613`).
- N5: Reflected in `[R4-C106]`.

## 9. Unapplied Items

- None. All of the verifier's R4 findings were directly verified and reflected. Two differences in handling compared with the verifier:
  1. Section 2 Note: Included individual callback setters in the minimal compatibility set while distinguishing that the concrete-class setters (`file_trans_system`, `pacs_bridge`) belong to concrete-class compatibility rather than the interface contract.
  2. Did not include `secure_tcp_socket::async_send` cited by the verifier under N2 in the claim because I did not open it.
- R4 claims not checked by the verifier (`C34`, `C55`, `C57`, `C58`, `C81`) were not checked here either. Removed `C81` from Implication 3's evidence (replaced with `[R4-C82]`), preserving its character as a structural observation.

## 10. Edit Counts

- Item count: 4 Major (Implication 3; Implication 1 / §3.1 table / C45; C70 / Implication 11; Implication 14) + 5 Partial Matches (C03, C09, C27, C38, C54) + remaining 5 Implication Partial Matches (6, 7, 8, 10, 12) + 2 Missed Facts (N1, N2) = 16 items. Adjustment to Implication 9 was coupled with N1 and not counted separately.
- New claims: 12 (`[R4-C95]`–`[R4-C106]`).

## 11. Post-Re-Verification Corrections (2026-12-06, Main Session)

Three items remaining Unresolved (Minor) in narrow re-verification (`v1-r03-r04.md` Section 7) were directly verified against evidence and fixed by the main session. Per protocol, re-verification runs once, so these were not returned to the verifier.

| Location | Before Correction | After Correction | Verified Evidence |
|----------|-------------------|------------------|-------------------|
| `[R4-C97]` source-side touch-point files | 6 (including 1 public header) | 8 (6 sources, 2 public headers); adding 5 integration tests and 1 unit test gives 14 | Re-applied §1.3 regex to `file_trans_system@14e384c` to obtain the 14-file list; directly opened forward declaration in `cloud/cloud_http_client.h:25-27` and include in `src/server/file_transfer_server.cpp:15-16` |
| Implication 3 | 5 adapters and 1 public header | 6 sources and 2 public headers | Same as above |
| `[R4-C104]` `pacs_system` pinning reason | Reason is overlapping writes | Evidence for SHA pinning is the SOUP version registry comment block; overlapping writes are the reason for the patch | Directly opened `pacs_system@047a8c1` `cmake/dependencies.cmake:381-385` |
| Implication 1 rank references | §3.1 Ranks 1–5 | §3.1 Ranks 1–4 and 7 | Re-sorted §3.1 table |
| §5 rank references | Ranks 7 and 16 | §3.1 Ranks 8 and 6 | Re-sorted §3.1 table |

Left unedited: Sorting order in the §2.4 table (Ranks 5 and 6). Not flagged in initial verification, not introduced by edits, and does not affect claim contents. The wording from `features.json:1660` left as a note by the verifier was not added because it was not opened directly.

### Supplement Aligned with R1 and R2 Re-Verification (2026-12-06, Main Session)

Added a parenthetical supplement to `R4-C103` stating that `src/internal/tcp_socket.cpp` read by the claim is an unbuilt copy, and that the built `libs/network-tcp/src/tcp_socket.cpp` shares the same structure with no write queue. Verified evidence: the only line in CMake pointing to `tcp_socket.cpp` is `libs/network-tcp/CMakeLists.txt:32`; searching `queue|writing|pending_write|write_queue` in the built copy returned 0 hits; `asio::async_write` (`:351`) inside `asio::post` (`:325`). The claim's conclusion does not change. This supplement did not undergo cross-verification.
