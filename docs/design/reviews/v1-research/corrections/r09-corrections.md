---
doc_id: "NET-ARCH-026"
doc_title: "corrections_R9. R9 Cross-Verification Correction Log"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# corrections_R9. R9 Cross-Verification Correction Log

Verification report: `reviews/v1-research/v1-r09.md`. Applied date: 2026-12-06. Evidence was re-verified by the author directly against the original sources.

Claim IDs were not changed. No claims were retracted.

## 1. R9-C43 (2.4)

- Reviewer verdict: Mismatch (Minor)
- Before: Generally 1x.
- After: Generally 7x.
- Verified evidence: Re-opened the original HTML and plain text of S-71 and checked the `-j[num]` entry. Across a line break, "but 7" continues on the next line as "times the number of CPU cores is a good figure to start with, or 1.3 times if Valgrind is in use, or 5 times for torture tests". The reviewer's finding is correct.

## 2. R9-C16 (2.2)

- Reviewer verdict: Partial match (Minor)
- Before: Monitors crashes using `ptrace`.
- After: For crash monitoring, uses `ptrace` on Linux, NetBSD, and Android, and the POSIX signal interface on FreeBSD, OpenBSD, macOS, and Windows (Cygwin) (USAGE.md compatibility table; the README body mentions only `ptrace` usage).
- Verified evidence: Re-opened the "Compatibility list" table in `docs/USAGE.md` of S-11: GNU/Linux, NetBSD, and Android list "ptrace() API", while FreeBSD, OpenBSD, Mac OS X, and Windows list "POSIX signal interface" (with Windows marked "via CygWin").

## 3. R9-C25 (2.3)

- Reviewer verdict: Partial match (Minor)
- Before: Unit tests are also registered separately in both `native` and `simulation` runtime modes
- After: Unit tests are also registered separately in both `native` and `simulation` runtime modes (Flow itself has only a `native` entry)
- Verified evidence: Original text of S-22: "ctest -L '^fdbclient_test$' selects both client modes. Flow has only a native entry."

## 4. R9-C28 (2.3)

- Reviewer verdict: Partial match (Minor)
- Before: Another approach is to run regular non-deterministic software inside a deterministic hypervisor. It states that practical adoption of this approach was pioneered at FoundationDB and AWS around 2010.
- After: Another approach is to run regular non-deterministic software inside a deterministic hypervisor (using systems such as Antithesis). The target of "generally impractical" is the preceding FoundationDB-style approach for systems already in production. It states that practical adoption of DST itself (the overall approach defined above) was pioneered at FoundationDB and AWS around 2010.
- Verified evidence: Re-read the original text of S-25. Immediately following the DST definition paragraph comes "Practical adoption of this approach was pioneered at FoundationDB and Amazon Web Services around 2010", whereas "One approach, popularized by FoundationDB ..." and "Another approach is to run regular non-deterministic software inside a deterministic hypervisor" are separate paragraphs. The reviewer's finding is correct.

## 5. R9-C44 (2.5)

- Reviewer verdict: Partial match (Minor)
- Before: Mounts the server test configuration file (`fuzzingserver.json`).
- After: The Docker image runs in `fuzzingserver` mode by default, which tests WebSocket **client** implementations (Autobahn acts as the server and the client under test connects to it). WebSocket **server** implementations are tested in `fuzzingclient` mode (Autobahn acts as the client and connects to the target server; the README example uses TCP port 9001 and 521 test cases). Mounts the configuration file `fuzzingserver.json`.
- Verified evidence: S-38 README: "the image will run the testsuite in so-called \"fuzzingserver\" mode. This is the mode used to test your WebSocket _client_ implementations."; "To test a **WebSocket client implementation** ... start wstest in **fuzzing server mode**"; "run wstest in **fuzzing client mode** ... connecting on TCP port 9001 to the WebSocket servers to be tested"; example output "Ok, will run 521 test cases against 1 servers".

