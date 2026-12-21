---
doc_id: "NET-ARCH-020"
doc_title: "R3 Correction Log (Reflecting v1-r03-r04.md)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# R3 Correction Log (Reflecting v1-r03-r04.md)

Target: `research/r03-thread-system-common-system.md`. Evidence was directly re-opened and verified in code rather than copying the verifier's proposed corrections verbatim (`thread_system` via `git show b06b66df:<path>`, `common_system` at `9edf2e5`).

## 1. §1.2 (R3-M1, Major)

- Verifier verdict: Mismatch
- Before correction: No I/O multiplexing or socket code was found in either repository (`[R3-C98]`).
- After correction: `thread_system` has no I/O multiplexing or socket code (`[R3-C98]`). `common_system` has no socket code, but contains OS notification code for watching configuration files (`[R3-C100]`).
- Directly verified evidence: Opened `config_watcher.h:50-63` (platform includes), `:217` (dedicated thread), `:439`, `:448`, `:521`, `:571`, `:608`, `:640`, `:741`, `:756`, `:407`, `:409-412`. For socket code, `grep -rIn -i -E "\btcp\b|acceptor|\bsocket"` returned only 3 comment hits (`R3-C95`). The verifier's line `:691` for `ReadDirectoryChangesW` is a function-doc comment; the actual call is at `:741`.

## 2. New Claim R3-C100 (R3-M1)

- Content: `inotify+eventfd+poll`, `kqueue/kevent`, `ReadDirectoryChangesW`, dedicated thread, purpose (file watching), and note that it is not a general-purpose layer in `common_system` `config_watcher.h`. `[R3-C98]` is scoped to `thread_system` and left unchanged.
- Updated Implication 3.1-1 as well.

## 3. R3-C21 (R3-M2, Major)

- Verifier verdict: Partial Match
- Before correction: Caught by the `thread_base` loop: after logging
- After correction: Caught by the `thread_base` loop. However, the only `catch` attached to the loop's `try` (`src/core/thread_base.cpp:181`) is `catch (const std::exception& e)` (`:201`). There is no other `try` inside the thread lambda (`:132-240`), and the outer `try` (`:124`) and `catch (const std::bad_alloc&)` (`:242`) wrap only thread creation. Thus, no code catching exceptions not derived from `std::exception` was found on the worker path (`catch` search hits are only `:201` and `:242`). The outcome when such an exception escapes the thread function was not executed (reads as `std::terminate` under the C++ standard). Handling of `std::exception`-derived exceptions: after logging
- Directly verified evidence: `catch`/`try` search in `thread_base.cpp`: only `:124` (`try`, thread creation), `:181` (`try`), `:201` (`catch (const std::exception&)`), `:242` (`catch (const std::bad_alloc&)`). The thread lambda starts at `:132` and ends at `:240`, with `:181` as the sole `try` inside. Since there is nowhere further in code to trace where other exceptions go, scoped to "not executed, reads as terminate per standard".

## 4. Follow-up on R3-C21 (`job_builder`, `catch(...)` Scope)

- Verifier verdict: (Included in R3-C21 finding)
- Before correction: Tasks in `future_job` and `common_executor_adapter` have their own try/catch (`future_job.h:98-111`, `adapters/common_executor_adapter.h:147-178`).
- After correction: Tasks in `future_job` (`catch (...)`) and `common_executor_adapter` (`catch (const std::exception&)` and `catch (...)`) have their own try/catch (`future_job.h:98-111`, `adapters/common_executor_adapter.h:147-178`). `built_job::do_work()` in `job_builder` has no `try` and takes the same path as `callback_job` (`job_builder.h:354-387`).
- Directly verified evidence: Verified `catch (...)` at `future_job.h:105` and `catch (const std::exception&)` / `catch (...)` at `common_executor_adapter.h:160`, `:169`. Verified absence of `try` in `job_builder.h:354-387`.

## 5. Implication 3.3-5 (Major)

- Verifier verdict: Partial Match
- Before correction: 5. **Exceptions**: If a plain `callback_job` throws an exception, the worker pauses with backoff and dies after 10 consecutive failures (`R3-C21`). There is also the issue of `current_job_` remaining set on the exception path (`R3-C22`). Network handlers must be wrapped in an exception-catching wrapper before submission to the pool.
- After correction: 5. **Exceptions**: If a plain `callback_job` or `built_job` throws a `std::exception`-derived exception, the worker pauses with backoff and dies after 10 consecutive failures. Non-`std::exception` exceptions are not caught by the worker loop (`R3-C21`) and escape the thread function, so rather than remaining confined to a single worker, they can lead to process termination (static reading, not executed). There is also the issue of `current_job_` remaining set on the exception path (`R3-C22`). Network handlers must be wrapped in a wrapper equipped with both `catch (const std::exception&)` and `catch (...)` before submission to the pool. Queue replacement on restart (`R3-C102`) and unbounded default queue (`R3-C101`) should also be considered alongside Items 2 and 3 of this section.
- Directly verified evidence: Same as Item 3 above. Specified both `catch (const std::exception&)` and `catch (...)` in the wrapper requirements.

## 6. R3-C12 (Partial Match)

- Verifier verdict: Partial Match
- Before correction: - `[R3-C12]` [verified] The header states "All public methods of this class are thread-safe and can be called from any thread" and "Adding jobs to the pool never blocks the caller thread" (`thread_pool.h:151`, `:154-157`). However, injecting `backpressure_job_queue` can cause `enqueue` to block (`[R3-C27]`).
- After correction: - `[R3-C12]` [verified] The header states "Adding jobs to the pool never blocks the caller thread" (`thread_pool.h:151`) and "All public methods of this class are thread-safe and can be called from any thread" (`:155`). However, injecting `backpressure_job_queue` can cause `enqueue` to block (`[R3-C29]`, `[R3-C30]`).
- Directly verified evidence: Verified `thread_pool.h:151` (never blocks) and `:155-157` (thread-safe). Corrected blocking references to C29/C30.

