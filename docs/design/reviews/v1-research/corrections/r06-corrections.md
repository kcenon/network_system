---
doc_id: "NET-ARCH-023"
doc_title: "R6 Cross-Verification Correction Log (corrections_R6)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# R6 Cross-Verification Correction Log (corrections_R6)

Target: `research/r06-prior-art.md`. Input: `reviews/v1-research/v1-r06.md`. Written: 2026-12-06.
Method: Re-opened and checked the original source directly for every item (raw.githubusercontent.com for GitHub files, curl for documents). Did not copy the verifier's wording verbatim. Claim IDs were not changed; retracted claims retain their ID and are marked "Retracted". New claims were numbered C102~C112 after C101.

## 1. Applied Items

### M1. C20 and Strand Locking Description in Candidate A
- (1) R6-C20, 3.1 Candidate A
- (2) Verifier: major. Wrote as if the 193-mutex array were unconditional, whereas it is conditional.
- (3) Before: "Instead of placing a separate mutex per strand implementation instance, it selects one via hash from a 193-mutex array ... and shares it." Candidate A assumed this cost unconditionally.
- (4) After: Split C20 into (a) per-strand `slim_mutex` when `ASIO_HAS_STD_ATOMIC_WAIT` or `ASIO_HAS_FUTEX` is present, and (b) 193-mutex array only when neither is defined; documented the definition conditions of both macros (Linux kernel 2.6.22 or later, C++20 `__cpp_lib_atomic_wait`, etc.) and `slim_mutex` variants. Separately noted that legacy `strand_service` unconditionally uses the 193-mutex array. Updated Candidate A to "one per strand in futex/atomic wait environments; shared across 193 mutexes only when unavailable".
- (5) Evidence: `strand_executor_service.hpp:54-56` (`slim_mutex mutex_;` under `#if defined(ASIO_HAS_STD_ATOMIC_WAIT) || defined(ASIO_HAS_FUTEX)`), `:185-188` (`num_mutexes = 193` under `#if !defined(...) && !defined(...)`), `config.hpp:1151-1160`, `1934-1963`. The verifier's finding was correct.

### M2. C101 / 4.1 Migration Cases
- (1) R6-C101, Section 4.1, new C102~C104
- (2) Verifier: major. "Could not find primary sources" is an overstated absence conclusion; Boost.Redis Corosio porting report and P4100R0 exist.
- (3) Before: "...could not find primary sources. ... did not open and verify them, so they were not used as evidence."
- (4) After: Changed C101 to "Retracted" (ID kept) and added C102 (Boost.Redis porting report), C103 (P4100R0 adopter table), and C104 (P4125R0 exchange case) as new facts. Explicitly recorded limitations for each claim (experimental port, migration target is another library rather than a complete custom implementation, conflict of interest as authors/proposers are on the Capy/Corosio development side). Narrowed the absence conclusion in 4.1 to "within the search scope, no primary source was found for migrating to a completely custom implementation" and marked whether Corosio depends on asio as unverified.
- (5) Evidence: Boost mailing list thread (2026-02-17, author states "I'm affiliated with the C++ Alliance", "The port succeeded", "The ASIO interop layer has friction"), P4100R0 Section 2.2 table, P4125R0 body (3 interviews, "no performance benchmarks have been completed", Disclosure). Directly opened all and verified the wording. Limitation: the mailing list URL was identified only by thread ID (domain and thread ID recorded in S-47).

### M3. 3.1 .NET Reclassification, Candidate B/C Prior Art Lists
- (1) 3.1 Candidate B, Candidate C, R6-C54 citation style, new C108, C112
- (2) Verifier: major. In .NET, the reactor (event thread) only waits and enqueues while ThreadPool performs I/O, so it is prior art for Candidate C rather than Candidate B. Candidate B's "common rationale" list also mismatches the evidence.
- (3) Before: Listed ".NET (event thread + ThreadPool work items)" under Candidate B. Candidate B's evidence sentence wrote "common description of muduo, folly, libev, Seastar, and uSockets" as if all 5 projects stated the same reason.
- (4) After: Removed .NET from Candidate B and moved it to Candidate C prior art (C54, C108, C112, with C55 noting possible structural changes in latest main). Split B into "projects using this model" and "those directly citing lock avoidance and cache locality as reasons are folly (C66) and Seastar (C48)". Replaced Candidate C's "trade-off" with the reasons actually cited by brpc docs (epoll bugs and `epoll_ctl` cost, refcount potentially never reaching 0, inability to store `weak_ptr` in epoll data).
- (5) Evidence: .NET v10.0.0 `SocketAsyncEngine.Unix.cs:30-31, 217-243, 278-335, 366-398` (enqueuing events, `UnsafeQueueUserWorkItem`, `HandleEvents` call, 15ms yield, lines 373-375 "harmlessly retry"). Because the main text says "schedules reads and writes to ThreadPool", explicitly noted in C112 that the body of `HandleEvents` itself was not opened. brpc `docs/en/io.md:13-15, 35-43`.

