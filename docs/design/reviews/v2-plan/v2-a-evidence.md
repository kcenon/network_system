---
doc_id: "NET-GUID-076"
doc_title: "V2-A Evidence Cross-Check (Do the Cited Research Claims Support the Design Statements?)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# V2-A Evidence Cross-Check (Do the Cited Research Claims Support the Design Statements?)

> Author: 2026-12-06, independent verifier (V2-A). No planning document other than this report was modified.
> Criteria: `meta/plan-conventions.md` §1 (evidence rules), `meta/research-conventions.md` §3 (grades), `reviews/v1-research/summary.md` §4 and §6.

## 0. Scope

### 0.1 What Was Verified

1. **Automated cross-check (exhaustive).** Using scripts, 453 cited claim IDs were extracted from 34 design documents (3 `plan/architecture/*.md` files and 31 `adr/*.md` files) and matched against the 1,236 claim definitions in the research documents.
   - Non-existent claim IDs: 0.
   - Citations of claims not graded `[Verified]`: 1 (`R9-C28`, `[Secondary]`). `ADR-011` line 12 explicitly notes `[Secondary]` and does not rely on it as the sole source. For table rows without a grade column (R1 tables, R8 CVE table, `R4-C78`), grades were checked via section headers.
   - Citations of claims defined outside Facts sections: 1 (`R3-C02`, §1.3 working tree state). See Section 6 below.
   - Scripts used: `/private/tmp/claude-501/s/091548306968/scratchpad/v2a_index.py`, `v2a_show.py`, `v2a_sample.py`, `v2a_quotes.py` (all executed with `python3 -I`).
2. **Character-by-character check of English quotes.** Because `tools/check_quotes.py` takes a single RFC copy paired with a JSON list of quotes, it could not be applied directly across all design documents. Using the same normalization (whitespace collapsing), 19 English quotes from the design documents were located in the research documents, first-verification documents, and 24 RFC copies (`scratchpad/refs/rfc/`). Seventeen matched verbatim, and 2 (the same sentence in two places) were altered (V2-A-08).
3. **Semantic cross-check (sampled).** At least three citations were sampled from each of the 31 ADRs to verify that the subject, conditions, and version in the design sentence matched the claim. Per priority instructions, weight was given to R3 (D9, `ASM-17`, `ASM-19`, `ASM-101`), R7, R8, R4, and R2. Approximately 330 citations were checked (~296 across the 31 ADRs, ~8 in `runtime-architecture.md`, ~10 in `api-compatibility.md`, ~12 in `tls-and-protocols.md`, and ~10 citations of `R4-C66` and `R4-C74` in requirements documents). Per-ADR counts are in Section 7.
4. **Primary-source verification.** thread_system was read strictly via `git show b06b66df:<path>` (`thread_base.cpp`, `thread_pool.cpp`, `thread_context.h`, `cancellation_token.h`, `thread_logger.h`). No state-mutating commands were used. Consumer and common_system sources were read from copies in `scratchpad/refs/` (`messaging_system/src/impl/adapters/websocket_transport.cpp`, `common_system@9edf2e5 .../result/core.h`, `network_system .../i_protocol_server.h`).
5. **Targeted checks.** All design and requirements citations of `R4-C66` and `R4-C74` (9 and 8 locations, respectively). All citations relying on "statements not cross-verified" listed in V1 Summary §4 item 3 (`R4-C107`, `R1-C151`, `R1-C161`, `R8-C243`). Whether R7 unverified items U-06, U-22, U-25, U-26, U-27, and U-28 were handled as assumptions. Whether R2 "static inference" defect claims (`R2-C75`, `R2-C112`, `R2-C114`, `R2-C116`) were treated as suspected defects.

### 0.2 What Was Not Verified