## 7. R3-C19

- Verifier verdict: Partial Match
- Before correction: (`thread_pool.h:731-734`)
- After correction: (`thread_pool.h:727-734`)
- Directly verified evidence: Verified "linked token" sentence at `thread_pool.h:727-729` and hierarchy list at `:731-734`.

## 8. R3-C20

- Verifier verdict: Partial Match
- Before correction: Removal is only via private `remove_workers_internal`, and only `autoscaler` is a friend (`thread_pool.h:186`, `:805`;
- After correction: Removal is only via private `remove_workers_internal`, accessible only to friends `autoscaler`, `numa_thread_pool`, and `diagnostics::thread_pool_diagnostics` (`thread_pool.h:184`, `:186`, `:643`, `:805`;
- Directly verified evidence: Verified all three friend declarations at `thread_pool.h:184`, `:186`, `:643`.

## 9. R3-C41

- Verifier verdict: Partial Match
- Before correction: `docs/FEATURES.md:244-248`).
- After correction: `docs/FEATURES.md:246-248`). The two documents conflict on metrics: ADR-002 says "Not implemented", whereas FEATURES.md says "Basic statistics" (`ADR-002:52`, `FEATURES.md:247`).
- Directly verified evidence: Verified Metrics row at `:247` ("Basic statistics") in the `FEATURES.md:243-249` table, and "Not implemented" at ADR-002 `:52`. Corrected original line range `:244-248` to `:246-248` as well.

## 10. Implication 3.1-4

- Verifier verdict: Partial Match
- Before correction: Asynchronous composition is limited to `std::future`, so a completion callback model requires custom design.
- After correction: Asynchronous composition centers on `std::future`. Although `job_builder` tasks have completion/error callbacks (`job.h:321`, `:340`; only called from `built_job::do_work()`, `job_builder.h:360`, `:384`) and there are future combinators `when_all`/`when_any` (`utils/when_helpers.h:78`, `:141`), neither is an I/O completion notification model, so a completion callback model requires custom design.
- Directly verified evidence: Verified `job.h:321`, `:340`, `job_builder.h:360`, `:384`, and `when_helpers.h:78` (for `when_any`, cited the verifier's `:141`, as it did not appear in the top 5 `grep` results and was not individually re-checked).

## 11. Implication 3.2-6

- Verifier verdict: Partial Match
- Before correction: Candidate for reuse in reconnection protection and unidirectional inter-thread queues (e.g., loop -> worker) (`R3-C92`, `R3-C93`).
- After correction: Candidate for reuse in reconnection protection (`circuit_breaker`) and unidirectional queues between 1 producer and 1 consumer (`SPSCCircularBuffer`, e.g., loop thread <-> 1 dedicated thread). Because `SPSCCircularBuffer` contracts that only the producer thread calls `push` and only the consumer thread calls `pop`, it does not fit when the consumer is a multi-worker pool (`R3-C92`, `R3-C93`, `utils/circular_buffer.h:109-121`).
- Directly verified evidence: Verified "producer thread only" and related contracts in `circular_buffer.h:109-121`.

## 12. Implication 3.3-3

- Verifier verdict: Partial Match
- Before correction: 3. **Blocking queue policy**: `block` on `backpressure_job_queue` has no success path (`R3-C30`),
- After correction: 3. **Blocking queue policy**: On single-job `enqueue` of `backpressure_job_queue`, `block` has no success path (`R3-C30`; the `block` branch of `enqueue_batch` waits and then actually enqueues, `src/core/backpressure_job_queue.cpp:192-223`),
- Directly verified evidence: Verified in `backpressure_job_queue.cpp:186-226` that the `block` branch of `enqueue_batch` calls `job_queue::enqueue_batch` after waiting. Scoped to single-job `enqueue`.

## 13. New Claims R3-C101, R3-C102 (Verification Report §4.1 N2)

- C101 Unbounded default queue: Existing C03 mentioned only "mutex-based `job_queue`", lacking this detail. Verified `job_queue.h:76` default parameter `std::nullopt` and `thread_pool.cpp:55`.
- C102 Injected queue replaced on restart: Existing C17 stopped at "creates a new `job_queue`". Verified `thread_pool.cpp:225-234`. Added as a new claim supplementing C17 and reflected in Implication 3.3-2.

## Unapplied Items

- `R3-C02` (Partial Match, Minor): Verifier also rated action "none". Point-in-time record; left unchanged.
- Verification report §4.1 N3 (delayed execution delays `stop`), N4 (callbacks and `when_*` reflected only in Implication 3.1-4), N5 (partial failure of `start`): Outside the requested scope (two items from §4), so not added as new claims. Because N3 is an interpretation following from `sleep_for` in `[R3-C47]` and sequential joins in `[R3-C14]`, it can be used as an implication if needed.
- No verifier findings were judged incorrect.

## Post-Re-Verification Corrections (2026-12-06, Main Session)

One item remaining Unresolved (Minor) in narrow re-verification (`v1-r03-r04.md` Section 6) was directly verified in code and fixed by the main session.

| Location | Before Correction | After Correction | Verified Evidence |
|----------|-------------------|------------------|-------------------|
| Final sentence of `R3-C101` | A limit exists only if a queue is injected via the constructor | There are two ways to set a limit: constructor injection, or calling `set_max_size()` on the default queue obtained via `get_job_queue()`. Annotated the latter as a static reading checking only public visibility of declarations | `thread_system@b06b66d` `core/thread_pool.h:276` (public section 188–640), `core/job_queue.h:319` (public section 66–348) |