### M4. 3.2 "Callback and Object Lifetime", "Shutdown Order", and #7611
- (1) Two items in 3.2, R6-C90, R6-C100, new C111
- (2) Verifier: major. Ticket #7611 is about concurrent use/concurrent close of the same I/O object, not the lifetime of handler-referenced objects or shutdown order. The conclusion does not follow from the evidence.
- (3) Before: "Races where close or destruction happens while a handler references an object recurred in user reports for asio as well (R6-C90)", "the same problem as shutdown-path crash reports (R6-C90) remains". C90 described the destructor-path backtrace as a shutdown crash, and C100 made the same point.
- (4) After: Re-read the ticket from the beginning and revised C90 to "crash when multiple threads concurrently use or close the same I/O object; does not read as an issue of destroying objects referenced by handlers". Split detailed comments into new C111 (concurrent close by two threads, overlap of `stop_all` and `perform_io` during server shutdown, case resolved by wrapping read/write/close in a strand, no further response from maintainer). In 3.2 "Callback and Object Lifetime", separated prior designs (C24, C30, C63) from #7611, and surfaced the requirement supported by the ticket as "contract when multiple threads concurrently use or close the same socket" (linked with C06's lack of concurrency guarantee for individual I/O objects). Under "Shutdown Order", distinguished destruction-order documentation from concurrent-use contracts. Revised the #7611 sentence in C100 to "concurrent-use issue rather than shutdown order" and updated the reference to C111.
- (5) Evidence: All comments on trac #7611 (comment:2 "close a socket from one thread while simultaneously starting another async operation", "two threads simultaneously closing the socket", comment:9 Boost 1.65.1 test program, Boost 1.67.0 strand report). Explicitly noted in C111 that the Boost 1.65.0 release note quote was not verified.

## 2. Partial Matches (Minor) Applied

| # | Target | Before | After | Verified Evidence |
|---|---|---|---|---|
| 5 | C70, 2.6 table libev cell | "Timers default to 2-heap" | 4-heap is the default (`EV_USE_4HEAP` defaults to 1); 2-heap when that bit is disabled in `EV_FEATURES` | libev docs EV_FEATURES section, "2 - faster/larger data structures ... replaces 2-heap with 4-heap" |
| 6 | C81, C87, 3.1 Candidate D | Labeled S-35 as "C++26 working draft" | Corrected to "working draft for post-C++26 cycle" and strengthened evidence with libc++ table (P2300R10) and meeting report (C82) | eel.is TOC has "C.1 C++ and ISO C++ 2026 [diff.cpp26]", S-34 "All of these changes were also adopted for draft C++29" |
| 7 | C93 | Grouped tick under fd reuse defense | Restated countermeasures as three branches: generation filtering / deferred release / allow-then-retry; clarified that tick prevents late events from clearing readiness (C42) and belongs with C91 | tokio `scheduled_io.rs:226-229` (`Tick::Clear(t) if tick != ...`), `driver.rs` |
| 8 | C100 | "Using tokio in a child process after fork is not supported" | Using tokio in a child forked after parent used tokio is unsupported; only forking before parent uses it or child not using it is supported | docs.rs tokio runtime "Unix fork" section |
| 9 | C65 | Path `WFGlobal.cc:73-74` | `WFGlobal.h:73-74` (poller 4, handler 20) | Verified raw workflow@dd877e2 |
| 10 | 3.2 Starvation | "tokio 61, 31" | Corrected to "tokio 61"; added .NET 15ms yield (C108). 31 was a misattribution of a separate value | tokio `driver.rs`/scheduler config, .NET code line 333 |
| 11 | Un-ID'd claims in 3.1 prose | Some sentences in Candidate A/D and common properties lacked claim IDs | Created and linked C105 (queue order invariant), C106 (Go type-stable), C107 (tokio deregistration delay), C109 (libuv io_uring presence), C110 (libev fork sentence), C112 (.NET flow). Added libuv io_uring to common property (2), muduo set/Workflow rbtree to (3) | epoll_reactor.ipp:499-503, netpoll.go:195-199, tokio driver.rs:188/236-240/353-366, libuv linux.c:510/544/575, libev epoll section |

