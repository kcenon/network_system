---
doc_id: "NET-ARCH-024"
doc_title: "R7 Correction Log"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# R7 Correction Log

Target: `research/r07-tls-integration.md`. Verification report: `reviews/v1-research/v1-r07.md`. Applied date: 2026-12-06.
A copy of the pre-correction document is at `R7_before_corrections.md` in the scratchpad. Each "Before" entry summarizes that copy. All original sources were re-fetched directly via curl and verified (OpenSSL docs 3.5/4.1, `INSTALL.md`·`CHANGES.md`·`NEWS.md` from tags 4.1.1 and 3.5.10, RFC 9846·9852·10015·9325·8446, asio commit 18358e8d81). Verifier's proposed wording was not copied verbatim; it was cross-checked against the "Verified Evidence" below. New claim IDs are C123~C136 (Section 2.16 of the document).

## 1. 12 Major Items

### 1.1 C32 (Claim)
- Verdict: Partial match (Major). The conflict itself is accurate, but `<0` description sentences and the official example were omitted.
- Before: Only stated that the sentence forbidding `SSL_get_error` on return 0 and the Lifecycle sentence appear in the same document.
- After: Cited all six pieces of evidence (a)~(f) from the 3.5 and 4.1 docs (DESCRIPTION, Lifecycle, 0 and `<0` in RETURN VALUES, NONE condition in `SSL_get_error`, `ret < 0` handling and `ret == 0` comment in the official non-blocking guide), distinguishing the conflict between the "call only when negative" rule and (b), and the differing meanings of 0 between (b) and (c)/(f). Marked "one rule" as an interpretation rather than a declaration. Left actual return behavior as U-25.
- Verified evidence: Confirmed all above sentences in full text of `docs.openssl.org/3.5/man3/SSL_shutdown/`. The 4.1 edition has the same converted text size (18935 chars each) and identical sentences. The `SSL_get_error` 3.5 NONE sentence is from the previously read original. Directly opened the relevant paragraph of the 3.5 edition of the official guide `ossl-guide-tls-client-non-block`.

