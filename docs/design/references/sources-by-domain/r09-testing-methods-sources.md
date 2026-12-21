---
doc_id: "NET-QUAL-007"
doc_title: "R9. Asynchronous Network Testing Methods and Tooling Sources"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "QUAL"
---

# R9. Asynchronous Network Testing Methods and Tooling Sources

> **Source Research Document**: [`research/r09-testing-methods.md`](../../research/r09-testing-methods.md)  
> **First Cross-Verification**: [`reviews/v1-research/v1-r09.md`](../../reviews/v1-research/v1-r09.md)  
> **Scope**: 86 unique source IDs (`S-01` ~ `S-86`), 89 external URLs  
> **Canonical Notice**: This file is a catalog extracted verbatim from the `Sources` section of the source research document. Source IDs (`S-nn`) are numbered independently per research document ([`meta/namespaces.md`](../../meta/namespaces.md) Table 2).

---

## 5. Sources

All sources were verified on 2026-12-06.

| ID | Title | URL | Publisher |
|----|-------|-----|-----------|
| S-01 | AddressSanitizer | https://clang.llvm.org/docs/AddressSanitizer.html | LLVM/Clang Project |
| S-02 | ThreadSanitizer | https://clang.llvm.org/docs/ThreadSanitizer.html | LLVM/Clang Project |
| S-03 | MemorySanitizer | https://clang.llvm.org/docs/MemorySanitizer.html | LLVM/Clang Project |
| S-04 | UndefinedBehaviorSanitizer | https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html | LLVM/Clang Project |
| S-05 | LeakSanitizer | https://clang.llvm.org/docs/LeakSanitizer.html | LLVM/Clang Project |
| S-06 | Program Instrumentation Options (GCC) | https://gcc.gnu.org/onlinedocs/gcc/Instrumentation-Options.html | GNU Project |
| S-07 | clang/lib/Driver/SanitizerArgs.cpp (`IncompatibleGroups`) | https://raw.githubusercontent.com/llvm/llvm-project/main/clang/lib/Driver/SanitizerArgs.cpp | LLVM Project |
| S-08 | libFuzzer | https://llvm.org/docs/LibFuzzer.html | LLVM Project |
| S-09 | AFLplusplus README | https://raw.githubusercontent.com/AFLplusplus/AFLplusplus/stable/README.md | AFL++ Project |
| S-10 | AFL++ docs/features.md, instrumentation/README.persistent_mode.md | https://raw.githubusercontent.com/AFLplusplus/AFLplusplus/stable/docs/features.md , https://raw.githubusercontent.com/AFLplusplus/AFLplusplus/stable/instrumentation/README.persistent_mode.md | AFL++ Project |
| S-11 | honggfuzz README, docs/USAGE.md, docs/PersistentFuzzing.md | https://raw.githubusercontent.com/google/honggfuzz/master/README.md , https://raw.githubusercontent.com/google/honggfuzz/master/docs/USAGE.md , https://raw.githubusercontent.com/google/honggfuzz/master/docs/PersistentFuzzing.md | Google |
| S-12 | Accepting new projects (OSS-Fuzz) | https://google.github.io/oss-fuzz/getting-started/accepting-new-projects/ | Google OSS-Fuzz |
| S-13 | Setting up a new project (OSS-Fuzz) | https://google.github.io/oss-fuzz/getting-started/new-project-guide/ | Google OSS-Fuzz |
| S-14 | Continuous Integration (CIFuzz) | https://google.github.io/oss-fuzz/getting-started/continuous-integration/ | Google OSS-Fuzz |
| S-15 | ClusterFuzzLite | https://google.github.io/clusterfuzzlite/ | Google |
| S-16 | ClusterFuzzLite: GitHub Actions | https://google.github.io/clusterfuzzlite/running-clusterfuzzlite/github-actions/ | Google |
| S-17 | libprotobuf-mutator README | https://raw.githubusercontent.com/google/libprotobuf-mutator/master/README.md | Google |
| S-18 | AFLNet README | https://raw.githubusercontent.com/aflnet/aflnet/master/README.md | AFLNet Project |
| S-19 | The HTTP Garden (arXiv:2405.17737) | https://arxiv.org/abs/2405.17737 | arXiv, Kallus et al. |
| S-20 | nghttp2 fuzz/README.rst | https://raw.githubusercontent.com/nghttp2/nghttp2/master/fuzz/README.rst | nghttp2 Project |
| S-21 | nghttp2 README.rst | https://raw.githubusercontent.com/nghttp2/nghttp2/master/README.rst | nghttp2 Project |
| S-22 | Simulation and Testing (FoundationDB 8.0.1 documentation) | https://apple.github.io/foundationdb/testing.html | FoundationDB Project |
| S-23 | Deterministic Simulation Testing (docs/internals/vopr.md) | https://raw.githubusercontent.com/tigerbeetle/tigerbeetle/main/docs/internals/vopr.md | TigerBeetle |
| S-24 | How Antithesis works | https://antithesis.com/docs/introduction/how_antithesis_works/ | Antithesis |
| S-25 | Deterministic simulation testing - how it works and when to use it | https://antithesis.com/docs/resources/deterministic_simulation_testing/ | Antithesis |
| S-26 | turmoil README | https://raw.githubusercontent.com/tokio-rs/turmoil/main/README.md | tokio-rs |
| S-27 | MadSim README | https://raw.githubusercontent.com/madsim-rs/madsim/main/README.md | madsim-rs |
| S-28 | Loom README | https://raw.githubusercontent.com/tokio-rs/loom/master/README.md | tokio-rs |
| S-29 | Shuttle README | https://raw.githubusercontent.com/awslabs/shuttle/main/README.md | AWS Labs |
| S-30 | Relacy README | https://raw.githubusercontent.com/dvyukov/relacy/master/README.md | dvyukov |
| S-31 | rr README | https://raw.githubusercontent.com/rr-debugger/rr/master/README.md | rr-debugger |
| S-32 | Introducing rr Chaos Mode | https://robert.ocallahan.org/2016/02/introducing-rr-chaos-mode.html | Robert O'Callahan (rr creator) |
| S-33 | Debugging Firefox with rr | https://raw.githubusercontent.com/mozilla-firefox/firefox/main/docs/contributing/debugging/debugging_firefox_with_rr.md | Mozilla |
| S-34 | tc-netem(8) | https://man7.org/linux/man-pages/man8/tc-netem.8.html | Linux man-pages |
| S-35 | Toxiproxy README | https://raw.githubusercontent.com/Shopify/toxiproxy/main/README.md | Shopify |
| S-36 | libfiu - Fault injection in userspace | https://blitiri.com.ar/p/libfiu/ | libfiu author |
| S-37 | Fault injection capabilities infrastructure | https://docs.kernel.org/fault-injection/fault-injection.html | Linux kernel documentation |
| S-38 | Autobahn\|Testsuite README | https://raw.githubusercontent.com/crossbario/autobahn-testsuite/master/README.md | crossbario |
| S-39 | h2spec README | https://raw.githubusercontent.com/summerwind/h2spec/master/README.md | summerwind |
| S-40 | h2load - HTTP/2 benchmarking tool - HOW-TO | https://nghttp2.org/documentation/h2load-howto.html | nghttp2 Project |
| S-41 | QUIC Interop Runner README | https://raw.githubusercontent.com/quic-interop/quic-interop-runner/master/README.md | quic-interop |
| S-42 | QUIC Interop Runner quic.md | https://raw.githubusercontent.com/quic-interop/quic-interop-runner/master/quic.md | quic-interop |
| S-43 | testssl.sh README (3.2 branch) | https://raw.githubusercontent.com/testssl/testssl.sh/3.2/Readme.md | testssl.sh Project |
| S-44 | tlsfuzzer README | https://raw.githubusercontent.com/tlsfuzzer/tlsfuzzer/master/README.md | tlsfuzzer Project |
| S-45 | TLS-Attacker README | https://raw.githubusercontent.com/tls-attacker/TLS-Attacker/main/README.md | TLS-Attacker Project |
| S-46 | badssl.com README | https://raw.githubusercontent.com/chromium/badssl.com/master/README.md | Chromium Project |
| S-47 | Interoperability Test Case Descriptions | https://raw.githubusercontent.com/grpc/grpc/master/doc/interop-test-descriptions.md | gRPC Project |
| S-48 | wrk2 README | https://raw.githubusercontent.com/giltene/wrk2/master/README.md | Gil Tene |
| S-49 | Open and closed models (k6) | https://grafana.com/docs/k6/latest/using-k6/scenarios/concepts/open-vs-closed/ | Grafana Labs |
| S-50 | HdrHistogram README | https://raw.githubusercontent.com/HdrHistogram/HdrHistogram/master/README.md | HdrHistogram Project |
| S-51 | Google Benchmark user guide | https://raw.githubusercontent.com/google/benchmark/main/docs/user_guide.md | Google |
| S-52 | Google Benchmark tools.md (compare.py) | https://raw.githubusercontent.com/google/benchmark/main/docs/tools.md | Google |
| S-53 | Google Benchmark reducing_variance.md | https://raw.githubusercontent.com/google/benchmark/main/docs/reducing_variance.md | Google |
| S-54 | github-action-benchmark README | https://raw.githubusercontent.com/benchmark-action/github-action-benchmark/master/README.md | benchmark-action |
| S-55 | iperf3 README | https://raw.githubusercontent.com/esnet/iperf/master/README.md | ESnet |
| S-56 | Thread Safety Analysis | https://clang.llvm.org/docs/ThreadSafetyAnalysis.html | LLVM/Clang Project |
| S-57 | Clang-Tidy checks | https://clang.llvm.org/extra/clang-tidy/ | LLVM Project |
| S-58 | Clang Static Analyzer available checkers | https://clang.llvm.org/docs/analyzer/checkers.html | LLVM/Clang Project |
| S-59 | Cppcheck README | https://raw.githubusercontent.com/danmar/cppcheck/main/readme.md | cppcheck Project |
| S-60 | CodeQL query help for C and C++ | https://codeql.github.com/codeql-query-help/cpp/ | GitHub |
| S-61 | Coverity Scan FAQ | https://scan.coverity.com/faq | Black Duck |
| S-62 | tlaplus/Examples | https://github.com/tlaplus/Examples | TLA+ Project |
| S-63 | Network Semantics (Netsem) | https://www.cl.cam.ac.uk/~pes20/Netsem/ | University of Cambridge |
| S-64 | CBMC README | https://raw.githubusercontent.com/diffblue/cbmc/develop/README.md | diffblue |
| S-65 | s2n-tls testing (tests/README.md) | https://raw.githubusercontent.com/aws/s2n-tls/main/tests/README.md | AWS |
| S-66 | s2n-tls CBMC Proof Infrastructure (tests/cbmc/README.md) | https://raw.githubusercontent.com/aws/s2n-tls/main/tests/cbmc/README.md | AWS |
| S-67 | Source-based Code Coverage | https://clang.llvm.org/docs/SourceBasedCodeCoverage.html | LLVM/Clang Project |
| S-68 | Invoking gcov (GCC) | https://gcc.gnu.org/onlinedocs/gcc/Invoking-Gcov.html | GNU Project |
| S-69 | Mull README | https://raw.githubusercontent.com/mull-project/mull/main/README.md | Mull Project |
| S-70 | How SQLite Is Tested | https://www.sqlite.org/testing.html | SQLite Project |
| S-71 | runtests.pl (curl docs/runtests) | https://curl.se/docs/runtests.html | curl Project |
| S-72 | The curl Test Suite | https://curl.se/dev/tests-overview.html | curl Project |
| S-73 | libuv README | https://raw.githubusercontent.com/libuv/libuv/v1.x/README.md | libuv Project |
| S-74 | Tokio docs/contributing/pull-requests.md | https://raw.githubusercontent.com/tokio-rs/tokio/master/docs/contributing/pull-requests.md | tokio-rs |
| S-75 | tokio/src/loom/mod.rs | https://raw.githubusercontent.com/tokio-rs/tokio/master/tokio/src/loom/mod.rs | tokio-rs |
| S-76 | tokio/Cargo.toml | https://raw.githubusercontent.com/tokio-rs/tokio/master/tokio/Cargo.toml | tokio-rs |
| S-77 | GitHub-hosted runners reference | https://docs.github.com/en/actions/reference/runners/github-hosted-runners | GitHub |
| S-78 | Actions limits | https://docs.github.com/en/actions/reference/limits | GitHub |
| S-79 | About GitHub-hosted runners (concepts) | https://docs.github.com/en/actions/using-github-hosted-runners/using-github-hosted-runners/about-github-hosted-runners | GitHub |
| S-80 | IPv6 on GitHub-hosted runners, actions/runner-images #668 | https://github.com/actions/runner-images/issues/668 | GitHub (issue thread) |
| S-81 | Documentation for /proc/sys/kernel/ (`io_uring_disabled`) | https://docs.kernel.org/admin-guide/sysctl/kernel.html | Linux kernel documentation |
| S-82 | ip(7) | https://man7.org/linux/man-pages/man7/ip.7.html | Linux man-pages |
| S-83 | Flaky Tests at Google and How We Mitigate Them | https://testing.googleblog.com/2016/05/flaky-tests-at-google-and-how-we.html | Google Testing Blog |
| S-84 | RFC 9113 HTTP/2 (RFC Editor info) | https://www.rfc-editor.org/info/rfc9113 | RFC Editor |
| S-85 | CodeQL for C and C++ (language guide) | https://codeql.github.com/docs/codeql-language-guides/codeql-for-cpp/ | GitHub |
| S-86 | nghttp2 fuzz/fuzz_target.cc | https://raw.githubusercontent.com/nghttp2/nghttp2/master/fuzz/fuzz_target.cc | nghttp2 Project |
