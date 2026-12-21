---
doc_id: "NET-ARCH-028"
doc_title: "First Cross-Verification Summary"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# First Cross-Verification Summary

> Written: 2026-12-06, main session. Per-document details are in `v1-r*.md`, and correction logs are in `corrections/r*-corrections.md`.
> All 10 research documents passed. R8 had the most items remaining after re-verification (13 items); details are in Section F of `r08-corrections.md`.

## 1. Procedure

The verification protocol is defined in `verification-protocol.md`. In summary:

1. For each research document, a verifier different from the author checked claims against primary sources (code, standards, official documentation). Verdicts are Match, Partial Match, Mismatch, and Unverifiable; finding severities are Blocking, Major, and Minor.
2. The author re-checked the evidence and revised the document. Changes were logged in `corrections/r*-corrections.md`.
3. The verifier re-checked only the flagged items and newly added claims (narrow re-verification, 1 pass).
4. Items remaining after re-verification were directly opened, verified against primary sources, and fixed by the main session. These changes are logged under the "Post-Re-Verification Fixes" section of each `corrections/r*-corrections.md`. These edits were not sent back to the verifier.

Building and execution were not performed at any stage. All claims about code were verified by reading.

## 2. Per-Document Results

| Document | Claims Checked | Match | Partial Match | Mismatch | Blocking | Major | Remaining After Re-Verification | Status |
|----------|---------------:|------:|--------------:|---------:|---------:|------:|---------------------------------|--------|
| R1 Existing asio coupling | 150 | 130 | 20 | 0 | 0 | 7 | 3 Minor (fixed by main session) | Pass |
| R2 Existing API, tests, security | 108 | 86 | 22 | 0 | 2 | 15 | 1 Major, 1 Minor (fixed by main session) | Pass |
| R3 thread_system, common_system | 88 | 82 | 6 | 1 prose | 0 | 2 | 2 Minor (fixed by main session) | Pass |
| R4 Downstream consumers | 89 | 84 | 5 | 0 | 0 | 4 | 3 Minor (fixed by main session) | Pass |
| R5 OS I/O | 124 | 119 | 5 | 0 | 0 | 2 | 1 (fixed by main session) | Pass |
| R6 Prior implementations | 101 | 92 | 9 | 0 | 0 | 4 | 3 Minor (fixed by main session) | Pass |
| R7 TLS integration | 122 | 112 | 10 | 0 | 0 | 12 | 1 Major, 1 Minor (fixed by main session) | Pass |
| R8 Protocol attack surface | 160 | 154 | 6 | 0 | 0 | 7 | 4 Major, 9 Minor (fixed by main session) | Pass |
| R9 Testing techniques | 86 | 75 | 10 | 1 | 0 | 2 | None | Pass |
| R10 Secure development | 71 | 64 | 7 | 0 | 1 | 1 | 1 Minor (fixed by main session) | Pass |
| Total | 1,099 | 998 | 100 | 1 | 3 | 56 | | |

"Claims Checked" is the number of claims the verifier checked against primary sources; not every claim in a document was checked. Claims excluded from sampling by the verifier are listed by ID in each `v1-r*.md`.

## 3. Patterns Revealed by Verification

1. **The Facts sections were largely accurate.** Among 1,099 checked claims, there was only 1 mismatch. Errors in quotes and line numbers were rare.
2. **Errors were concentrated in the "Implications" sections.** Most were over-generalizations, dropped conditional clauses, or exceptions omitted while summarizing. Accordingly, the planning conventions permit citing only claim IDs from the Facts sections (`meta/plan-conventions.md`, Section 1).
3. **All 3 Blocking findings were errors in the reassuring direction.** They read as "already exists" or "not our responsibility":
   - R2: Stated that idle session cleanup runs, whereas nothing calls `cleanup_idle_sessions()`.
   - R2: Stated that HTTP/2 and gRPC are TLS-only, whereas the HTTP/2 server has a plaintext startup path.
   - R10: Stated that linker hardening flags are the application's responsibility, whereas when distributed as a shared library they are the library's responsibility.
4. **None of the "does not exist" claims were overturned.** All security-gap claims in R2 were confirmed upon re-search. What got overturned were "exists" claims. An "exists" claim is only confirmed by tracing the call path all the way through.
5. **"Is defined", "has a call path", and "is actually enforced" are three distinct facts.** Send backpressure, idle session cleanup, the rate limiter, session-count backpressure, and the TLS configuration struct were all defined without operating.
6. **Four times, a verifier's proposed correction steered the author wrong.** In all four cases, the verifier re-read the primary source during re-verification and corrected themselves:
   - R5: Conditions under which IOCP completion packets arrive.
   - R1: Interpreting send backpressure as an "existing contract to maintain compatibility with."
   - R7: Describing all negative return values of `SSL_shutdown` as "in progress."
   - R2: Describing the in-house gRPC server as listening in plaintext (it is actually a stub that opens no socket).
7. **Conditional clauses get dropped when transferring requirement levels.** All 4 Major items remaining in R8 after re-verification were of this type: transferring a `MUST` inside an example sentence as normative (`RFC 7692 §5`), omitting the "during the handshake" condition (`RFC 9000 §7.5`), grouping a `MAY` into a `MUST` cluster (`RFC 9000 §14`), and describing a sender-side `MUST NOT` as a "design choice" (`RFC 9110 §2.2`). The lists in R8 Section 3.2 are not all `MUST`s in each RFC; each list notes "sections with only quoted sentences" and "unread sections."
8. **Line counts from `grep` are not call counts.** R1's "47 lines" turned out to be 3 actual calls. Do not convert line counts into effort estimates.

## 4. Cautions for Planning

