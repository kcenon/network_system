---
doc_id: "NET-ADR-007"
doc_title: "ADR-005 Buffer Ownership, Send/Receive Shape, and Single Write Path per Connection"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-005 Buffer Ownership, Send/Receive Shape, and Single Write Path per Connection

- Status: Proposed (2026-12-06, Revision 5)
- Hard to reverse: Yes (buffer ownership). Pre-verification before finalization: `PV-04`
- Related: `runtime-architecture.md` §3.6, §5.3, §5.4. ADR-001, ADR-004, ADR-006

## Context

- Existing write paths take five different forms (executor `post`, direct `async_write`, direct `async_send_to`, queue + `post`, and synchronous `write`; `R1-C153`). Even plaintext TCP has no write queue and starts a new `async_write` on every call (`R1-C103`). Posting operation initiation onto the socket executor (`post`) exists only in plaintext TCP (`R1-C152`). Nowhere is there a queue that serializes writes to one at a time. Because overlapping writes corrupt PDUs, `pacs_system` maintains a patch on its vendored copy (`R4-C04`, `R4-C05`, `R4-C78`).
- Public signatures are `send(span<const byte>)` and `send(vector&&)` (`R2-C11`). Existing plaintext TCP owns each call's buffer as a `shared_ptr<vector>` (`R1-C151`).
- Completion-notification backends require the system to own the submitted buffer until completion (`R5-C71`, `R5-C36`). This project chose the completion model as its internal abstraction (ADR-001).
- Stream sockets may write fewer bytes than requested (`R5-C05`).
- Zero-copy sends deliver a separate buffer-reclamation notification (`MSG_ZEROCOPY` `R5-C30`–`R5-C32`, `IORING_OP_SEND_ZC` `R5-C40`, `R5-C127`).
- In a completion model, pre-posting receive buffers increases memory consumption when connection counts are high (`R6-C80`).
- TLS record ciphertext is at most 2^14 + 256 bytes (`R7-C108`). The default BIO pair buffer is 17 KiB and holds one maximum-sized record (`R7-C16`).
- Consumers treat received data as a byte stream and perform their own framing (`R4-C68`, `R4-C69`).
- Requirements: `REQ-BUF-01` (all sends on a connection pass through a single queue), `REQ-BUF-02` (order preserved, no interleaving), `REQ-BUF-03` (resume short writes), `REQ-BUF-04` (caller may mutate its buffer immediately after `send` returns), `REQ-RT-12`, `REQ-IO-14`, `REQ-API-15`–`REQ-API-17`, `REQ-API-21`, `REQ-TLS-04`. `ASM-10` (consumers do not require per-`send` completion notification).

## Options

### Send

#### S1. `send(span)` copies, `send(vector&&)` moves; per-connection queue of owned buffer chunks
- Pros: Simply satisfies `REQ-BUF-04`. In the completion model, buffer lifetime is tied to the queue. Multiple chunks can be gathered into a single write (`writev`, `WSASend` buffer array).
- Cons: `span` sends incur one copy.

#### S2. Reference-counted buffer chain (shared with caller)
- Pros: Avoids copying when sending the same buffer to multiple connections.
- Cons: Exposes a new buffer type in the public API. If the caller mutates a shared buffer, `REQ-BUF-04` can be violated.

#### S3. Zero-copy
- Cons: Changes the API due to reclamation notifications (`R5-C127`), and platform support diverges. Deferred.

### Receive

#### R1. Runtime owns a receive buffer per connection and passes a borrowed view valid only during the callback
- Pros: Zero allocations per receive. In the completion model, buffer lifetime is tied to the connection.
- Cons: Users must copy data if they need it to outlive the callback.

#### R2. Allocate and pass an owned buffer (`vector`) per receive
- Pros: Easy to match legacy callback signatures.
- Cons: Allocates on every receive.

### Write Path
- W1. One queue, one drain function, and at most one in-flight write per connection.
- W2. Each protocol implements its own write path (legacy approach). Violates `REQ-BUF-01`. Rejected.

## Decision

Choose Send S1, Receive R1, and Write Path W1.

### 1. Send Queue
- Each connection has one send queue whose elements are owned buffer chunks (`vector<byte>` or an internal runtime buffer). `send(span)` copies into a chunk, and `send(vector&&)` moves into a chunk (`REQ-BUF-04`).
- Enqueueing may be called from any thread. Enqueueing runs under the connection's send lock: check closed state, check limits (ADR-006), append chunk, update byte accounting. All bytes passed in a single `send` form one chunk and therefore cannot interleave with another `send` (`REQ-API-15`). Sequential `send` calls from one thread are enqueued in lock-acquisition order (`REQ-API-16`).
- After enqueueing, if a drain is not already scheduled, post a drain task to the connection's loop (coalescing per ADR-002 Consequence 2).

