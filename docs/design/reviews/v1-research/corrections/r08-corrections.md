---
doc_id: "NET-ARCH-025"
doc_title: "corrections_R8. R8 Cross-Verification Correction Log"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# corrections_R8. R8 Cross-Verification Correction Log

Applied date: 2026-12-06. Target: `research/r08-protocol-attack-surface.md`, source report: `reviews/v1-research/v1-r08.md`. All items were re-verified by the author against local RFC copies (`scratchpad/refs/rfc/`), the official CVE record API, and directly fetched primary texts before editing. Claim IDs were not changed; new claims were added as C176~C203 (C176~C181 HTTP/1.1, C182 zlib, C183~C190 HTTP/2 & HPACK, C191~C192 CVE fixes & CERT advisories, C193~C199 QUIC, C200~C203 DTLS).

## A. 7 Major Items

| # | Claim ID or Section | Verifier Verdict | Before | After | Verified Evidence |
|---|---------------------|------------------|--------|-------|-------------------|
| 1 | C15 | Partial match (Major) | "...in the same way that it applies length limitations on other header fields" | "...in the same way that it applies length limitations and timeouts for other parts of a message, and generate an appropriate 4xx (Client Error) response if that amount is exceeded." Reflected "length and time limits, 4xx on excess" in Section 3 HTTP/1.1 table | Text search in rfc9112 §7.1.1 (after whitespace normalization) |
| 2 | Implication 3.1-5 (DEFLATE max compression ratio) | Partial match (Major) | "DEFLATE documents contain no maximum compression ratio statement" | New C182: zlib_tech.html "compression factors exceeding 1000:1" (50MB zeroed file ~49KB), "theoretical limit ... 1032:1", rationale "one length/distance pair can represent at most 258 output bytes ... eight bits in give 1032 bytes out". Updated 3.1-5 to "Absent from RFCs; zlib project documentation states theoretical limit 1032:1". Updated C145 to absence confirmation after directly fetching and re-searching full text of zlib_how, zlib_faq, and manual, referencing zlib_tech | Saved `curl https://zlib.net/zlib_tech.html` and extracted text |
| 3 | Implication 3.2 HTTP/1.1 (missing MUSTs) | Partial match (Major) | Only 8 defenses | New C176 (9112 §5.1 name-colon whitespace 400), C177 (§2.2 whitespace before start-line), C178 (§6.1 HTTP/1.0+TE), C179 (§6.3 item 6 incomplete message), C180 (9110 §5.5 CR/LF/NUL), C181 (9110 §8.6 Content-Length integer). Reflected all in 3.2 HTTP/1.1 table with requirement levels and conditional clauses | Searched sentences in rfc9112 and rfc9110 copies; traced upward to verify sections (find tool prints section headings) |
| 4 | Implication 3.2 HTTP/2, 3.1-1, 3.1-3 (missing MUSTs) | Partial match (Major) | CONTINUATION cumulative size limit, 4xx or connection error | New C183 (§8.2.1 field validation), C184 (§10.5.1 field block processing MUST, condition "unless the connection is closed"), C185 (§4.3 decoding requirement, COMPRESSION_ERROR), C186 (§6.9.1 2^31-1), C187 (§5.1.2 receiver side), C188 (§4.2 FRAME_SIZE_ERROR), C189 (7541 §5.1 integer MUST), C190 (7541 §7.4, no requirement keyword, distinguished as "has to"), C191 (CVE-2023-45288 fix "limit on the amount of excess header frames we will process before closing a connection", CVE-2024-28182 fix "limiting the number of CONTINUATION frames it accepts per stream"). Updated 3.1-1 to "Resetting only the stream without reading remaining CONTINUATION frames violates the standard; options are closing the connection after an excess cap or closing immediately" | rfc9113, rfc7541 copies, CVE API (CVE-2023-45288, CVE-2024-28182) |
| 5 | Implication 3.1-9 (server RST_STREAM limit) | Partial match (Major) | "Decide whether to continue counting in accounting" | New C192: CERT/CC VU#767506 Solution verbatim "limit the number/rate of RST_STREAMs sent from the server". Added as "Recommendation (non-standard)" to 3.1 item 9, and added to 3.2 HTTP/2 table | Directly fetched `kb.cert.org/vuls/id/767506` and verified body |
| 6 | Implication 3.2 QUIC (missing requirements) | Partial match (Major) | 3x limit, Initial, token lifetime, etc. | New C193 (§8.1.4 token MUST), C194 (§8 3x MUST, not limited to servers), C195 (§8.2.2 PATH_RESPONSE), C196 (§9.3.1 limit on migration), C197 (§21.9 SHOULD track), C198 (9001 §6.6: stop using key on confidentiality limit exceeded, key update precedes, immediate AEAD_LIMIT_REACHED close on integrity limit exceeded, exponential notation 2^23, 2^62, 2^52, 2^36, 2^21.5), C199 (9001 §9.2 MUST). Split conditions for confidentiality limit (stop key use MUST, key update precedes MUST, proactive close RECOMMENDED) and integrity limit (immediate close MUST) | rfc9000, rfc9001 copies. Verified exponent notation in txt original |
| 7 | Implication 3.2 UDP/DTLS | Partial match (Major) | "anti-replay window minimum 32", "treat cookie exchange as mandatory" | Restricted C103 to DTLS 1.2 (RFC 6347) and explicitly noted "replay detection is an optional feature (§3.4)" and "32/64 values are absent from RFC 9147". New C200 (9147 §4.5.1: no minimum value, reject duplicates MUST, window update after deprotect), C201 (§4.5.3: count MUST, close SHOULD, 2^36), C202 (§5.1 invalid cookie MUST), C203 (§4.5.2 SHOULD). In 3.2 UDP/DTLS table, noted that cookie exchange is SHOULD in both DTLS 1.2 and 1.3 and "treating as mandatory" is a design choice beyond the standard | rfc6347, rfc9147 copies |