- Out of 453 citations, approximately 330 (by citation site) were semantically checked; the remainder were checked only for existence and grade. In particular, coverage of `tls-and-protocols.md` (1,071 lines) and `api-compatibility.md` (787 lines) is a small sample.
- Requirements documents (`plan/requirements/`) were checked only at locations referenced by the design and at citations of `R4-C66` and `R4-C74`.
- OpenSSL and RFC primary texts were checked only for RFCs present in the RFC copies. OpenSSL manuals were not opened; research claims citing them were trusted (having passed the first verification).
- Neither building nor execution was performed. All judgments below regarding thread_system are from static reading.

## 1. Finding Summary

| Severity | Count | IDs |
|--------|---:|------|
| Blocking | 0 | |
| Major | 3 | V2-A-01, V2-A-02, V2-A-03 |
| Minor | 9 | V2-A-04 ~ V2-A-12 |

## 2. Findings

### V2-A-01 (Major) messaging_system reconnection was read as "`start` on a stopped client"; in reality, `start` is called again after disconnect without `stop`

- Location: `plan/architecture/adr/adr-042-facade-return-start-sync.md` item 2 "Repeated `start`" (around line 76). Related: `adr-043-callback-contract.md` line 22, `adr-041-legacy-runtime-and-execution-env.md` line 32.
- Design statements:
  - ADR-042: "Calling `start` again with the same host and port on a client that is already running (including connecting) does nothing and returns success." / "Calling `start` on a stopped client initiates a new connection (messaging_system reconnection, `R4-C66`)."
  - ADR-043: "messaging_system maintains its own reconnection loop (`R4-C66`). Whether that loop starts from the close notification is not in the research."
- Evidence statement (`R4-C66`): "messaging_system's WebSocket adapter maintains `schedule_reconnect()` with exponential backoff (…) and max retries (`max_retries`), and reconnection re-invokes `client_->start(host, port)`."
- Primary source (`messaging_system@2f19c99:src/impl/adapters/websocket_transport.cpp`):
  - `:327` `on_disconnected` observer callback → `:352-376` in `on_disconnected()`, if `config_.auto_reconnect`, calls `schedule_reconnect()`.
  - `:420-465` `schedule_reconnect()` runs on an executor task (or `std::thread` if none), sleeps (`sleep_for`), and calls `client_->start(config_.host, config_.port)`. There is no `client_->stop()` call in between (`stop()` appears only at `:121` for user-initiated disconnect).
- Why this is a defect:
  - `R4-C66` does not say a "stopped" client. The actual path is "after the peer disconnects and a close notification arrives, calling `start` on the same client without calling `stop`". Which of ADR-042's two rules applies depends on whether a "disconnected client" counts as "running" or "stopped", and that state is undefined.
  - If a disconnected client is treated as "running", re-calling `start` with the same host and port becomes "do nothing and return success". messaging_system receives success, keeps its state as `connecting`, and waits for a connect notification, silently halting auto-reconnection.
  - ADR-043's "not in the research" is accurate relative to the research documents, but the primary source shows it starts from the close notification. Both the callback contract (ADR-043) and the start rule (ADR-042) hinge directly on this path.
  - `ASM-24` and `PV-43` cover only "calling `start` again on an already-started tcp client". They do not cover a disconnected WebSocket client.
- Recommendation: (1) Elevate the above primary source into R4 as a claim and put it through verification (Conventions §1 item 5). (2) Define the state of a "client that has emitted a close notification" in ADR-042, and specify that calling `start` for the same target in that state without `stop` starts a new connection. (3) Add a test to `PV-43` for "re-calling `start` after close notification (from another thread)". (4) Replace "not in the research" in ADR-043 with the new claim.

### V2-A-02 (Major) Windows trust anchors were set to `org.openssl.winstore`, omitting two conditions stated in the same claim