## 6. R9-C45 (2.5)

- Reviewer verdict: Major 2 (Missing test direction)
- Before: The README does not mention RFC 9113.
- After: The README does not mention RFC 9113. The test target is servers only: the README "Your server" section states response requirements for the target server, Spec ID `generic` is "Generic test cases for HTTP/2 servers", and the option list has no client-testing mode.
- Verified evidence: Re-opened the S-39 README and verified "## Your server", `generic | Generic test cases for HTTP/2 servers` in the Spec ID table, and the flag list (`-h` target host, `-p` target port, no client mode).

## 7. R9-C47 (2.5)

- Reviewer verdict: Partial match (Minor)
- Before: chacha20, keyupdate, retry
- After: chacha20, keyupdate (client only), retry
- Verified evidence: Original text of S-42: "KeyUpdate (`keyupdate`, client only)".

## 8. R9-C47 (2.5, Case List)

- Reviewer verdict: Partial match (Minor)
- Before: QUIC test cases: handshake,
- After: QUIC test cases: versionnegotiation, handshake,
- Verified evidence: Line 16 of S-42: "Version Negotiation (`versionnegotiation`): Tests that a server sends a Version Negotiation packet in response to an unknown QUIC version number." There are 14 case identifiers.

## 9. R9-C49 (2.5)

- Reviewer verdict: Partial match (Minor)
- Before: Prerequisites: Python and `tlslite-ng`, with the server under test responding to HTTP queries on port 4433 on the same machine.
- After: Default prerequisites: Python and `tlslite-ng`, with the server under test responding to HTTP queries on port 4433 on the same machine (`localhost`). Scripts allow overriding the target with `-h` (host) and `-p` (port) arguments. Per the README, the test target is a server ("the server you want to test").
- Verified evidence: S-44 README: "All scripts also accept `--help` ..., `-h` to specify the hostname or IP address of the server-to-be-tested and `-p` to specify the port of the service to be tested."

## 10. R9-C64 (2.7)

- Reviewer verdict: Partial match (Minor)
- Before: | [Verified] | [S-60] |
- After: | [Verified] | [S-60], [S-85] |
- Verified evidence: The language guide page (`codeql-for-cpp`) was already opened during the investigation. Its table of contents includes "Analyzing data flow in C and C++", "Using range analysis for C and C++", and "Customizing library models for C and C++". Added this URL to Sources as S-85.

## 11. R9-C70 (2.8)

- Reviewer verdict: Section 3.1 UB row evidence reinforcement (Minor)
- Before: (4) Formal methods: CBMC, SAW
- After: (4) Formal methods: CBMC (documentation states: "checks for various further variants of undefined behavior"), SAW
- Verified evidence: Re-opened the CBMC quote block in S-65 (`s2n-tls` `tests/README.md`) and verified: "CBMC verifies memory safety (which includes array bounds checks and checks for the safe use of pointers), checks for various further variants of undefined behavior, and user-specified assertions."

## 12. R9-C80 (2.11)

- Reviewer verdict: Additional fact (Minor)
- Before: Nested virtualization is "not officially supported".
- After: Nested virtualization is "not officially supported", and the arm64 macOS runners section states "Nested-virtualization is not supported due to the limitation of Apple's Virtualization Framework." (S-77).
- Verified evidence: Re-opened the "Limitations for arm64 macOS runners" section in S-77 and confirmed that sentence.

## 13. R9-C81 (2.11)

- Reviewer verdict: Partial match (Minor)
- Before: Workflow run 35 days, hosted runner job execution time 6 hours, job queue time 24 hours.
- After: Workflow run 35 days, GitHub-hosted runner job execution time 6 hours. For self-hosted runners, job execution time is 5 days and job queue time is 24 hours (the target column for that row in the table is Self-hosted).
- Verified evidence: Parsed the original HTML table in S-78 row by row: `[Self-hosted | Job execution time | 5 days]`, `[Self-hosted | Job queue time | 24 hours]`, `[All GitHub-hosted runners | Job execution time | 6 hours]`. When reading plain text only, the target cell appeared at the end of the line, causing me to misread the 24-hour queue time as belonging to hosted runners. The reviewer's finding is correct.