### 2. Single Drain Function
- A single drain function is the only place that invokes socket write system calls (`send`, `writev`, `sendto`, `WSASend`, `WSASendTo`) (`REQ-BUF-01`). The drain function runs exclusively on the loop thread.
- At most one write is in flight per connection. On readiness backends, while writable and within budget, the drain gathers chunks and writes them; on a short write, it records the offset within the chunk and resumes later (`REQ-BUF-03`). On completion backends, it submits a single write operation with a buffer array of multiple chunks and keeps those chunks in the queue until completion arrives (`R5-C71`). If fewer bytes complete than requested, it submits the next operation for the remainder.
- Once a chunk is fully written, the loop thread pops it from the queue and decrements the byte counter.
- Bytes produced by upper layers (TLS, WebSocket, HTTP/2) are also enqueued here. Upper layers never write directly to the socket.

### 3. Position of the Transform Layer
- A connection may have a "transform layer" (currently TLS only). Plaintext from user `send` goes to the transform layer's input queue, and ciphertext produced by the transform layer goes into the send queue. The transform layer runs exclusively on the loop thread (ADR-002).
- The transform layer reports the bytes it holds (unencrypted plaintext and plaintext retained for retry) to the connection's byte counter (included in ADR-006 limit accounting).
- Enforcing the rule that no other plaintext is passed before `SSL_write` completes (`REQ-TLS-04`) is the transform layer's responsibility. The runtime notifies the transform layer of "send queue empty" and "writable" events.
- **There are three enqueue operations (Revision 3).**
  - Checked enqueue for public `send`
  - Reserved enqueue for lower layers: deducts from the message reservation without re-checking the limit
  - Control enqueue: counted against the control counter `K` without checking the data limit
  - Each layer explicitly specifies which path its output uses when enqueueing. Bounds and formulas are specified in ADR-006 Item 1-1.
- **Receive sink (Revision 3).** Each connection has a single receiver of borrowed receive views: the user receive callback, the transform layer, or "discard" during graceful close (ADR-003 Item 6). When a transform layer is present, it is the sink, and the user callback receives the plaintext emitted by the transform layer.

### 4. Receive Buffer
- The runtime owns one receive buffer per connection. The provisional size is 17 KiB. Rationale: it fits one maximum TLS record (2^14 + 256, `R7-C108`) and matches the default BIO pair size (`R7-C16`). Finalization method: memory and syscall-count measurements in `PV-01` and `PV-04`.
- **Coupling with TLS input stash (Revision 3).** The TLS input stash upper bound is one receive buffer (`tls-and-protocols.md` §3.3, ADR-020 Consequence 1). Changing this size therefore also changes per-connection memory on the TLS input side. When finalizing or changing the size, review `PV-04` and `PV-22` measurements together. Do not set the size smaller than one maximum encrypted record (2^14 + 256, `R7-C108`). Judgment: if smaller, a single record always requires multiple receives and input stashing.
  - **The basis for this lower bound is TLS 1.3 only** (`R7-C108`, RFC 9846; Revision 3 addendum).
  - The maximum TLS 1.2 record size is not in the research corpus (`ASM-100`). If `ASM-100` is false and a TLS 1.2 record exceeds 17 KiB, one record arrives split across multiple receives. Judgment: it is unverified whether this is a correctness issue (receiving stalls before a full record is received because the input stash cap is one receive buffer) or merely a performance issue.
  - Verification: `PV-22` and `PV-13`. Simulate a single record exceeding the receive buffer on the simulation backend to verify whether receiving makes progress. If it does not, adjust the input stash cap or lower bound to match the maximum TLS 1.2 record size.
- On readiness backends, the implementation may borrow a buffer from a per-loop buffer pool only while reading (implementation freedom). On completion backends, the buffer is attached when submitting the receive operation and pinned until completion (`REQ-RT-12`).
- The user callback (and transform layer) receives a **borrowed view** (`span<const byte>`) of the received bytes. The view is valid only until the callback returns, after which the buffer is reused.
- Chunk sizes and message boundaries are not guaranteed; bytes are delivered in the order received (`REQ-API-21`).
- For UDP, each datagram is delivered as one view with the sender address. The receive buffer is sized to the maximum datagram size (provisional value: 64 KiB. Judgment: the UDP length field is 16 bits, so no datagram can exceed this; this fact is not recorded as a research claim. Finalization: check consumer datagram sizes in `PV-04` and shrink if appropriate).