- Location: `plan/architecture/adr/adr-022-tls-policy-and-secure-defaults.md` line 16, item 4 (line 101), satisfaction table (line 178). `tls-and-protocols.md` `PV-26` row (line 571).
- Design statements: "On Windows, use `org.openssl.winstore` (`R7-C63`) … If the loaded anchor count is 0, context creation returns a 'no trust anchors' error (`REQ-TLS-21`). How to count anchors is not in the research; `PV-26` determines this." / Satisfaction table: "`REQ-TLS-21` | Satisfied. Anchor counting method via `PV-26`".
- Evidence statement (`R7-C63`): "`OSSL_STORE_SEARCH_by_name(3)` … As a matter of fact, this must be used. It is not possible to enumerate all available certificates in the store." And regarding Windows store EKU override, name constraints, and expiration override attributes: "Such constraints are not checked by this OSSL_STORE implementation".
- Why this is a defect:
  - The cited claim itself states that winstore cannot be enumerated. "Error if anchor count is 0" may have no implementation mechanism on the Windows default path. Yet the design wrote "how to count is not in the research" and marked `REQ-TLS-21` "Satisfied", whereas the research contains a fact pointing in the opposite direction.
  - The condition that OpenSSL does not check Windows store constraints (EKU, name constraints, expiration overrides) was not carried over into the design. Roots restricted by the OS are trusted more broadly by this library—a condition directly affecting secure defaults (the topic of ADR-022).
- Recommendation: (1) Change the `REQ-TLS-21` verdict to "TBD on Windows default path", and under `PV-26`'s "decision-changing outcome" add "if unenumerable → alternative check on Windows instead of anchor counting (e.g., test probe) or Windows exception for `REQ-TLS-21`". (2) Register "unchecked constraints" as a risk (`RISK-nn`) or assumption, and re-evaluate whether Windows default anchors should remain the default.

### V2-A-03 (Major) Passing the connection's `cancellation_token` to user-offloaded tasks does not prevent the consequence in `R3-C43` on the user side

- Location: `plan/architecture/adr/adr-009-thread-system-integration-exceptions.md` item 2 table "Cancellation token" row (line 119), item 3 sub-item 4 (lines 152–153). `runtime-architecture.md` line 429.
- Design statements: "`cancellation_token` (`R3-C42`). Pass the connection's token to offloaded tasks. When the connection closes, the loop thread calls `cancel()`. The task checks via `is_cancelled()` | … | Do not use `register_callback`. There is no unregister API, and callbacks run on the thread that called `cancel()` (the loop) (`R3-C43`)."
- Evidence statement (`R3-C43`): "Callbacks execute on the thread that invoked `cancel()` (`:111-128`), and registering on an already-cancelled token executes immediately on the registering thread (`:171-175`). There is no unregister API on `cancellation_token`."
- Primary source (`thread_system@b06b66d:include/kcenon/thread/core/cancellation_token.h`): `cancel()` (line 111) invokes registered callbacks sequentially outside the lock with no `try`/`catch`. `register_callback` (around line 167) is a public method.
- Why this is a defect:
  - "Do not use" is an internal runtime convention. However, a copy of the same token is handed to user tasks (item 3 sub-item 4: the wrapper holds "a copy of the connection's `cancellation_token`"). If a user task calls `register_callback`, that callback runs inside `cancel()` on the loop thread when the connection closes, outside the dispatcher's `catch (...)`. Throwing escapes mid-close on the loop, and blocking stalls the loop—violating the premises of ADR-009 item 5 ("the dispatcher is the only place invoking user callbacks"), `REQ-RT-15`, and `REQ-IO-24`. With no unregister API, registrations also accumulate over the connection lifetime.
  - The design applied the cited claim's condition (callbacks run on the `cancel()` thread) only to internal use and failed to transfer it to the public path.
  - Whether user tasks receive the raw token object or only a wrapper is unspecified in the design; thus this finding relies on the reading that they receive the token directly ("The task checks via `is_cancelled()`" in the item 2 table).