## 14. R9-C82 (2.11)

- Reviewer verdict: Partial match (Minor)
- Before: The issue author on an Ubuntu runner
- After: The issue body (text transferred from another ticket) describes an Ubuntu runner
- Verified evidence: Original text of S-80: "This issue is transferred from here. In this ticket, the user is trying to reach the IPv6 address ...".

## 15. R9-C82 (2.11, Respondent)

- Reviewer verdict: Partial match (Minor)
- Before: GitHub maintainer reply (2020-05-05)
- After: Reply from a user badged as a repository Contributor (2020-05-05)
- Verified evidence: In S-80, only "Contributor" appears next to that commenter's name. There is no indication that the commenter is a GitHub employee.

## 16. Section 4.1 Unverified Item 6

- Reviewer verdict: C82 wording alignment
- Before: Only a 2020 maintainer reply and the issue's Closed status were verified (C82)
- After: Only a 2020 reply from a Contributor-badged user and the issue's Closed status were verified (C82)
- Verified evidence: Same as the C82 revision above.

## 17. R9-C84 (2.11)

- Reviewer verdict: Partial match (Minor)
- Before: tlsfuzzer is hardcoded to `localhost:4433` (R9-C49)
- After: tlsfuzzer defaults to `localhost:4433` and can be overridden with `-h`/`-p` (R9-C49)
- Verified evidence: Same as the R9-C49 revision (S-44).

## 18. Section 3.1 Undefined Behavior Row

- Reviewer verdict: Partial lack of evidence (Minor)
- Before: UBSan (C04), CBMC (C68) |
- After: UBSan (C04), CBMC (C70: s2n documentation describes CBMC as checking "various further variants of undefined behavior"; CBMC README C68 lists only array bounds, pointers, exceptions, and assertions) |
- Verified evidence: Compared the wording in the C68 CBMC README against the C70 quote.

## 19. Section 3.1 Data Races Row

- Reviewer verdict: Caveat needed (Minor)
- Before: schedule exploration tools such as `loom`/`shuttle`/`Relacy` (C31, C32, C34)
- After: schedule exploration tools such as `loom`/`shuttle` (Rust crates, not directly applicable to C++ code, C31, C32) and `Relacy` (candidate for C++, details unverified, C34)
- Verified evidence: Confirmed from the S-28 and S-29 READMEs that C31 and C32 target Rust crates (`Cargo`, `cargo test`).

## 20. Section 3.1 Deadlocks Row

- Reviewer verdict: Evidence nature mismatch (Minor)
- Before: TSA `ACQUIRED_BEFORE/AFTER` (C59), CSA `unix.BlockInCriticalSection` (C62) | Documentation does not detail detection limitations (unverified) |
- After: TSA `ACQUIRED_BEFORE/AFTER` (C59) | Documentation does not detail detection limitations (unverified). CSA `unix.BlockInCriticalSection` checks for blocking calls (`sleep`, `getc`, `fgets`, `read`, `recv`) inside critical sections rather than deadlocks (C62) |
- Verified evidence: Re-opened the checker description in S-58: "Check for calls to blocking functions inside a critical section."

## 21. Section 3.1 Parser Bugs Row

- Reviewer verdict: Overgeneralization (Minor)
- Before: Fuzzers assume per-input in-process execution; persistent threads or global state cause unstable results (C13)
- After: libFuzzer (in-process) yields unreliable results when persistent threads or unreset global state exist (C13). AFL++ defaults to fork mode and provides persistent mode separately (C15)
- Verified evidence: The S-10 features table lists "Persistent Mode" as a separate entry.

