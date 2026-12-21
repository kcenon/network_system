---
doc_id: "NET-GUID-039"
doc_title: "G-8 Allocation-Failure Review Record (`ISS-168` / `TST-FLT-12`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# G-8 Allocation-Failure Review Record (`ISS-168` / `TST-FLT-12`)

- **Gate**: G-8 (Allocation-Failure Manual & Automated Review, `ISS-168` / `WBS-5.6`)
- **Related Controls / Risks**: `RISK-27`, `TST-FLT-12`, `V2-D-18`
- **Automated Verification Target**: `tests/fault/test_alloc_and_soak.cpp` (`make test-fault`, ASan+UBSan)
- **Date**: 2026-12-07

## 1. Scope Ruling (`test-plan.md` §13 item 13)

`TST-FLT-12` is narrowed to **library-owned heap allocations** in `kcenon_network_core`, `kcenon_network_http`, and `kcenon_network_ws` (specifically `send_queue`, `slot_table`, `timer_heap`, `http1_response_parser`, and `ws_frame_decoder`). Third-party OpenSSL internal allocations and OS kernel socket buffers are excluded from fault-injection scope because OpenSSL already reports `ERR_R_MALLOC_FAILURE` through its BIO/SSL error queue (`tls_bio_engine` maps all `SSL_ERROR_SSL` / `BIO` failures to `error_code::tls_handshake_failed` or `error_code::io_error`).

## 2. Allocation-Site Review Matrix

| Site ID | Component & Method | Allocation Site | Invariant Under `std::bad_alloc` | Automated Test (`TST-FLT-12`) | Verdict / Defect |
|---------|--------------------|-----------------|----------------------------------|-------------------------------|------------------|
| `ALLOC-01` | `send_queue::enqueue` (`src/core/send_queue.h`) | `data_q_.push_back` / `control_q_.push_back` | `data_bytes_` and `control_bytes_` must not advance if `push_back` throws | `test_oom_send_queue()` | **Fixed (`DEF-OOM-01`) -> OK** |
| `ALLOC-02` | `slot_table::insert` (`src/core/slot_table.h`) | `entries_.push_back` | `live_count_` and existing slots unchanged | `test_oom_slot_table()` | **OK** |
| `ALLOC-03` | `slot_table::remove` (`src/core/slot_table.h`) | `pending_reclaim_.push_back` | Slot must remain `alive` with original `generation` and `value` if `pending_reclaim_` growth throws | `test_oom_slot_table()` | **Fixed (`DEF-OOM-02`) -> OK** |
| `ALLOC-04` | `timer_heap::schedule` (`src/core/timer_heap.h`) | `heap_.reserve` + `records_[id]` | Zero orphan active records if heap growth throws | `test_oom_timer_heap()` | **Fixed (`DEF-OOM-03`) -> OK** |
| `ALLOC-05` | `http1_response_parser::feed` (`src/http/http1_parser.cpp`) | `buf_.append`, header/body vectors | No crash, no UB, no leaked memory under ASan+UBSan | `test_oom_protocol_parsers()` | **OK** |
| `ALLOC-06` | `ws_frame_decoder::feed` (`src/ws/ws_frame.cpp`) | `buf_.insert`, `ws_frame::payload` | No crash, no UB, no leaked memory under ASan+UBSan | `test_oom_protocol_parsers()` | **OK** |

## 3. Defects Found and Fixed During G-8 Review

1. **`DEF-OOM-01` (`src/core/send_queue.h`)**: `data_bytes_` and `control_bytes_` were incremented *before* `data_q_.push_back` / `control_q_.push_back`. Under `std::bad_alloc`, byte counters became permanently inflated.
   - **Fix**: Reordered `push_back` before byte-counter updates so `enqueue()` provides strong exception safety.
   - **Re-verification**: Confirmed `data_bytes() == 0` and `control_bytes() == 0` under `scoped_oom(0)` in `test_oom_send_queue()`.
2. **`DEF-OOM-02` (`src/core/slot_table.h`)**: `e.alive = false`, generation bump, and `std::move(e.value)` executed *before* `pending_reclaim_.push_back`. Under `std::bad_alloc`, the slot was left dead while `live_count_` was never decremented.
   - **Fix**: Added `pending_reclaim_.reserve(pending_reclaim_.size() + 1)` before mutating slot state so `remove()` provides strong exception safety.
   - **Re-verification**: Confirmed `tbl.size() == 1` and `tbl.lookup(tok1) == p1` after `scoped_oom(0)` in `test_oom_slot_table()`.
3. **`DEF-OOM-03` (`src/core/timer_heap.h`)**: `records_[id]` was inserted *before* `heap_push()`, leaving an orphan active record in `records_` if `heap_.push_back()` threw `std::bad_alloc`.
   - **Fix**: Added `heap_.reserve(heap_.size() + 1)` before inserting into `records_`.
   - **Re-verification**: Confirmed `heap.active_count() == 0` across `scoped_oom(0)` and `scoped_oom(1)` in `test_oom_timer_heap()`.

## 4. Non-Automated Gate Note (`V2-D-18`)

Independent second-reviewer sign-off (by a reviewer other than the author) is required before tagging a production release and is tracked as a release-notes known limitation until external PR review completes.