### 5. Zero-Copy and Send Completion Notification
- Not included (deferred). Not needed while `ASM-10` holds. If added later, it will be introduced as a new send function name (`REQ-API-20`).

Rationale:
- S1 and W1 eliminate the existing defect (overlapping writes, `R4-C04`) structurally. One copy is the price of `REQ-BUF-04`.
- R1 fits the completion model (ADR-001) and avoids per-receive allocations. If a legacy callback signature expects a `vector`, the public API layer performs one copy to adapt it (delegated to API design).
- The transform layer placement in Item 3 is required because `REQ-BUF-01` demands that TLS output also be serialized through the single queue (`R1-C152`: legacy TLS sockets had no serialization).

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-BUF-01`, `REQ-BUF-02`, `REQ-BUF-03`, `REQ-BUF-04` | Satisfied |
| `REQ-API-15`, `REQ-API-16`, `REQ-API-17` | Satisfied (success means enqueued) |
| `REQ-RT-12`, `REQ-IO-14` | Satisfied (the receive buffer is owned by internal connection state, and the operation object holds a reference to that state; ADR-004 Item 3) |
| `REQ-API-21` | Satisfied (unframed byte chunks) |
| `REQ-API-20` | N/A (completion notification not provided) |
| Performance | Tension. One copy per `span` send, plus one copy per receive for legacy `vector` callback compatibility. Since there is no performance target, this is only measured |

## Consequences (Obligations and Constraints)

1. The public API documents "`send` success = enqueued into the send queue." No send completion notification is provided.
2. Bytes passed to the receive callback cannot be used outside the callback. If the public API preserves a callback type taking `vector`, that copy belongs to the API layer.
3. Upper protocol layers and TLS never invoke socket writes directly. Verification item: 0 socket write syscalls outside the drain function (same as `REQ-BUF-01` verification).
4. Internal connection state (send queue, receive buffer) is shared-owned by the public handle, pending operation objects, and the loop slot. It is freed when the last owner releases it.
5. The lower bound on resident memory per connection is one receive buffer (provisional 17 KiB). At 10,000 concurrent connections (`ASM-11`), receive buffers alone take ~170 MiB. On completion backends, this memory is permanently pinned. Present this figure during user confirmation of D7.

## Cost of Reversal

High. Borrowed receive views and enqueue-based send semantics shape both the public API and upper layers (TLS, protocols). Changing the receive buffer size is low cost.

## Pre-Verification

- `PV-04` Buffer path measurement. Count copies and allocations per sent/received byte in plaintext and TLS echo benchmarks. Compile the consumer usage corpus (`REQ-API-01`) against both borrowed-view and `vector` callback designs and count the lines requiring changes. Search consumer code for places that carry receive buffers out of the callback (same audit as `ASM-10`).
  - Result that would change the decision: If most consumers retain ownership of received data outside the callback, revisit with API design whether to add an ownership-transferring receive form (R2) to the public API. If any consumer waits for completion per `send` (`ASM-10` violation), revisit Item 5.

- `PV-13` Receive buffer lower-bound verification (Revision 3 addendum). Verify on the simulation backend whether receiving makes progress when a single TLS 1.2 or 1.3 record exceeds the receive buffer (Item 4). Details in `runtime-architecture.md` §13.
  - Result that would change the decision: If receiving stalls on a large record, adjust the receive buffer lower bound in Item 4 or the TLS input stash upper bound.

## Conditions for Re-Evaluation

- When `ASM-10` is shown to be false.
- When performance measurements show copying is a bottleneck and consumers require that performance (S2, S3).
- When `io_uring` is introduced and provided buffers (`R6-C80`) are adopted.

## Revision History
- **Revision 3 (2026-12-06).** Incorporated items returned by TLS/protocol design (`tls-and-protocols.md` §15 items 3 and 7).
  - Item 3: Added the three enqueue operations and the receive sink.
  - Item 4: Added the coupling between receive buffer size and TLS input stash, plus the lower bound.
- **Revision 3 Addendum (2026-12-06).** Clarified that the Item 4 receive buffer lower bound (2^14 + 256) is supported for TLS 1.3 only (`R7-C108`). Handed TLS 1.2 off to `ASM-100` and verification tasks.
- **Pre-Verification Alignment (2026-12-06).** Added `PV-13` to the Pre-Verification section; Item 4 already relied on `PV-13` but it was missing from the section (traceability table §4.1).
- **Revision 5 (2026-12-06).** Addressed findings from the second cross-review (`reviews/v2-plan/`). Disposition record in `reviews/v2-plan/dispositions/arch-core.md`. V2-A-07: Narrowed the Context statement "serialization exists only in plaintext TCP" to the scope of the cited claims (`R1-C152`, `R1-C102`).