1. Do not use `[Unverified]` claims or the unverified items in Section 4 of each research document as basis. If needed for planning, elevate them to assumptions (`ASM-nn`) with confirmation tasks. In particular, R7's `U-25` (actual return values of `SSL_shutdown`), `U-28` (BIO pair EOF error paths), `U-22` (kTLS), `U-06`, `U-26`, and `U-27` were not closed from documentation alone and must be verified experimentally.
2. Defect claims in R2 marked "static inference" were not reproduced by execution; treat them as "suspected defects."
3. Sentences and claims added by the main session after re-verification did not undergo cross-verification. These are: `R4-C107`, the parenthetical addition to `R4-C103`, the "separate mechanism" sentence in `R1-C151`, the installation condition sentence in `R1-C161`, source `S-50` and sentences relying on it in R6, source `S-106` and sentences relying on it in R7, the rewrite of R5 3.1-10, `R8-C243` and `R8-C244`, the revised claims in R8 (`C213`, `C217`, `C227`, `C240`), and rows of the Section 3.2 table. The main session directly opened and verified primary sources and recorded the evidence in the correction logs. Any decision in plan verification (`reviews/v2-plan/`) relying on these items must re-check the evidence.
4. The 3 asio migration case studies in R6 are either trial ports or written by stakeholders; do not use them as effort basis.
5. Six notation issues remain in `v1-r02.md` Section 6.3 (no impact on verdicts); consult them when citing that passage.
6. The baseline commit of `thread_system` sits on a branch not merged into `develop` (`plan/charter/scope.md`, Section 2).

## 5. Suspected Defects and Security Gaps Found in Existing network_system

These are not modification targets for this project. They serve as candidate requirements and regression tests for the new implementation, and as a list to report separately to the maintainers of the existing repository. Baseline is `main` @ `784f226`. All were identified by reading code and were not reproduced by execution.

### 5.1 Authentication and Encryption

| Description | Claim | Verification Method |
|-------------|-------|---------------------|
| QUIC client has no certificate verification code; accepts any certificate | `R2-C80` | 0 search hits and initialization code inspection |
| TLS client path lacks hostname verification and SNI | `R2-C79` | 0 search hits |
| `wss://` connects in plaintext; `secure_ws_*` aliases point to plaintext classes | `R2-C81`, `R2-C109` | Code inspection |
| Plaintext is the default; the TLS configuration struct is never read | `R2-C82`, `R2-C77` | Code inspection |
| Minimum TLS version differs by component; one client fixes TLS 1.2 while the server is TLS 1.3-only | `R2-C75` | Static inference |
| The same `verify_peer` value has different meanings depending on the transport | `R2-C111` | Code inspection |
| In-house gRPC client's channel TLS setting is never read | `R2-C113` | Code inspection |
| HTTP/2 server has a plaintext h2c startup path; official gRPC wrapper listens with `InsecureServerCredentials` | `R2-C40` | Code inspection |

### 5.2 Memory and Lifetime

| Description | Claim | Verification Method |
|-------------|-------|---------------------|
| HTTP/1.1 server limit-exceeded path reads from an erased buffer | `R2-C112` | Static inference |
| WebSocket frame length calculation can suffer integer overflow | `R2-C114` | Static inference |
| TLS client has a path writing to a destroyed stack variable after handshake timeout | `R2-C116` | Static inference, high confidence |
| Concurrent writes on a single connection can overlap; no write queue exists | `R2-C88`, `R4-C103`, `R1-C161` | Code inspection; interleaving unexecuted |

### 5.3 Resource Limits and Denial of Service

| Description | Claim | Verification Method |
|-------------|-------|---------------------|
| Send backpressure is defined but not enforced | `R1-C161`, `R2-C88` | Code inspection |
| Nothing calls the idle session cleanup function; plaintext TCP has no connect, read, or write timeouts | `R2-C91` | 0 search hits |
| Nothing uses the rate limiter | `R2-C90` | 0 search hits |
| TCP server and HTTP/1.1 server have no connection count cap | `R2-C89`, `R2-C49` | 0 search hits |
| HTTP/2 server does not enforce advertised frame size or concurrent stream limits and buffers body without bound | `R2-C86`, `R2-C117` | Static inference |
| HTTP parser lacks header character validation, duplicate header handling, and request-line length cap | `R2-C83`, `R2-C84` | Code inspection |
| gzip and deflate decompression lack output size caps | `R2-C87` | Code inspection |
| QUIC lacks address validation and amplification limits; DTLS lacks cookie exchange | `R2-C93`, `R2-C94` | 0 search hits |
| Listener adapter ignores bind address and binds to all IPv4 interfaces | `R2-C110` | Code inspection |

### 5.4 Verification Infrastructure

| Description | Claim | Verification Method |
|-------------|-------|---------------------|
| Sanitizer, static analysis, and coverage gate failures do not block CI | `R2-C68`, `R2-C69`, `R2-C70` | Workflow file inspection |
| Windows runs only builds and executes no tests | `R2-C67` | Workflow file inspection |
| In-house gRPC server documented as `production` is a stub that opens no socket | `R2-C40`, `R2-C42` | Code inspection |

## 6. Checklist Handed Off to Second-Pass (Plan) Verification

1. Do decisions and requirements actually follow from their cited claims? Are they stated more broadly than the claims support?
2. Were conditional clauses or exceptions dropped during summarization?
3. For statements ending in "already exists", "handled by another layer", or "not our responsibility", trace the evidence all the way through.
4. Verifier-proposed corrections must include primary-source citations; authors must not adopt un-cited corrections verbatim.
5. Where numeric counts (line counts, item counts) are converted into effort estimates, verify the estimation basis.
6. Decisions relying on "sentences not cross-verified" listed in Section 4 item 3 must re-verify the underlying evidence.