### 1.2 C58 (Claim)
- Verdict: Partial match (Major). "The wording in both documents was identical" is incorrect.
- Before: Stated that KeyUpdate, 0-RTT, and NewSessionTicket wording was identical within the compared scope; U-12 had the same content.
- After: Deleted "was identical". Clarified that while the quoted sentences appear in both documents, listed normative sentences added or changed in RFC 9846: KeyUpdate's "MUST NOT send another KeyUpdate with request_update set to update_requested" (3373-3375) and the 2^48-1 ceiling (3400-3408), NewSessionTicket's "MUST silently ignore" (3203-3204) and ticket usage lifetime ("Clients MUST NOT use tickets for longer than 7 days after issuance" vs RFC 8446's "MUST NOT cache tickets"), and 0-RTT in C74. Noted separately that "must accept KeyUpdate with old keys" appears in both documents. Specified that the comparison covered selected sentences across the three sections rather than a full line-by-line diff of the sections. Updated U-12.
- Verified evidence: Cross-checked `refs/rfc/rfc8446.txt` and `rfc9846.txt` with `grep -n`. RFC 8446 lacks "MUST NOT send another KeyUpdate", "silently ignore", and "2^48". "MUST enforce that a KeyUpdate" is at 8446:4278, 9846:3392. Ticket sentence is at 8446:4122-4123, 9846:3259-3260. Matched verifier's line numbers.

### 1.3 C70 (Claim)
- Verdict: Partial match (Major). Quoting the abstract is weaker than the normative sentences in the body.
- Before: Quoted only the abstract sentence.
- After: Added RFC 9852 §4 "Any new protocol that uses TLS MUST specify TLS 1.3 as its default." / "MAY specify TLS 1.2 as an additional, non-default option", §5 "MUST be supported"/"MAY be supported", and the DTLS exclusion sentence; RFC 10015 body MUST NOT sentences (non-ephemeral FFDH, ephemeral FFDHE, RSA), SHOULD NOT (non-ephemeral ECDH, static DH certificates), and summary table.
- Verified evidence: Printed and verified `rfc9852.txt:119-124`, `:153-158`, `:19-21`, `:73-75`, `:160`; `rfc10015.txt:192-225`, `:766-778` directly.

### 1.4 I-2 (Implication)
- Verdict: Partial support (Major).
- Before: Described state machine input as `(last operation, SSL_get_error)`.
- After: Set inputs to the triple `(return value, SSL_get_error, increase in output BIO pending bytes before vs. after call)`, and documented asio's 5-step decision sequence and the fact that "checking output growth precedes checking WANT_READ" with line numbers. Marked the point that using only two values could stall with unsent ciphertext waiting as an interpretation derived from code structure. Added the fact that `WANT_READ` can also occur while unprocessed data remains (M-11) as C133.
- Verified evidence: Re-read `engine.ipp:285-290`, `:318-347` (output growth branch 323-327, WANT_READ 328-331), and `io.hpp:44-107`. Verified the corresponding sentence in 3.5 `SSL_get_error`.

### 1.5 I-3 (Implication)
- Verdict: Looser than evidence (Major).
- Before: After a write ending in `WANT_*`, "interleaving a read is permitted".
- After: Quoted both sentences from the man page original and noted that the original text is ambiguous. Revised the invariant to allow only draining the output BIO and repeating the same `SSL_write` after a write ending in `WANT_WRITE`, restricting reads to "when there is more data to read" as explicitly stated to be safe in the original text, and not broadening beyond the documented wording.
- Verified evidence: Original text of `SSL_get_error(3)` 3.5 (both sentences appear in the same paragraph).

### 1.6 I-7 (Implication)
- Verdict: Partial support (Major).
- Before: Stated that truncation is detected as `SSL_ERROR_SSL` + `UNEXPECTED_EOF_WHILE_READING`.
- After: Noted that this path occurs when OpenSSL's BIO observes EOF, whereas with a BIO pair OpenSSL does not know about transport EOF unless the app signals it with `BIO_shutdown_wr` (C130). asio does not use `BIO_shutdown_wr` and instead judges via `SSL_RECEIVED_SHUTDOWN` check in `map_error_code`. Revised the invariant to "directly check receipt of close_notify upon transport EOF" (supported by evidence), and left the approach of closing the input BIO so OpenSSL raises an error as U-28 (did not close by guessing).
- Verified evidence: `BIO_shutdown_wr` sentence in 3.5 `BIO_s_bio(3)`, `BIO_eof` sentence in 3.5 `BIO_s_mem(3)`, absence of `BIO_shutdown_wr` in asio file search, `io.hpp:44-107`.

### 1.7 I-12, Key Logging Row, and U-19 (Implication & Unverified)
- Verdict: Incomplete (Major).
- Before: Install keylog callback only in debug builds.
- After: Reflected the fact that in addition to app-side callbacks, starting in OpenSSL 3.5 a libssl built with `enable-sslkeylog` logs via environment variable alone and is off by default (C123), and added verifying that the linked OpenSSL was built without this option to deployment requirements. Same for the key logging row in the table. Closed U-19 (explicitly noted there is no documentation of behavior for libssl without the build option).
- Verified evidence: `INSTALL.md` 4.1.1 `:1090-1095`, 3.5.10 `:1102-1106`, `CHANGES.md@openssl-4.1.1:3684-3685` (3.5.0 section `:3420`), `INSTALL.md@openssl-4.1.1:595-599` (default-value documentation convention). Noted that "off by default" is inferred from this documentation convention.

### 1.8 I-13 (Implication)
- Verdict: Partial support (Major).
- After: Timer APIs are `SSL_get_event_timeout`/`SSL_handle_events`, cookie integrity is the application's responsibility (added original quote "This is an application responsibility." to C93), `DTLSv1_listen` does not support DTLS 1.3 and an object with max 1.3 silently downgrades to 1.2 while 1.3-only fails (C126), and DTLS 1.3 server uses `SSL_new_listener`.
- Verified evidence: Three sentences in 4.1 `DTLSv1_listen(3)`, "Unlike DTLSv1_listen(3)..." sentence in 4.1 DTLS 1.3 guide, "This is an application responsibility." in 3.5 cookie callback doc.

### 1.9 Version Conditions in I-4 and I-10
- Verdict: Follows. Omission of post-4.0 changes (Major).
- After: Added to I-4 that "this is a 3.5-edition rule and from 4.0 onward `SSL_get_error` does not rely on the error queue" (C124); added to I-10 and the client verification row that `SSL_set1_host` is deprecated in 4.0.0 with 4 replacement functions (C125) and that those functions are absent from the 3.5-edition docs. Added the "check whether credentials exist" sentence from 4.1 `SSL_get_verify_result` (C134). Added version-condition notes to C50 and C59 as well.
- Verified evidence: HISTORY sentence in 4.1 `SSL_get_error(3)`, `CHANGES.md@openssl-4.1.1:2316-2318` (section `:1927`), DEPRECATED FUNCTIONS and HISTORY in 4.1 `SSL_set1_host(3)`, absence of `set1_dnsname` in 3.5 `SSL_set1_host` (no search results), sentence in 4.1 `SSL_get_verify_result(3)`. Confirmed verifier's note that "3.5's same-thread sentence is missing in 4.1 docs" by zero search results for that phrase in the 4.1 edition.

### 1.10 Defaults Table "New Protocols" Row
- Before: "TLS 1.3 required possible (DTLS exempt)".
- After: New protocols default to TLS 1.3 and allow TLS 1.2 only as an optional non-default choice (RFC 9852 MUST/MAY); DTLS is outside the rule.
- Verified evidence: `rfc9852.txt:119-124`.

### 1.11 Three Missing Rows in Defaults Table
- Added: Trust store (C62, C63, C64, C132), DTLS minimum version (C128, DTLS rule in RFC 9325 §3.1), disabling `SSL_OP_LEGACY_SERVER_CONNECT` (C129). Reflected RFC 9325 §3.5 client MUST in the renegotiation row. Reflected RFC 10015 MUST NOT level and 4.0's new TLS 1.2 FFDHE support (C135) in the TLS 1.2 suites row.
- Verified evidence: `rfc9325.txt:335-348`, `:534-537`; LEGACY_SERVER_CONNECT sentence and SECURE RENEGOTIATION section ("If neither option is set then initial connections to unpatched servers will fail.") in 3.5 `SSL_CTX_set_options(3)`; "A missing default location is still treated as a success." in 3.5 `SSL_CTX_load_verify_locations(3)` (also in 4.1 edition); `NEWS.md@openssl-4.1.1:454-455`. Could not find the 3.5 default value of the option in docs, so left it as U-27.

### 1.12 Added Unverified Item: Default Session Ticket Key
- Added: U-26. Confirmed "By default OpenSSL will use stateless tickets." in 3.5 `SSL_CTX_set_options(3)` (C131), but `SSL_CTX_set_tlsext_ticket_key_cb(3)` has no description of default key lifetime or rotation. Explicitly stated "cannot be closed from documentation and must be verified by reading source or testing".

## 2. Minor Items

| Target | Correction Applied | Verified Evidence |
|--------|--------------------|-------------------|
| C02 | Corrected `get_output` 223-231, `put_input` 233-241, `io.hpp` sync 42-108 (branches 50/68/81), async 141-305 (branches 145, 185-186, 253, 273, 288) | Re-verified line numbers with `grep -n` |
| C03 | Added `SSL_ERROR_NONE` branch (338-342) and `unexpected_result` (343-347), function range 281-348; marked "for sending warning alert" as interpretation | Re-printed `engine.ipp:281-348` |
| C10 | Listed methods by case (`TLS_method`/`TLS_client_method`/`TLS_server_method`), line range 327-341 | Re-printed `context.ipp:325-342` |
| C38, U-08 | Deleted "not directly verified" caveat, quoted `rfc9846.txt:3857-3858`, closed U-08 | `sed -n 3857,3858p` |
| C42 | Corrected line range to 3342-3352 | Verifier's finding and `rfc9846.txt` line check |
| C74 | Marked parenthetical "multi-region server" note as RFC 8446 §8 text and replaced with RFC 9846 §8 "0-RTT adds an additional dimension if clients automatically retransmit..." (4347-4351) and "MUST only send early data which they deem safe to be replayed" (4357-4361) | `rfc9846.txt:4345-4362` |
| C87 | Added that 4.1.1 NEWS records fixes for 32878 and 33242 (33277 and 33278 have no fix entry) | `NEWS.md@openssl-4.1.1:89-96` |
| C102, U-16 | Recorded the fact that a commercial license exists (`LICENSING:29`) and narrowed U-16 to "terms" | `grep -n commercial` |
| C48, C35 | Added comment to C48 "statement within 3.5 scope; present in 4.1"; added original text of fast-shutdown condition to C35 | 4.1 `openssl-threads(7)`, 3.5 `SSL_shutdown(3)` |
| I-1 | Removed "kTLS transition in one place", specified `BIO_set_mem_eof_return(b, -1)` premise for memory BIO, and distinguished DTLS as datagram BIO | 3.5 `BIO_s_mem(3)` sentence (C17, C18) |
| I-5 | Added direct evidence from 4.1 docs (C127) | 4.1 `openssl-threads(7)` |
| I-6 | Separated certificate replacement and ticket key rotation | Callback description in C76 |
| I-8 | Added `SSL_shutdown` 0 and negative handling and fast-shutdown condition | C32, C35 |
| S-2 | Split into precedent for handling OpenSSL forks under one backend (curl) vs. separate implementations for libraries with different API models | C107 |
| Session ticket row | Changed "once a week or less" to "at least once a week (RFC 9325 example)", and removed "key sharing needed across multiple servers" as unsubstantiated | `rfc9325.txt:470-492` ("MUST be changed regularly, e.g., once every week") |
| Revocation check row | Added whether to fail when no response is received, and that callback is not invoked on resumed handshakes | C65, C67 |
| 0-RTT row | OpenSSL server also rejects early data by default (C136) | 3.5 `SSL_read_early_data(3)` |
| C82 | Fixed quote to match NEWS verbatim (including "and and" typo). Previously cleaned up duplication when quoting | `NEWS.md` 644-645 |

## 3. Four Items Remaining Unverified (Cannot Be Closed from Docs)

- Actual return behavior of `SSL_shutdown`: U-25.
- Error path when passing EOF via BIO pair: U-28 (I-7).
- Relationship between kTLS and BIO types: added "cannot be closed from documentation and must be verified by reading source or testing" to U-22.
- Default EOF behavior of memory BIO: added same wording to U-06.
None were closed by guessing.

## 4. Unapplied Findings

| Finding | Reason |
|---------|--------|
| ALPN row: whether client must check selected result if server ignored ALPN | Fact-checking suggestion where the verifier also noted "no evidence in R7". Did not open supporting primary text this time and did not alter the row without evidence. If needed, open `SSL_get0_alpn_selected(3)` and add as a separate claim |
| `...` in C48 quote is a continuous sentence in original | Addition on a "Match" item where the verifier judged "meaning is identical", so left unchanged |
| C84 dates for 4.0.4/3.5.10 verified via atom feed instead of API | Description of verifier's verification method. Claim in R7 main text (2026-12-01) is accurate. Did not re-run S-95 API call this time |
| Writing "NONE cannot occur on 0" based on "(e)" of verifier's C32 revision | Applied. However, marked it as an inference from documentation text (NONE only when ret > 0) and left actual behavior verification as U-25 |

## Post-Re-Verification Fixes (2026-12-06, Main Session)

Two items left unresolved in narrow re-verification (`v1-r07.md` Section 6) were directly checked against original texts and fixed by the main session. Under the protocol, re-verification occurs only once, so they were not sent back to the verifier. Because I-8 is a Major item, it will be cross-checked again as the basis for TLS shutdown handling decisions during plan verification (08).

| Location | Before | After | Verified Evidence |
|----------|--------|-------|-------------------|
| Implication I-8 (Major) | Both 0 and negative returns of `SSL_shutdown` are treated as "not finished yet", and `SSL_get_error` is called only when negative | Treat 0 as in progress without calling `SSL_get_error`. When negative, call `SSL_get_error`, retry only on `WANT_READ`/`WANT_WRITE`, and if `SSL_ERROR_SSL`/`SSL_ERROR_SYSCALL`, terminate as failure without calling `SSL_shutdown` again | `<0` description in `https://docs.openssl.org/3.5/man3/SSL_shutdown/`: "The shutdown was not successful. Call SSL_get_error(3) with the return value ret to find out the reason. It can occur if an action is needed to continue the operation for nonblocking BIOs." Under both `SSL_ERROR_SYSCALL` and `SSL_ERROR_SSL` in `https://docs.openssl.org/3.5/man3/SSL_get_error/`: "If this error occurs then no further I/O operations should be performed on the connection and SSL_shutdown() must not be called." (fetched via curl 2026-12-06) |
| C119, U-19 (Minor) | Stated "only in libssl with build option enabled" as coming from `INSTALL.md` | Noted that the basis for "only" is the preprocessor conditional in source rather than documentation, and added source S-106 | `https://raw.githubusercontent.com/openssl/openssl/openssl-3.5.10/ssl/ssl_lib.c` lines 3995-3997: `#ifndef OPENSSL_NO_SSLKEYLOG` / `const char *keylogfile = ossl_safe_getenv("SSLKEYLOGFILE");` / `#endif` |

Root cause: The wording in I-8 was copied by the author from the verifier's proposed text in main verification Section 2.4, and that proposed text omitted the fatal error case on negative return. The verifier corrected this themselves in re-verification. Supplementary suggestions in re-verification Section 6.10 (such as `CHANGES.md` evidence to narrow U-27 and U-29) were not applied. Those items remain unverified and are treated as assumptions in the plan.