- Recommendation: Give users a read-only view exposing only `is_cancelled()` (or a separate flag), call `cancel()` off the loop thread, or document "`register_callback` prohibited" in public docs and detect violations. Whichever is chosen, record it in ADR-009 item 2 table and item 3 sub-item 4.

### V2-A-04 (Minor) The "Satisfied" verdict for `REQ-TST-07` and X-01 considered only `thread_context`; `thread_base` uses a global singleton logger

- Location: `ADR-009` satisfaction table "`REQ-TST-07`, `REQ-OBS-01` (X-01) | Satisfied via item 4. Relies on `ASM-17`" (line 276), item 4 (lines 199–202).
- Evidence statement (`R3-C61`): "`thread_context`'s … default constructor uses `GlobalLoggerRegistry::instance().get_default_logger()` and `service_container::global().resolve<IMonitor>()`."
- Primary source: `thread_system@b06b66d:src/core/thread_base.cpp:191`, `:206`, `:215`, `:234` call `kcenon::thread::thread_logger::instance().log(...)`. `include/kcenon/thread/core/thread_logger.h:88-91` is an "Intentionally leak" static singleton that writes to `std::cerr` at `:202-215`. This logger is unrelated to `thread_context` and has no claim in R3.
- Why this is a defect: `R3-C61` speaks only of `thread_context`'s defaults. The fact that "`thread_context` is the only global lookup in thread_system" is not in the research, yet the design judged it satisfied by item 4 alone. Impact is low: because the design always returns success from `do_work()` and catches all exceptions (items 2 and 5), paths `:191`, `:206`, and `:215` are unreachable. `:234` is reached only if `after_stop()` fails (the default implementation reads as returning success).
- Recommendation: Add `thread_logger` call sites as a claim in R3, and add "global logger paths in `thread_base` are unreachable (items 2 and 5)" as a judgment in the rationale column of ADR-009's satisfaction table. Include `thread_logger` call sites in `PV-09`'s "re-read".

### V2-A-05 (Minor) The reason 3.6 is excluded from the supported list conflicts with the cited claim

- Location: `adr-021-openssl-minimum-version.md` Decision item 1 (line 49).
- Design statement: "Judgment: 3.6 was released around the same time as 4.0 and is excluded from the supported list, `R7-C83`, `R7-C84`."
- Evidence statements (`R7-C84`): "3.6.0 = 2025-10-01, 4.0.0 = 2026-04-14". `R7-C85`: "Non-LTS releases after 3.5 will be fully supported for 13 months."
- Why this is a defect: The cited `R7-C84` states that 3.6 came out 6.5 months earlier than 4.0. The actual reason it is excluded from the list is the 13-month support window in `R7-C85` (2025-10-01 + 13 months = 2026-11). The conclusion (3.6 is off the list) is correct and the decision does not change.
- Recommendation: Change the judgment sentence to "Non-LTS releases are supported for 13 months (`R7-C85`). 3.6.0 was released on 2025-10-01 (`R7-C84`), so its support window has ended."

### V2-A-06 (Minor) Suspected defects from "static inference" are written as confirmed defects in some places, while other places in the same documents mark them "suspected"

- Locations and design statements:
  - `ADR-024` line 161: "The existing limit-exceeded path defect (`R2-C112`) read back after the error path cleared the buffer." (Line 10 of the same ADR says "suspected")
  - `tls-and-protocols.md` line 270: "The structure of the existing defect (`R2-C116`: writing to a promise destroyed after timeout) cannot arise."
  - `ADR-025` lines 48, 61: "The existing defect lacked receive-side defense (`R2-C85`, `R2-C114`)." (Line 25 of the same ADR says "suspected length overflow")
  - `api-compatibility.md` line 416: "The unified client was based on 1.2 (`R2-C75`)." (`tls-and-protocols.md` line 978 says "suspected (`R2-C75`, static inference, unverified at runtime)")