## 22. Section 3.1 Protocol Non-Conformance Row

- Reviewer verdict: Major 2 (Missing test direction)
- Before: h2spec (C45), Autobahn (C44), QUIC Interop Runner (C47), tlsfuzzer (C49), gRPC interop (C52), s2n `integrationv2`-style cross-implementation testing (C70) | QUIC Runner assumes Docker and `linux/amd64` (C47). Dedicated tools for HTTP/3 or WebSocket over HTTP/2 were not investigated here |
- After: h2spec (C45, server testing only), Autobahn (C44, both client and server), QUIC Interop Runner (C47, pairs clients and servers), tlsfuzzer (C49, server target), gRPC interop (C52, defines both client and server cases), s2n `integrationv2`-style cross-implementation testing (C70) | No tool testing HTTP/2 client conformance was found within the scope of this survey (h2spec is server-only, C45). QUIC Runner assumes Docker and `linux/amd64` (C47). Dedicated tools for HTTP/3 or WebSocket over HTTP/2 were not investigated here |
- Verified evidence: Re-opened S-39, S-38, S-44, S-41, and S-47 to confirm test direction. The gRPC documentation contains both Client and Server sections.

## 23. Section 3.1 Performance Regressions Row

- Reviewer verdict: Unsupported cell (Minor)
- Before: wrk2 / k6 open model (C53, C54), h2load (C46), Google Benchmark + `compare.py` (C57), `github-action-benchmark` (C58), `iperf3` (C56) |
- After: wrk2 / k6 open model (C53, C54), Google Benchmark + `compare.py` (C57), `github-action-benchmark` (C58). `h2load` generates concurrency-based load (`-c`/`-m`), and no documentation of open-model or coordinated-omission handling was found (C46). `iperf3` measures bandwidth between its own client and server, making it a network path baseline tool (C56) |
- Verified evidence: Re-read S-40 and S-55 and confirmed there is no mention of an open model.

## 24. Section 3.2 Injectable Time Source Row

- Reviewer verdict: Major 1 (C28 overgeneralization)
- Before: Every deterministic simulation example replaces the clock with a fake. VOPR stubs out clock, network, and disk (C26); Flow supports both production and simulated execution in one runtime (C25); and the DST definition includes making clocks deterministic (C28). DST is described as needing to be designed from the start so "all non-deterministic elements are swappable", and retrofitting existing systems is described as impractical (C28). |
- After: VOPR stubs out clock, network, and disk (C26); Flow supports both production and simulated execution in one runtime (C25); and DST is defined by making nondeterministic sources like clocks deterministic (C28). The same document notes that the FoundationDB-style approach (designing all nondeterministic components to be pluggable) requires building the entire system and its dependencies on that premise and is "generally impractical for systems already in production", proposing running unmodified software under a deterministic hypervisor (Antithesis) as an alternative (C27, C28). Interpretation: this greenfield project can take the FoundationDB path from the start, which requires clock injection; lacking this seam does not make DST impossible (the hypervisor path is a documented alternative). |
- Verified evidence: Re-opened S-25, S-24, S-23, and S-22. The Antithesis documentation (S-24) states "everything is running in our fault-filled environment" with no software modification requirement, and S-25 describes the deterministic hypervisor approach separately. `turmoil` (S-26) has no description of clocks. Therefore, stating that "every example replaces the clock" was incorrect.

## 25. Section 3.2 Socket and Network Row

- Reviewer verdict: Overstatement (Minor)
- Before: Without this seam, fault injection is restricted to external tools like `netem` and `Toxiproxy` (C37, C39).
- After: Without this seam, fault injection is restricted to external tools like `netem` and `Toxiproxy` or syscall-level injection (`libfiu`, `fail-nth`) (C37, C39, C40, C41).
- Verified evidence: C40 and C41 are existing claims within the document.

## 26. Section 3.2 Executor Row