## B. 5 Minor Items and Notation Findings

| # | Location | Verifier Verdict | Before | After | Verified Evidence |
|---|----------|------------------|--------|-------|-------------------|
| 8 | C46 | Partial match | "All vendor statuses are Unknown" | Affected 0, Not Affected 6 (vendor names from verifier report), Unknown 117 (verifier) vs 116 (author's rough parsing) — recorded the 1-entry discrepancy | Directly fetched VU#421644 page and parsed CVE-2024-27268 entries. Did not cross-check vendor-by-vendor; noted as limitation in Section 4 |
| 9 | C91 | Partial match | Targets "prior to 0.37.7, 0.38.2, 0.39.4" | Listed all 4 ranges from affected field (including "= 0.40.0") | CVE-2023-49295 JSON |
| 10 | C144 | Partial match | RFC 1951 §1 | §1.1 Purpose | rfc1951.txt lines 92-94, 132 |
| 11 | C172 | Partial match | Type "Resource exhaustion" | Added quote of latter part of description; changed official classification to CWE-201 (Information Exposure) | CVE-2016-10518 JSON problemTypes |
| 12 | C174 | Partial match | Included CVE-2016-10518 in (a) | Excluded from (a), split out into (a2) Information Exposure | Same as above |
| 13 | End paragraph of 2.2 | Notation | CWE-444 (C86), CWE-113 (C86) | C133, C134 | Cross-checked IDs within document |
| 14 | C47f | Notation | Wrote "based on Netflix summary" and truncated quote | Full original CVE record quote "keep the allocation alive until the session dies. This can consume excess memory." | CVE-2019-9516 JSON |
| 15 | C45j table header | Notation | "CERT VU#421644 groups the CVEs below" | "Groups C45a~C45i (C45j is an exception)" | CVE-2024-24549 absent from VU#421644 CVE list |
| 16 | C73 | Notation | Presented two quotes as body text | Noted that the second quote is inside a Note block | rfc9000 §21.1.1.1 |
| 17 | C171 | Notation | Spaced out "theserver" | Transcribed original record typo verbatim and annotated it | CVE-2024-37890 JSON |
| 18 | [S-15], [S-16] | Notation | Arbitrary titles | S-15 "HTTP/2 CONTINUATION frames can be utilized for DoS attacks", S-16 "HTTP/2 implementations do not robustly handle abnormal traffic and resource exhaustion" (including updated date 2019-11-19) | Directly fetched both pages and verified page titles |
| 19 | Grade labels and "(agent read)" | Notation | `[Verified]` + "(agent read)" on C44, C46, C110, C145, 2019 group, S-14~S-18, etc. | Directly fetched and cross-checked 3 CERT entries, Netflix, CISA, and 4 zlib pages, then removed all "(agent read)" tags. No `[Verified]` label remains in the main text for any unopened source. Re-verified C44's vendor list (Affected/Not Affected) via direct reading and corrected some vendor names (added AMPHP, changed "Go net/http" to "Go Programming Language") | Direct download of each page |

## C. Unapplied Items and Reasons

| Item | Reason |
|------|--------|
| N7 (WebSocket frame parser MUST: RSV, opcode, forbid server masking, RFC 7692 §7 rejection conditions) | Excluded in 1st revision, then applied in supplemental revision (see "Supplemental Revision" below). Row retained for history |
| N8 (Candidate supplemental standalone-numbered CVEs for gRPC, ngtcp2, Microsoft QUIC, Node.js, Tomcat) | Excluded this round per instruction #4. Left as "Not investigated" in Section 4 |
| Verifier's N3 rfc9113 §10.6 compression MUST NOT, N5 rfc9000 §4.1·§7.5·§10.3·§13.1, N6 rfc9147 §4.5.3 CCM limit and CCM_8 MUST NOT | Excluded in 1st revision, then applied in supplemental revision (see "Supplemental Revision" below). Row retained for history |
| "Initially, there is no limit" regarding verifier 3.1-7 | Applied (3.1 item 7). No special reason; reference note |

## D. Findings Judged Incorrect

None. The verifier's N5 quote (rfc9001 §6.6) matches the original text. However, because "MUST immediately close ... AEAD_LIMIT_REACHED" applies specifically to exceeding the integrity limit, C198 explicitly separated the conditions so the conditional clause would not be dropped when transferring to Section 3. The finding was not judged incorrect.

## E. Supplemental Revision (Revision 2)

Team lead instruction: Because Section 3 serves as the "mandatory defense list", add the MUSTs left out of scope in the 1st pass, and record covered vs. unexamined sections for each protocol list in 3.2. Continue excluding N8 (implementation CVE supplementation).

| # | Item | Applied Changes | New Claim IDs |
|---|------|-----------------|---------------|
| E1 | N7 WebSocket | Exhaustively extracted receiver-side MUSTs from RFC 6455 §4, §5, §6.2, §7, §8.1, §10 and added to 2.11.1 and 2.11.1a. Added MUSTs from RFC 7692 §5~§8. Added 12 rows to 3.2 WebSocket table | C204~C214, C240 |
| E2 | RFC 9113 | Extracted MUSTs from §4, §5, §6, §8, §10 (including §10.6 compression MUST NOT). Added 8 rows to 2.11.2 and 3.2 HTTP/2 table | C215~C224 |
| E3 | RFC 9000 | Extracted MUSTs from §4, §7, §8, §9, §10, §13, §14, §21 (including §4.1, §7.5, §13.1). Added 11 rows to 2.11.3 and 3.2 QUIC table | C225~C235 |
| E4 | RFC 9147 | Extracted all MUSTs in §4 and §5 beyond §4.5.2, §4.5.3 (CCM_8 MUST NOT, CCM limit sentence), and §5.1. Added 6 rows to 2.11.4, 2.11.4a, and 3.2 DTLS table | C236~C238, C241, C242 |
| E5 | RFC 9112 | Added persistent connection MUSTs from §3.2.2, §6.2, §9.3, §9.6 (2.11.5, 3 rows in 3.2 HTTP/1.1 table) | C239 |
| E6 | Coverage scope notation | Added "RFC sections covered by this list" and "unexamined sections" to each of the 7 lists in 3.2 (TCP, HTTP/1.1, HTTP/2, WebSocket, QUIC, UDP/DTLS, gRPC), plus a note that the transferred items are not all MUSTs. Added a matching summary to Section 4 | (No ID) |
| E7 | Section 4 update | Removed "not read" statements for N7 and RFC 9113 §10.6 and replaced with the summary above. Kept N8 as "Not investigated" | (No ID) |

The new claim ID range is C204~C242 (Section 2.11). All new claims were extracted by reading MUST sentences section by section from local RFC copies and transferred with conditional clauses intact, graded [Verified]. Because sentences were selectively transferred, not every MUST in each section is included (e.g., parts of stream limits in RFC 9000 §4.2~§4.6, ACK range and ECN rules in §13.2.3~§13.4, RFC 9113 §8.4~§8.5, RFC 9112 §7.3~§7.4·§9.7~§9.8). Preserved the confidentiality/integrity limit distinction in RFC 9001 §6.6 (C198) as-is.

## F. Post-Re-Verification Fixes (2026-12-06, Main Session)

Thirteen unresolved items (4 Major, 9 Minor), 4 remaining notation items, and 2 reference notes from narrow re-verification (`v1-r08.md` Section 6) were fixed by the main session. Under the protocol, re-verification occurs only once, so they were not sent back to the verifier.

Verification method: Cross-checked 29 original-text sentences cited by the verifier character-by-character against local RFC copies (`refs/rfc/*.txt`) after whitespace folding. 28 matched verbatim, and 1 (RFC 6455 §4.1 para 2) failed automated matching due to a line-break hyphen ("case-" / "insensitive") and was verified by reading lines 1037-1040 directly. Separately confirmed that RFC 9000 §21.8 (lines 7573-7597) contains no requirement keywords, and that RFC 6347 has no §3.4 while §3.3 is "Replay Detection".

### F.1 4 Major Items

| Location | Before | After | Evidence (lines in local copy) |
|----------|--------|-------|-------------------------------|
| C213 | Quoted §5's "the client MUST inform the server of its LZ77 window size ..." as a normative sentence | Marked it as an example sentence, and added §7.1.2.1's MAY sentence stating it is optional in permessage-deflate | `rfc7692.txt` lines 312-316 ("This restriction ... is an example of a request in a PMCE negotiation offer."), lines 851-852 |
| C227, 3.2 QUIC "CRYPTO buffer" row | Wrote unconditionally that closing (MUST) is required if buffer is not expanded | Restricted MUST to buffer overflow during handshake. Post-handshake is discard or close (MAY) | `rfc9000.txt` lines 2167-2170, 2172-2175 |
| 3.2 HTTP/1.1 "Response splitting" row | Validating response header values is a design choice | Sender-side MUST NOT. Only the validation method is a design choice. Added new supporting claim `R8-C243` | `rfc9110.txt` lines 572-573 (§2.2), lines 1606-1608 (§5.5) |
| 3.2 QUIC requirement levels in three places | Grouped stream commitment under SHOULD. Grouped discarding undersized datagrams under MUST. No condition on server Initial expansion | Split commitment into a "Description" row. Discarding is MAY; not closing is MUST NOT. Server expansion restricted to ack-eliciting Initials | `rfc9000.txt` lines 7573-7597 (no requirement keywords in §21.8), lines 4636-4638, 4647-4649 |

### F.2 9 Minor Items

| Location | Applied Changes | Evidence |
|----------|-----------------|----------|
| C217 | Changed "frames on a closed stream" to "frames received afterward by an endpoint that sent RST_STREAM on an open or half-closed (local) stream". Added two sentences permitting frames on closed streams in general | `rfc9113.txt` lines 851-853, 860-865, 872-873 |
| C240 (a) | Changed "not proposed by the server" to "not requested by the client". Verified the subprotocol sentence in the same form | `rfc6455.txt` lines 1055-1059, 1071-1075 |
| C240 (b), 3.2 WebSocket "Handshake validation" row | Listed 426 as an example and quoted the targets to which MUST applies (abort, error code, version header) verbatim | `rfc6455.txt` lines 1242-1248 |
| Added to C240 | Connection failure when Upgrade or Connection header is missing (§4.1 paras 2, 3) | `rfc6455.txt` lines 1037-1045 |
| 3.2 HTTP/2 | Added new supporting claim `R8-C244` (stream identifiers for SETTINGS and PING, application order of SETTINGS values, missing required pseudo-headers). Added CONNECT exception to "Message validation" row and secure-channel condition to "Compression" row | `rfc9113.txt` lines 1609-1612, 1745-1746, 1922-1925, 2712-2713 |
| 3.2 WebSocket "Standard requirement is only ..." row | Removed the closed-ended sentence and pointed to the two rows below | Rows C212~C214 in the same table |
| Section 3 notation definition, "chunk extension total length" row | Downgraded "ought to" from SHOULD to Description | `rfc9112.txt` lines 172-176 |
| 5 scope notices in 3.2 | Split into "sections quoted only by sentence and not scanned per MUST" and "unread sections" | Section column of claims (C02, C21, C36, C56~C59, C61, C63, C77~C79, C89, C105, C224, C235) |
| Section 4 §21.5 sentence | Aligned with C235. Treated §21.12 as an unread section due to mismatch between the two descriptions | No claim cites §21.12 (search) |

### F.3 Remaining Notation Items and Notes

| Location | Applied Changes | Evidence |
|----------|-----------------|----------|
| C103, 3.2 UDP/DTLS scope line | Changed "§3.4" to "§3.3". Read "§3.4" in Section A item 7 of this document as "§3.3" as well | `rfc6347.txt` lines 373-375 |
| C228 | Split two sentences joined under a single quote and recorded the intervening sentence | `rfc9000.txt` lines 2448-2453 |
| C239 | Added omitted SHOULD sentence to §9.6 quote | `rfc9112.txt` lines 1521-1526 |
| C145 | Changed word count of "compression ratio" from 1 to 4 | Fetched `https://zlib.net/manual.html` on 2026-12-06 and counted |
| C32, 3.2 HTTP/2 "Flow-control window" row | Extended quote past the semicolon (connection-window error is a connection error) | `rfc9113.txt` lines 2125-2128 |
| 3.2 QUIC "AEAD limits" row | Added the third MUST from C198 (retire connection and stateless reset) | `rfc9001.txt` lines 1805-1808 |

New claims `R8-C243`, `R8-C244`, and the revised text above did not go through cross-verification. Requirements relying on these claims will be re-checked against their evidence during plan verification (08).