- Evidence statements: `R2-C112` "(static inference, high confidence: code order is literal)", `R2-C116` "(static inference, high confidence, no runtime reproduction …)", `R2-C114` "(static inference, high confidence …)", `R2-C75` "(static inference, unverified at runtime, high confidence …)". V1 Summary §4 item 2: "Items marked static inference … must be treated as 'suspected defects'."
- Why this is a defect: This violates the notation rule in the conventions and V1 Summary. No decision depends solely on these sentences, so decisions do not change.
- Recommendation: Add "suspected, static inference" to all four locations.

### V2-A-07 (Minor) "Serialization exists only in plain TCP" reads more broadly than the cited claim

- Location: `adr-005-buffer-ownership-write-path.md` Context (line 9).
- Design statement: "Plain TCP also lacks a write queue and starts a new `async_write` per call (`R1-C103`). Serialization exists only in plain TCP (`R1-C152`)."
- Evidence statements (`R1-C152`): "The pattern of posting onto the socket's executor to start (`R1-C102`) exists only in plain `tcp_socket`." `R1-C102`: "This `post` serialization exists only in plain `tcp_socket`."
- Why this is a defect: What the claim refers to is "`post`ing operation initiation onto the socket executor", not write serialization. As the immediately preceding sentence and `R4-C05` ("overlaps socket writes under backpressure, which breaks PDU framing") show, writes overlap in plain TCP too. Read alone, the sentence implies plain TCP writes are serialized. The design (single queue, `REQ-BUF-01`) is unaffected.
- Recommendation: Change to "Posting operation initiation onto the socket executor (`post`) exists only in plain TCP. A queue that serializes writes to one at a time exists nowhere."

### V2-A-08 (Minor) Header text quotation differs from primary source

- Location: `adr-049-blocking-rules-and-unsupported-use.md` lines 9, 57.
- Design statement: `On the server side it is "blocks until shutdown complete".`
- Evidence statements (`R1` line 400, `R1-C155`(b)): `"The method blocks until shutdown is complete."` Primary source `network_system@784f226:include/kcenon/network/interfaces/i_protocol_server.h:185` matches. `ADR-003` line 9 quotes it accurately.
- Why this is a defect: Conventions prohibit altering quoted text (`meta/research-conventions.md` §2). The meaning is unchanged.
- Recommendation: Fix to `"blocks until shutdown is complete"`.

### V2-A-09 (Minor) Blank-line rule translated as "reject or replace"

- Location: `adr-026-protocol-detail-policies.md` Context "Prohibited characters" (line 16).
- Design statement: "Blank lines between the start-line and first header, CR/LF/NUL inside field values, obs-fold, and bare CR MUST be either rejected or replaced (`R8-C177`, …)."
- Evidence statement (`R8-C177`, RFC 9112 §2.2): `"MUST either reject the message as invalid or consume each whitespace-preceded line without further processing of it (i.e., ignore the entire line, …)"`.
- Why this is a defect: The alternative for blank lines is not replacement, but "ignore those lines". The decision (reject) is unaffected.
- Recommendation: Separate out blank lines as "reject or ignore".

### V2-A-10 (Minor) Hash seed rule cites only a threat incident; `SSL_OP_CLEANSE_PLAINTEXT` description is ambiguous

- Location: `adr-027-secrets-random-and-keylog.md` lines 12, 10.
- Design statements: "The hash seed must be per-process secret (`REQ-SEC-11`, `R8-C93`)." / "`SSL_OP_CLEANSE_PLAINTEXT` cleanses received plaintext handed to the app (`R7-C110`)."
- Evidence statements: `R8-C93` "Before LSQUIC 4.2.0 | Hash table collisions in connection management: 'initiating connections with colliding Source Connection IDs (SCIDs)' caused significant server CPU load (Hash DoS)". `R7-C110` "Enabling this option cleanses via `OPENSSL_cleanse` after handing off to the app." `R7-C118` `"the application is still responsible for cleansing all other buffers … buffers passed to functions like SSL_read(3)"`.
- Why this is a defect: `R8-C93` is an incident report of hash-collision DoS; the countermeasure "per-process secret seed" does not follow automatically from it and must be marked as a judgment. The second sentence can be misread as OpenSSL cleansing the app's buffer, contradicting `R7-C118`. The decision (line 42) properly distinguishes the two buffers.
- Recommendation: Mark the first sentence as "Judgment" and state the rationale. Change the second sentence to "cleanses OpenSSL's internal copy of received plaintext after handing it to the app".