- Reviewer verdict: Overstatement (Minor)
- Before: `madsim` requires replacing all dependent crates with drop-in replacement packages (C30).
- After: `madsim` requires replacing dependent crates touching I/O, time, or randomness (such as `tokio`) with replacement or patched crates (C30).
- Verified evidence: Re-read the replacement list (`tokio`, `tonic`, `etcd-client`, `rdkafka`, `aws-sdk-s3`) and `[patch.crates-io]` list (`quanta`, `getrandom`, etc.) in the S-27 README.

## 27. Section 3.2 Pure Entry Points Row

- Reviewer verdict: Supporting evidence added
- Before: nghttp2 fuzzes its parser directly and uses `h2spec` recordings as corpus seeds (C24).
- After: nghttp2 fuzzes its parser directly and uses `h2spec` recordings as corpus seeds (C24). Its `fuzz_target.cc` creates a session via `nghttp2_session_server_new` inside `LLVMFuzzerTestOneInput` and feeds byte arrays directly to `nghttp2_session_mem_recv2(session, data, size)` (S-86).
- Verified evidence: Directly downloaded `fuzz_target.cc` and verified those three function calls.

## 28. Section 3.2 Fault Injection Points Row

- Reviewer verdict: Partial mismatch (Minor)
- Before: Kernel `fail-nth` is limited to allocations inside syscalls (C41).
- After: Kernel `fail-nth` is limited to kernel fault sites inside syscalls (all types: slab, futex, etc.) (C41; that it cannot create userspace failure points is an interpretation).
- Verified evidence: Original text of S-37: "Note that this file enables all types of faults (slab, futex, etc)."

## 29. Section 3.2 Ports and Addresses Row

- Reviewer verdict: Example error (Minor)
- Before: Hardcoded ports risk collisions under parallel execution (interpretation; C78 and C49 are examples that use fixed ports).
- After: Hardcoded ports risk collisions under parallel execution (interpretation; fixed-port examples are nghttp2 integration tests using 3009 in C78, while tlsfuzzer defaults to 4433 but supports overrides via flags in C49).
- Verified evidence: Same as the C49 revision.

## 30. Section 3.3 ASan, UBSan Row

- Reviewer verdict: Overstated wording (Minor)
- Before: Supported by both Clang and GCC; Windows is
- After: Supported per Clang docs (GCC/MSVC per-OS support was not surveyed here); Windows is
- Verified evidence: Only S-01 and S-04 serve as evidence for the OS support list.

## 31. Section 3.3 CI Fuzzing Row

- Reviewer verdict: Supplementation (Minor)
- Before: The 6-hour job limit in GitHub Actions (C81)
- After: The 6-hour job limit on GitHub-hosted runners (5 days on self-hosted, C81)
- Verified evidence: Same as the C81 revision above.

## 32. Section 3.3 Deterministic Simulation Row

- Reviewer verdict: Major 1 (C28 overgeneralization)
- Before: All time, network, randomness, and scheduling seams (3.2) are required. Must be runnable on a single thread (C25). Retrofitting is impractical (C28). Invariant checkers (properties) must still be written separately inside the simulation (C26, C27). |
- After: Choosing FoundationDB-style DST requires time, network, randomness, and scheduling seams (Section 3.2) (C25, C26, C28). FoundationDB simulates an entire cluster in a single-threaded process (C25, one example). This approach is described as generally impractical for systems already in production, with a deterministic hypervisor (Antithesis) as the alternative (C28). Either way, invariant checkers (properties) must be written separately (C26, C27). |
- Verified evidence: Same primary source verification as the Section 3.2 Injectable Time Source row above.

## 33. Section 3.3 netem Row