## 3. Claim-Level Minor Items (Line Numbers, Notation Cleanup)
- Re-opened original sources and corrected C01, C02, C04, C12 (added `start_op` location), C22 (`per_timer_data` wording and line numbers), C35, C42, C61 (added `task_processor.hpp:45, 173`, LICENSE lines), C66, C67 ("µWebSockets"), 2.6 table header (R6-C57~C72), C80 (verified Axboe's signature), C83 (isocpp.org current standard wording, S-45), C84 (column names listed), C85 (GCC 17 docs S-46), and C88 (P2762R2 title notation).
- C45: Downgraded grade from [Verified] to [Secondary] (self-published project figures; only numeric consistency was directly verified).
- Softened "must / required" phrasing in reentrancy, cancel-vs-completion race, and Candidate D into descriptions of prior art or "is surfaced as". Noted that the first sentence of Candidate D is outside R6's scope and retained only verified facts.

## 4. Handling of Additional Verifier Observations
- asio queue order invariant, Go type-stable pollDesc, tokio deregistration delay, .NET harmless retry and 15ms yield, libev fork sentence, libuv io_uring presence: directly opened and verified all, and added as new claims C105~C110.
- Boost.Redis cancellation-state description: recorded in C102 solely as "author's assessment" (not promoted to an asio-side fact).
- Content already in the document: C70 (libev epoll wrong-fd events and generation counter) is already covered by existing C70/C93, so no new claim was created.

## 5. Unapplied Items and Reasons
- None (no incorrect findings were found among the verifier's points). However, the following could not be fully resolved:
  - Whether Corosio in C102 depends on asio code: could not verify in source, left unverified in 4.1.
  - Thread URL: S-47 recorded only domain and thread ID (full URL could not be verified).
  - User quote in C111 that "the epoll race was fixed in the 1.65.0 release notes": marked unverified as the release notes were not opened.
  - Boost.MySQL porting report and other reports cited by P4125R0 were not opened (stated in 4.1).
  - In 3.1 Candidate C, .NET's `HandleEvents` body and the structure of latest `main` could not be verified.

## Post-Re-Verification Fixes (2026-12-06, Main Session)

Three minor items left unresolved in narrow re-verification (`v1-r06.md` Section 6) were directly checked against original texts and fixed by the main session. Under the protocol, re-verification occurs only once, so they were not sent back to the verifier.

| Location | Before | After | Verified Evidence |
|----------|--------|-------|-------------------|
| Parenthetical in R6-C111 | The 1.65.0 release note quote was not verified | Noted that the sentence actually appears under "1.10.10 / Boost 1.65" in Boost.Asio revision history and added source S-50 | Fetched `https://www.boost.org/doc/libs/release/doc/html/boost_asio/history.html` via curl and verified "Fixed a race condition in the Linux epoll backend, which may occur when a socket or descriptor is closed while another thread is blocked on epoll." between headings "1.10.10 / Boost 1.65" and "1.10.9 / Boost 1.64" |
| URL for source S-47 | `https://lists.boost.org/` | Full URL of the thread | Verified full URL returns HTTP 200 (34,159 bytes) with title "Porting Boost.Redis to Corosio and Capy" |
| Section 4.2 .NET row, Section 3.1 Candidate B | The limitation that `HandleEvents` body was not opened was missing from Section 4 | Added the limitation and evidence scope (comments `:30-31`, call flow `:278-319`) to 4.2, and added "according to code comments" to the sentence in Candidate B | No new facts. Transferred the evidence scope of R6-C112 |

The six notation adjustments in re-verification Section 6.7 were not changed as they do not affect verdicts.