### V2-A-11 (Minor) Claim outside the first-verification sample was cited without marking; existing behavior in one path was generalized to all paths

- Locations and design statements:
  - `adr-048-error-values.md` line 10: "`error_info` has `int code`, `message`, `module`, and `details` (`R3-C80`)." `R3-C80` is among the 11 "not cross-checked" items in `v1-r03-r04.md` §1.2. `R3-C90`, in the same category, was marked on line 11 of `ADR-012`. Opening `common_system@9edf2e5:include/kcenon/common/patterns/result/core.h:80-99` during this verification confirmed all four fields match the claim. There is no content defect, only a missing marker.
  - `adr-044-send-contract.md` line 11: "`send` always returned success (`R2-C18`)." `R2-C18` describes only a single path: "TCP client `do_send_impl` starts `async_send` and immediately returns `ok()`".
- Recommendation: Note "outside sample, primary source checked by V2-A" in `ADR-048`. Narrow the subject in `ADR-044` to "TCP client `send`".

### V2-A-12 (Minor) "Previously each component's `run()` occupied one pool thread" omits the claim's caveat

- Location: `ADR-009` line 31, `ADR-002` line 9, `ADR-041` line 9.
- Design statement (ADR-002): "Previously each component created its own `io_context` and its `run()` occupied one pool thread for a long time (`R1-C91`, `R1-C92`)."
- Evidence statement (`R1-C92`): "Whether every component works this way was not checked by reading each component's startup code line by line, but judged from grep results of `run()` call sites (§4)."
- Why this is a defect: The qualifying condition was omitted (V1 Summary §6 item 2). No decision depends on this sentence.
- Recommendation: Add a qualifier such as "based on grep".

## 3. Evidence Cross-Check of D9 and thread_system Assumptions

| Item | Claim Relied Upon by Design | Cross-Check Result |
|------|-----------------------------|--------------------|
| `ASM-19` (loop function returns then waits on condition; `stop()` wakes and joins) | `R3-C56`, `R3-C57` | Claim matches primary source (`thread_base.cpp:143-176`, wait condition `should_continue_work()`, exits after wakeup if `is_stop_requested() && !should_continue_work()`). Paired with the design's `should_continue_work()` ("true only if not yet run" in ADR-009 item 2), it behaves statically as assumed. Runtime verification remains with `PV-09`. No defect |
| `ASM-17` (`thread_context` explicit constructor) | `R3-C61` (documents default constructor only) | Design accurately noted "not in the research". Primary source `thread_context.h` (b06b66d) contains `explicit thread_context(std::shared_ptr<ILogger> logger, std::shared_ptr<IMonitor> monitoring = nullptr)`. The assumption reads true at b06b66d. Promoting it to a claim in R3 closes this portion of `PV-09` |
| `ASM-101` (`start` does not wait for the new thread to become ready) | No evidence (stated as such by design) | `thread_base::start()` (`thread_base.cpp:110-249`) creates the thread and immediately returns `ok()`. `thread_pool::start()` (`thread_pool.cpp:200-256`) only calls `start()` on each worker with no wait call. Statically true. Measurement belongs to `PV-09` (6) |
| 7 obstacles to using `thread_base` (ADR-009 reconsideration table) | `R3-C21`, `C56`–`C60` | All match the claims. The distinction between "unresolved" and "conditional" is also within the scope of the claims |
| Pool, executor, token | `R3-C14`, `C16`–`C18`, `C23`, `C25`, `C29`–`C31`, `C42`–`C49`, `C86`, `C87`, `C97`, `C101`, `C102` | Subjects and conditions match. Static-reading markers (`ASM-02`) are also attached. Exception: V2-A-03 (token handed to user) |
| Overlap with in-flight modified files (ADR-009 item 6) | `R3-C02`, scope doc §2 | `git diff --stat 8cbb9460 b06b66df` matches the 4 files in the scope document. Behaviors used by the design do not overlap with those files |
| Satisfaction verdict for X-01, `REQ-TST-07` | `R3-C61`, `ASM-17` | V2-A-04 |