- Reviewer verdict: Insufficient evidence (Minor)
- Before: Linux `tc` and root privileges (C37, `sudo` statement in C80), TCP
- After: Linux `tc` (C37). `tc-netem(8)` does not explicitly state root is required (interpretation); the Toxiproxy README states "Linux tools like `nc` and so on are not cross-platform and require root" (C39), and runners provide passwordless `sudo` (C80). TCP
- Verified evidence: Searched S-34 for `root`, `privilege`, and `CAP_NET_ADMIN`, finding none.

## 34. Section 3.3 Conformance and Interoperability Row

- Reviewer verdict: Major 2 (Missing test direction)
- Before: Because h2spec (C45), Autobahn (C44), and tlsfuzzer (C49) launch a server locally and have an external process connect to it, a test server executable (fixed config, configurable port argument) is required. QUIC Runner requires following the Docker image and `TESTCASE` environment variable conventions (C47). |
- After: Required harnesses depend on testing direction. h2spec (C45) and tlsfuzzer (C49) test servers only, requiring a test server executable (fixed config, configurable port argument). Autobahn requires a server executable for server testing (`fuzzingclient`) and a test client executable for client testing (`fuzzingserver`) (C44). QUIC Runner pairs clients and servers and requires Docker images conforming to the `TESTCASE` env var convention (C47). Gap: no HTTP/2 client conformance tool was found in this survey (C45). gRPC interop covers clients at the gRPC semantic level (C52). How to close this gap (cross-testing against peer servers, custom harness) is an interpretation/design judgment to be decided in a later phase. |
- Verified evidence: Re-opened S-38, S-39, S-44, and S-47 to confirm direction.

## 35. Section 3.3 Load and Performance Row

- Reviewer verdict: Interpretation exceeds evidence (Minor)
- Before: Consider self-hosted runners or relative comparison due to hosted-runner noise (C58, C57; noise figures unverified).
- After: Because hosted runners may exhibit measurement noise (unverified; not stated in C58), self-hosted runners (C58, C81) or relative comparisons (C57) are options.
- Verified evidence: Aligned with C58's own statement ("no statement about measurement noise on hosted runners was found in this document").

## 36. Section 5 Sources Table

- Reviewer verdict: Addition
- Before: | S-84 | RFC 9113 HTTP/2 (RFC Editor info) | https://www.rfc-editor.org/info/rfc9113 | RFC Editor |
- After: | S-84 | RFC 9113 HTTP/2 (RFC Editor info) | https://www.rfc-editor.org/info/rfc9113 | RFC Editor |
| S-85 | CodeQL for C and C++ (language guide) | https://codeql.github.com/docs/codeql-language-guides/codeql-for-cpp/ | GitHub |
| S-86 | nghttp2 fuzz/fuzz_target.cc | https://raw.githubusercontent.com/nghttp2/nghttp2/master/fuzz/fuzz_target.cc | nghttp2 Project |
- Verified evidence: Both S-85 and S-86 were opened directly on 2026-12-06.

## Findings Not Applied

None. All 22 findings from the reviewer (1 mismatch, 10 partial matches, 2 major, plus minor points and missed facts in the Design Implications section) were re-checked against primary sources and all were confirmed accurate. Two items were handled differently from the reviewer's suggested wording:

- Section 3.1 "Undefined behavior" row: The reviewer suggested "either change the citation to C70/S-65 or remove CBMC." Because S-65 actually contains that statement, CBMC was retained and the citation was changed to C70, with the quote also added to C70.
- C47: Instead of the reviewer's suggestion to change the list to "e.g.:", `versionnegotiation` was added to the list and "(client only)" was added to `keyupdate`.

## Handling of Reviewer-Noted "Missed Facts"

- Section 4 item 1 (h2spec tests servers only): Applied to C45, Section 3.1 Protocol non-conformance row, and Section 3.3 Conformance row (see items above).
- Section 4 item 2 (self-hosted 5 days): Applied to C81 and Section 3.3 CI fuzzing row.
- Section 4 item 3 (macOS arm64 nested virtualization unsupported): Applied to C80.