## 4. Targeted Check: `R4-C66`, `R4-C74`

- `R4-C74`: Verified parts are "pacs_bridge uses `secure_messaging_client(id, verify_cert)`" and "file_trans_system's QUIC TLS config, `FILE_TRANS_ENABLE_QUIC` default OFF". Unverified part is "file_trans_system's TCP-side TLS". All 8 citation sites (`ADR-022` lines 162, 177, 191; `ADR-025` lines 21, 29, 57; `ADR-050` lines 18, 86; `tls-and-protocols.md` lines 639, 702, 939; `api-compatibility.md` lines 201, 506, 555; requirements documents) use only the verified parts. The fact that the `bool` value passed by pacs_bridge is unknown is also recorded in `ASM-53` and `tls-and-protocols.md` line 639. **No defect.**
- `R4-C66`: Verified parts are reconnection in messaging_system's WebSocket adapter (backoff, re-calling `client_->start`) and the comment delegating ping to facade keepalive. Unverified parts are retries in file_trans_system and pacs_system. The unverified parts were isolated in `runtime.md` line 41 as "unused claims", and the design did not treat them as fact. One place extrapolated beyond the verified part: "stopped client" in `ADR-042` (V2-A-01). "Actually sends for the first time (`R2-C47`, `R4-C66`)" in `tls-and-protocols.md` line 836 and `ADR-041` line 32 are within the scope of the claim.

## 5. Watch Items from V1 Summary §4

| Item | Design Handling | Verdict |
|------|-----------------|---------|
| R7 U-25 (`SSL_shutdown` return) | `ASM-40`, `PV-20`. ADR-020 item 4 states "This rule relies on `ASM-40`" | Appropriate |
| R7 U-28 (BIO pair EOF) | `ASM-41`, `PV-21`. Truncation detection does not rely on the EOF error path | Appropriate |
| R7 U-06 (memory BIO EOF default) | `ASM-42`. Avoided by choosing BIO pair | Appropriate |
| R7 U-22 (kTLS) | `ASM-43`, out of scope | Appropriate |
| R7 U-26 (ticket key defaults) | `ASM-44`. Avoided by disabling tickets by default, `PV-23` | Appropriate |
| R7 U-27 (`SSL_OP_LEGACY_SERVER_CONNECT` default) | `ASM-45`. Explicitly cleared | Appropriate |
| Un-cross-verified `R4-C107` | Marked "supplemental statement not cross-verified" in `ADR-006` line 184 | Appropriate |
| Un-cross-verified `R8-C243` | Marked in `ADR-026` lines 18, 73, 96; `ASM-58` | Appropriate |
| Un-cross-verified `R1-C151`, `R1-C161` | `ADR-005` line 10 and `ADR-006` line 9 use only the verified detailed descriptions (buffer ownership, unlimited default) and co-cite `R2-C88` | Appropriate |
| R2 static-inference defects | Mostly marked "suspected". Exceptions in V2-A-06 | Partial |
| Whether R6 migration cases are used as effort evidence | Not found in design documents | Appropriate |

## 6. Confirmed Non-Defects

- There are no non-existent claim IDs (all 453 checked).
- No `[Unverified]`-graded claim is used as evidence. There is one `[Secondary]` citation (`R9-C28`), which explicitly notes `[Secondary]` and is not the sole evidence.
- Although `R3-C02` is a claim in §1.3 (Scope and Baseline), its content is a factual observation of the working tree, and `ADR-009` uses it strictly as a list of "files being modified". Judged not to violate the spirit of the convention prohibiting Implications sections.
- Roughly 50 OpenSSL version, schedule, and API statements citing R7 (`ADR-020`, `ADR-021`, `ADR-022`), excluding V2-A-02 and V2-A-05, match their claims in subject, version, and conditions. In particular, `SSL_set1_host` deprecation in 4.0 and lack of a replacement function in 3.5 docs (`R7-C125`), `SSL_get_error` error-queue dependency changes (version split in `R7-C50`/`R7-C124`), and version scoping of 17K BIO pair and TLS 1.3 record upper bounds (`R7-C108`, `ASM-100`) preserve conditions accurately.
- HTTP/2 and HTTP/1.1 normative statements citing R8 (`ADR-026`, `ADR-024`) preserved MUST/MAY distinctions and conditions such as "except when closing the connection" (except for V2-A-09). CVE table rows carry `[Verified]` grade via the §2.10 header.
- 17 of 19 English quotes appear verbatim in the research documents or RFC copies.
- `R6-C94` ("reporter claim") in `ADR-004`, `R3-C90` (outside sample) in `ADR-012`, and `R2-C111` ("medium confidence") in `ADR-022` carried over their grade caveats.

## 7. Statistics

| Document | Citations Checked (approx.) | Defects |
|----------|----------------------------:|---------|
| ADR-001 | 8 | 0 |
| ADR-002 | 6 | 1 (V2-A-12) |
| ADR-003 | 9 | 0 |
| ADR-004 | 8 | 0 |
| ADR-005 | 8 | 1 (V2-A-07) |
| ADR-006 | 10 | 0 |
| ADR-007 | 10 | 0 |
| ADR-008 | 7 | 0 |
| ADR-009 | 38 | 3 (V2-A-03, V2-A-04, V2-A-12) |
| ADR-010 | 7 | 0 |
| ADR-011 | 8 | 0 |
| ADR-012 | 5 | 0 |
| ADR-020 | 17 | 0 |
| ADR-021 | 15 | 1 (V2-A-05) |
| ADR-022 | 22 | 1 (V2-A-02) |
| ADR-023 | 9 | 0 |
| ADR-024 | 10 | 1 (V2-A-06) |
| ADR-025 | 12 | 1 (V2-A-06) |
| ADR-026 | 15 | 1 (V2-A-09) |
| ADR-027 | 9 | 1 (V2-A-10) |
| ADR-040 | 7 | 0 |
| ADR-041 | 6 | 1 (V2-A-12) |
| ADR-042 | 4 | 1 (V2-A-01) |
| ADR-043 | 6 | 1 (V2-A-01) |
| ADR-044 | 4 | 1 (V2-A-11) |
| ADR-045 | 8 | 0 |
| ADR-046 | 5 | 0 |
| ADR-047 | 6 | 0 |
| ADR-048 | 6 | 1 (V2-A-11) |
| ADR-049 | 6 | 1 (V2-A-08) |
| ADR-050 | 5 | 0 |
| `runtime-architecture.md` | 8 | 1 (V2-A-03) |
| `api-compatibility.md` | 10 | 1 (V2-A-06) |
| `tls-and-protocols.md` | 12 | 2 (V2-A-02, V2-A-06) |
| Requirements docs (`R4-C66`, `R4-C74` citations) | 10 | 0 |
| Total | ~336 | 12 unique findings (3 Major, 9 Minor) |

- When a finding spanned multiple documents, it was counted under each document; therefore, the sum of the Defects column exceeds the number of unique findings.
- Check counts are approximate pairs of citation sites and claims. Where multiple claims were checked on the same line, each claim was counted.
