---
doc_id: "NET-ARCH-017"
doc_title: "R10. Secure Development Lifecycle Baseline Research"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# R10. Secure Development Lifecycle Baseline Research

Document ID R10 / Claim ID `[R10-Cxx]` / Verified Date 2026-12-06 / Conventions: `research-conventions.md`

## 1. Scope and Baseline

- Target: Security controls and supporting evidence documentation across the entire development and release lifecycle of a C++20 asynchronous network library (written from scratch without asio, Apache-2.0 WITH LLVM-exception). Downstream consumers include a medical imaging system (PACS).
- Baseline date: 2026-12-06. Editions and enforcement schedules are the values verified on the web as of this date.
- Investigated: Questions 1–10 (compiler/linker hardening, vulnerability classification and coding standards, public memory-safety guidance, supply chain security, vulnerability disclosure/response, threat modeling, medical device requirements, regulatory timelines, FIPS, and security reviews/audits).
- Out of scope: Design decisions (`plan/requirements/` and onward), TLS/protocol-level security (covered by R7 and R8), testing strategy (covered by R9), and local code analysis (this document does not use local repositories as evidence).
- Source inspection method: Original documents (HTML, Markdown, PDF) were downloaded via `curl` and converted to plain text for reading. Text was extracted from PDFs using macOS PDFKit. URLs that could not be opened are omitted from the Sources section. `wiki.sei.cmu.edu` could not be opened directly due to a TLS certificate verification failure, but it was confirmed that the rule list had migrated to `cmu-sei.github.io`, which was opened instead (C20a). `iso.org` was blocked from access, and parts of `learn.microsoft.com` and the OpenRegulatory PDF failed to open due to connection errors (see Section 4).
- The "target" of this document is a software library. The OpenSSF compiler guide and MSVC documentation are written primarily for executables. How they apply to a library is addressed only in Section 3 (Design Implications).

## 2. Facts

### 2.1 Compiler and Linker Hardening Options

**[R10-C01]** [verified] The current edition of the OpenSSF "Compiler Options Hardening Guide for C and C++" carries the header date "2026-08-20" and is published by the Best Practices Working Group. Its target compilers are GCC and Clang/LLVM, and the text states: "In the future, we aim to expand to guide to also cover other compilers, such as Microsoft MSVC." (MSVC is not yet in this guide). The artifacts targeted by this guide are "application binaries (executables)". [S-01]

**[R10-C02]** [verified] The "options to turn on in all cases" in the guide's TL;DR verbatim are: [S-01]
```
-O2 -Wall -Wformat -Wformat=2 -Wconversion -Wimplicit-fallthrough \
-Werror=format-security \
-U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=3 \
-D_GLIBCXX_ASSERTIONS \
-D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_FAST \
-fstrict-flex-arrays=3 \
-fstack-clash-protection -fstack-protector-strong \
-Wl,-z,nodlopen -Wl,-z,noexecstack \
-Wl,-z,relro -Wl,-z,now \
-Wl,--as-needed -Wl,--no-copy-dt-needed-entries
```

**[R10-C03]** [verified] Conditional additional options table from the same TL;DR (summary of source): for GCC, `-Wtrampolines -fzero-init-padding-bits=all`; for GCC when only left-to-right source code exists, `-Wbidi-chars=any`; for executables, `-fPIE -pie`; for shared libraries, `-fPIC -shared`; for x86_64, `-fcf-protection=full -fzero-call-used-regs=used-gpr`; for aarch64, `-mbranch-protection=standard -fzero-call-used-regs=used-gpr`; for production code, `-fno-delete-null-pointer-checks -fno-strict-overflow -fno-strict-aliasing -ftrivial-auto-var-init=zero`; to treat legacy C syntax as errors, `-Werror=implicit -Werror=incompatible-pointer-types -Werror=int-conversion`; for multithreaded C code using GNU libc pthreads, `-fexceptions`; "during development but not when distributing source", `-Werror`. [S-01]

**[R10-C04]** [verified] The guide advises against placing a blanket `-Werror` in distributed source code. The stated reason is: "this use of `-Werror` creates a dependency on specific toolchain vendors and versions", recommending selective `-Werror=<warning-flag>` as an alternative. It also states: "We encourage developers to consider it a bug if the program cannot be compiled with these options." For testing, it recommends passing the test suite on both instrumented test code and production builds. [S-01]

**[R10-C05]** [verified] The guide recommends "explicitly enabling desired compiler flags in your build scripts" rather than relying on toolchain defaults. It notes that upstream GCC and binutils do not enable optimization or hardening options by default. It advises suppressing warning noise from third-party headers via `-isystem` (`SYSTEM` in CMake). [S-01]

**[R10-C06]** [verified] Per-option summary (supported versions are from "Supported since" in Tables 1 and 2 of the guide; performance notes summarize the corresponding option sections). [S-01]

| Option | Purpose (Source Description) | Supported Since (Source Table) | Source Note on Performance Impact |
|--------|------------------------------|--------------------------------|-----------------------------------|
| `-Wall -Wextra` | Warn on constructs frequently associated with defects | GCC 2.95.3 / Clang 4.0.0 | Compile-time checks in Table 1 "do not have an impact on the binary code" |
| `-Wformat -Wformat=2` | Additional warnings for format functions | GCC 2.95.3 / Clang 4.0.0 | Same as above |
| `-Wconversion -Wsign-conversion` | Warn on implicit conversions | GCC 2.95.3 / Clang 4.0.0 | Same as above |
| `-Wimplicit-fallthrough` | Warn on switch fallthrough | GCC 7.0.0 / Clang 4.0.0 | Same as above |
| `-Wtrampolines` | Warn on trampolines requiring an executable stack | GCC 4.3.0 | Same as above |
| `-Wbidi-chars=any` | Warn on Unicode bidirectional control characters | GCC 12.0.0 | Same as above |
| `-Werror=format-security` | Error on non-literal format strings without arguments | GCC 2.95.3 / Clang 4.0.0 | Same as above |
| `-D_FORTIFY_SOURCE=3` | Compile- and runtime buffer overflow checks for glibc functions | GCC 12.0.0 / Clang 9.0.0 (footnote notes some calls may not be fortified when using Clang with glibc) | `=1`, `=2` have "negligible run-time performance impact (~0.1%)"; `=3` has "significantly more calls fortified with a potential to impact performance in some rare cases"; requires `-O1` or higher |
| `-D_GLIBCXX_ASSERTIONS` | libstdc++ precondition checks (bounds, smart pointer null) | libstdc++ 6.0.0 | "intended to be lightweight", though "Slowdowns of up to 6% have been reported" (citing an OPAL project issue); ABI unchanged |
| `-D_LIBCPP_HARDENING_MODE=..._FAST` | libc++ constant-time precondition checks | libc++ 18.1.0 | "can impact performance"; ABI unchanged |
| `-fstrict-flex-arrays=3` | Treat only trailing arrays declared with `[]` as flexible arrays | GCC 13.0.0 / Clang 16.0.0 | "There is normally no significant performance trade-off for this option" |
| `-fstack-clash-protection` | Probe variable-size stack allocations | GCC 8.0.0 / Clang 11.0.0 | Degradation only when large allocations exceed stack guard interval, proportional to size and frequency |
| `-fstack-protector-strong` | Runtime checks for stack buffer overflows | GCC 4.9.0 / Clang 6.0.0 | Overhead depends on number of instrumented functions and call frequency; "good balance" |
| `-fcf-protection=full` (x86_64) | Defend against ROP/JOP using CET (shadow stack, IBT) | GCC 8.0.0 / Clang 7.0.0 | "typically mild due to hardware assistance"; shadow stack requires Linux kernel 6.6+, glibc 2.39+ |
| `-mbranch-protection=standard` (AArch64) | BTI + PAC (`pac-ret`) | GCC 9.0.0 / Clang 8.0.0 | Same as above; PAC requires Armv8.3-A+, BTI requires Armv8.5-A+ |
| `-fzero-call-used-regs=used-gpr` | Zero registers used by a function on return | GCC 11.0.0 / Clang 16.0.0 (explicitly notes Clang 15 has a code generation bug and must not be used) | Cites Linux kernel docs: "less than 1% on most workloads", image size increase under ~1% on x86_64 and ~5% on arm64 |
| `-Wl,-z,nodlopen` | Restrict object from being loaded via `dlopen(3)` | Binutils 2.10.0 | "None" (no runtime performance impact) |
| `-Wl,-z,noexecstack` | Mark stack as non-executable (DEP) | Binutils 2.14.0 | "None" |
| `-Wl,-z,relro -Wl,-z,now` | Mark relocations resolved at load time as read-only | Binutils 2.15.0 | `now` increases startup time as the number of dynamically bound functions grows |
| `-fPIE -pie` / `-fPIC -shared` | Position-independent code | Binutils 2.16.0 / Clang 5.0.0 (PIE); PIC is pre-Binutils 2.6.0 / Clang 5.0.0 | "Negligible" on 64-bit; 5–10% on 32-bit x86 |
| `-fno-delete-null-pointer-checks` | Prevent deletion of null pointer checks | GCC 3.0.0 / Clang 7.0.0 | "no significant performance implications" |
| `-fno-strict-overflow` | Define signed integer and pointer overflow behavior | GCC 4.2.0 | Reduces optimization freedom (e.g., cannot constant-fold `i + 10 > i`); `-ftrapv` has the largest impact |
| `-fno-strict-aliasing` | Disable strict aliasing assumptions | GCC 2.95.3 / Clang 2.9.0 (section table in the same guide writes Clang 18.0.0: internal inconsistency) | No performance paragraph in the section; "It's used by the Linux kernel." |
| `-ftrivial-auto-var-init=zero` | Initialize automatic variables | GCC 12.0.0 / Clang 8.0.0 | Initialization cost proportional to size and frequency of allocations |
| `-fhardened` / `-Whardened` | Predefined GCC bundle of hardening options | GCC 14.0.0 | Bundle contents may change across major versions; inspect via `--help=hardened` |
| `-Wl,--as-needed -Wl,--no-copy-dt-needed-entries` | Omit unnecessary library links | Binutils 2.20.0 | States it can improve startup time; conflicts if a library is linked solely for static initialization |
| `-fzero-init-padding-bits=all` | Zero-initialize padding bits | GCC 15.0.0 | No performance note |

**[R10-C07]** [verified] According to the guide, `_FORTIFY_SOURCE` is incompatible with sanitizers such as AddressSanitizer, so "we do not recommend enabling `_FORTIFY_SOURCE` for instrumented test builds where sanitizers are used". `-fsanitize=thread` cannot be used simultaneously with ASan or LSan, and TSan-instrumented code from GCC and Clang cannot be mixed. UBSan has minimal production runtime options (Clang `-fsanitize-minimal-runtime`, GCC `-fsanitize-trap=undefined`). [S-01]

**[R10-C08]** [verified] The guide notes that libstdc++'s `_GLIBCXX_DEBUG` alters the ABI ("altering the size and behavior of standard class templates such as `std::vector`"). By contrast, `_GLIBCXX_ASSERTIONS` and `_LIBCPP_HARDENING_MODE` do not affect the ABI. For test builds (non-production), `_GLIBCXX_DEBUG` and `_LIBCPP_HARDENING_MODE_DEBUG` are recommended. [S-01]

**[R10-C09]** [verified] Official libc++ hardening documentation defines modes: `none`, `fast`, `extensive`, `debug`. `fast` comprises "security-critical checks that can be done with relatively little overhead in constant time and are intended to be used in production. We recommend most projects adopt this."; `extensive` is a superset of `fast` and "impacts performance more than fast mode: we recommend benchmarking"; `debug` is "not intended to be used in production". "Enabling hardening has no impact on the ABI." In production modes (`fast`, `extensive`), failed checks trap immediately. The set of check categories enabled in each mode is "subject to change". [S-08]

**[R10-C10]** [verified] libstdc++ manual: `_GLIBCXX_ASSERTIONS` is "Defined by default when compiling with no optimization, undefined by default when compiling with optimization.", and `_GLIBCXX_NO_ASSERTIONS` prevents implicit definition. Defining `_GLIBCXX_DEBUG` automatically defines `_GLIBCXX_ASSERTIONS` as well. [S-09]

**[R10-C11]** [verified] MSVC `/GS`: enabled by default ("/GS is on by default"). Protects return addresses, exception handler addresses, and vulnerable parameters with a security cookie. Custom entry points must call `__security_init_cookie` explicitly. [S-02]

**[R10-C12]** [verified] MSVC `/guard:cf`: "By default, /guard:cf is off and must be explicitly enabled." It must be specified to both compiler and linker (`/GUARD:CF`), requires `/DYNAMICBASE`, and is incompatible with `/ZI` and `/clr`. Code compiled without the option can still be linked, though that code remains unprotected. Cost: "There's a small runtime cost for CFG checks". [S-03]

**[R10-C13]** [verified] MSVC `/sdl`: off by default. It is a superset of `/GS` and overrides `/GS-`. It promotes warnings C4146, C4308, C4532, C4533, C4700, C4703, C4789, C4995, and C4996 to errors, and enables strict `/GS` checks, limited pointer invalidation after deletion, and `nullptr` initialization of class member pointers. The page's last updated date is 2021-08-03. [S-04]

**[R10-C14]** [verified] MSVC `/Qspectre`: off by default. Inserts mitigation instructions for Spectre variant 1 (CVE-2017-5753). The documentation notes "there's no guarantee that all possible instances of variant 1 are instrumented" and describes performance impact as "appeared to be negligible in several sizable code bases. However, there are no guarantees". Recommended for code handling data crossing trust boundaries (examples in text: RPC, parsing untrusted input), and requires installing Spectre-mitigated CRT libraries separately. [S-05]

**[R10-C15]** [verified] MSVC linker `/DYNAMICBASE` is on by default (ASLR). `/CETCOMPAT` marks compatibility with CET Shadow Stack and applies only to x64. [S-06][S-07]

**[R10-C71]** [verified] Statements in the OpenSSF guide requiring linker options on libraries: (a) RELRO section: "To benefit from partial and full RELRO both the application executable and any libraries that are linked to the application must be built with the appropriate compiler options. If `ld.so` loads any non-RELRO libraries, RELRO will be disabled for that application." The same section notes that partial RELRO (`-Wl,-z,relro`) alone is insufficient to mitigate GOT overwrites and full RELRO (`-Wl,-z,relro -Wl,-z,now`) is needed. (b) `nodlopen` section: "The `nodlopen` option passed to the linker when building shared objects will mark the resulting object as not available to `dlopen(3)` calls."; however, it cannot be used for applications that rely on `dlopen(3)`. (c) The TL;DR table distinguishes `-fPIC -shared` for shared libraries and `-fPIE -pie` for executables. (d) The `noexecstack` section states that without a non-executable stack marker (`PT_GNU_STACK`), "the kernel or the dynamic linker needs to assume the binary might need executable stack". (e) Neither "static librar" nor "header-only" appears anywhere in the guide text; i.e., the guide does not separately cover static-library or header-only distribution forms. [S-01]

### 2.2 Vulnerability Classifications and Coding Standards

**[R10-C16]** [verified] The latest edition of the CWE Top 25 is "2025 CWE Top 25", with page update date 2025-12-15. Its rankings (in page order) are: [S-10]

| Rank | CWE | Name |
|------|-----|------|
| 1 | 79 | Cross-site Scripting |
| 2 | 89 | SQL Injection |
| 3 | 352 | CSRF |
| 4 | 862 | Missing Authorization |
| 5 | 787 | Out-of-bounds Write |
| 6 | 22 | Path Traversal |
| 7 | 416 | Use After Free |
| 8 | 125 | Out-of-bounds Read |
| 9 | 78 | OS Command Injection |
| 10 | 94 | Code Injection |
| 11 | 120 | Buffer Copy without Checking Size of Input ('Classic Buffer Overflow') |
| 12 | 434 | Unrestricted Upload of File with Dangerous Type |
| 13 | 476 | NULL Pointer Dereference |
| 14 | 121 | Stack-based Buffer Overflow |
| 15 | 502 | Deserialization of Untrusted Data |
| 16 | 122 | Heap-based Buffer Overflow |
| 17 | 863 | Incorrect Authorization |
| 18 | 20 | Improper Input Validation |
| 19 | 284 | Improper Access Control |
| 20 | 200 | Exposure of Sensitive Information to an Unauthorized Actor |
| 21 | 306 | Missing Authentication for Critical Function |
| 22 | 918 | SSRF |
| 23 | 77 | Command Injection |
| 24 | 639 | Authorization Bypass Through User-Controlled Key |
| 25 | 770 | Allocation of Resources Without Limits or Throttling |

**[R10-C17]** [verified] The header of the inspected edition of the C++ Core Guidelines (edited by Stroustrup and Sutter) bears the date "Jun 14, 2026" and build marker "Generated 2026-11-02", and notes "this would have been release 0.8" (a living document). [S-11]

**[R10-C18]** [verified] The Profiles (`Pro`) section of the Core Guidelines defines a profile as "a set of deterministic and portably enforceable subset of rules (i.e., restrictions) that are designed to achieve a specific guarantee". "Deterministic" means decidable via local analysis alone, and "portably enforceable" means different tools produce the same answer. Three profiles are currently defined: `Pro.type` (type safety), `Pro.bounds` (bounds safety), and `Pro.lifetime` (lifetime safety), with the note: "Enabling a profile is implementation defined; typically, it is set in the analysis tool used." Suppressions use annotations like `[[suppress("bounds")]]`, and the text states "suppression should be very rare". Additional candidates such as arithmetic narrowing and selected UB are listed under "In the future". [S-11]

**[R10-C19]** [verified] Verbatim rule titles from the Concurrency (`CP`) section of the Core Guidelines: CP.1 "Assume that your code will run as part of a multi-threaded program"; CP.2 "Avoid data races"; CP.3 "Minimize explicit sharing of writable data"; CP.8 "Don't try to use volatile for synchronization"; CP.9 "Whenever feasible use tools to validate your concurrent code"; CP.20 "Use RAII, never plain lock()/unlock()"; CP.21 "Use std::lock() or std::scoped_lock to acquire multiple mutexes"; CP.22 "Never call unknown code while holding a lock (e.g., a callback)"; CP.26 "Don't detach() a thread"; CP.31 "Pass small amounts of data between threads by value, rather than by reference or pointer"; CP.32 "To share ownership between unrelated threads use shared_ptr"; CP.42 "Don't wait without a condition"; CP.43 "Minimize time spent in a critical section"; CP.50 "Define a mutex together with the data it guards. Use synchronized_value<T> where possible"; CP.51 "Do not use capturing lambdas that are coroutines"; CP.52 "Do not hold locks or other synchronization primitives across suspension points"; CP.100 "Don't use lock-free programming unless you absolutely have to"; CP.110 "Do not write your own double-checked locking for initialization". The body of CP.9 states "tooling is an important strategy to mitigate those risks". The body of CP.51 notes that capturing coroutine lambdas cause "accessing freed memory after the first suspension point, even for refcounted smart pointers", and CP.52 notes that holding a lock across `co_await` risks deadlock and causes undefined behavior if resumed on another thread. [S-11]

**[R10-C20]** [verified] Verbatim rule titles from the Resource Management (`R`) section of the Core Guidelines: R.1 "Manage resources automatically using resource handles and RAII (Resource Acquisition Is Initialization)"; R.3 "A raw pointer (a T*) is non-owning"; R.5 "Prefer scoped objects, don't heap-allocate unnecessarily"; R.10 "Avoid malloc() and free()"; R.11 "Avoid calling new and delete explicitly"; R.12 "Immediately give the result of an explicit resource allocation to a manager object"; R.20 "Use unique_ptr or shared_ptr to represent ownership"; R.21 "Prefer unique_ptr over shared_ptr unless you need to share ownership"; R.24 "Use std::weak_ptr to break cycles of shared_ptrs"; R.37 "Do not pass a pointer or reference obtained from an aliased smart pointer". [S-11]

**[R10-C20a]** [verified] The rule list for the SEI CERT C++ Coding Standard moved from `wiki.sei.cmu.edu` to `https://cmu-sei.github.io/secure-coding-standards/sei-cert-cpp-coding-standard/`, whose header states it is a "work in progress" and that "many pages are incomplete or contain errors". The book edition is "The CERT C++ Coding Standard, 2016 Edition", with no target C++ standard version or last-modified date shown. Verbatim rule titles for concurrency, memory, integers, and containers: CON50-CPP "Do not destroy a mutex while it is locked", CON51-CPP "Ensure actively held locks are released on exceptional conditions", CON52-CPP "Prevent data races when accessing bit-fields from multiple threads", CON53-CPP "Avoid deadlock by locking in a predefined order", CON54-CPP "Wrap functions that can spuriously wake up in a loop", CON55-CPP "Preserve thread safety and liveness when using condition variables", CON56-CPP "Do not speculatively lock a non-recursive mutex that is already owned by the calling thread"; MEM50-CPP "Do not access freed memory", MEM51-CPP "Properly deallocate dynamically allocated resources", MEM52-CPP "Detect and handle memory allocation errors", MEM53-CPP "Explicitly construct and destruct objects when manually managing object lifetime", MEM54-CPP "Provide placement new with properly aligned pointers to sufficient storage capacity", MEM55-CPP "Honor replacement dynamic storage management requirements", MEM56-CPP "Do not store an already-owned pointer value in an unrelated smart pointer", MEM57-CPP "Avoid using default operator new for over-aligned types"; INT50-CPP "Do not cast to an out-of-range enumeration value" (the sole rule in the INT category); CTR50-CPP "Guarantee that container indices and iterators are within the valid range", CTR51-CPP "Use valid references, pointers, and iterators to reference elements of a container", CTR52-CPP "Guarantee that library functions do not overflow", CTR53-CPP "Use valid iterator ranges", CTR54-CPP "Do not subtract iterators that do not refer to the same container", CTR55-CPP "Do not use an additive operator on an iterator if the result would overflow"; EXP53-CPP "Do not read uninitialized memory", EXP54-CPP "Do not access an object outside of its lifetime", EXP61-CPP "A lambda object must not outlive any of its reference captured objects"; ERR51-CPP "Handle all exceptions", ERR57-CPP "Do not leak resources when handling exceptions", ERR59-CPP "Do not throw an exception across execution boundaries", ERR62-CPP "Detect errors when converting a string to a number". Risk levels (L1–L3) were not read from this index page. [S-56]

### 2.3 Public Guidance on Memory Safety

**[R10-C21]** [verified] "The Case for Memory Safe Roadmaps" (published 2023-12; jointly by CISA, NSA, FBI, Australia ASD ACSC, Canadian Cyber Centre, UK NCSC-UK, New Zealand NCSC-NZ, and CERT NZ) recommends including the following elements in a roadmap: (1) phased milestones with dates and deliverables (MSL evaluation, piloting, threat modeling, refactoring), (2) a date after which only MSLs are used in new systems, (3) developer training and integration plans, (4) "External dependency plan. The roadmap should document the plan to handle dependencies on libraries written in C and C++.", and (5) transparency plans (e.g., quarterly/semi-annual updates). The table of contents lists mitigations including Safer Language Subsets, Non-Executable Memory, Control Flow Integrity, ASLR, Other Compiler Mitigations, Sandboxing, and Hardening Memory Allocators. [S-12]

**[R10-C22]** [verified] CISA's "Product Security Bad Practices" v2.0 (revised 2025-01-17; v1.0 in 2024-10) classifies as "dangerous" under its memory safety item both (a) developing new product lines for critical infrastructure in a memory-unsafe language such as C or C++ when safe alternatives exist, and (b) lacking a published memory safety roadmap for existing products. The two statements are distinct: item 1 verbatim reads "development of new product lines ... in a memory-unsafe language (e.g., C or C++) where readily available alternative memory-safe languages could be used is dangerous" (conditioned on "in service of critical infrastructure or NCFs" and safe alternatives being "readily available"), and the subsequent sentence for existing products reads "For existing products written in memory-unsafe languages, not having a published memory safety roadmap is dangerous". The recommended action verbatim is "Software manufacturers should develop new product lines in memory safe languages. For existing products, software manufacturers should publish a memory safety roadmap by the end of 2025", meaning the roadmap applies to existing products. The roadmap should prioritize "priority code components" (examples in text: "network-facing code or code that handles sensitive functions like cryptographic operations"). The document states it is "voluntary guidance" and "The guidance contained in this document is non-binding", issued by CISA and the FBI ("the authoring organizations"). [S-14]

**[R10-C23]** [verified] The joint CISA/NSA guidance "Memory Safe Languages: Reducing Vulnerabilities in Modern Software Development" was published on 2025-06-24; the CISA landing page summary states it covers barriers to MSL adoption, practical solutions, and "language-level protections, library support, robust tooling, and developer training". The full PDF was not opened. [S-13]

**[R10-C24]** [verified] Current status in the C++ ecosystem. (a) [secondary] Herb Sutter's (WG21 committee member) February 2025 personal trip report (marked `[secondary]` per conventions since blogs are secondary sources; not verified against primary WG21 minutes): "P3471 Standard Library Hardening (which is also the first use of contracts) was adopted for C++26"; in the same report, the profiles paper generated substantial discussion in EWG, and EWG recommended "a white paper to systematically address undefined behavior". [S-51] (b) Paper P3471R4 defines hardening as "Hardening allows turning some instances of undefined behavior in the standard library into a contract violation." and states its top priority is making existing code safer with minimal effort. [S-52] (c) Official libc++ documentation recommends `fast` mode for most projects (C09). [S-08]

**[R10-C25]** [secondary] C++26 was officially finalized by WG21 on 2026-03-28, and the headline feature list includes "Standard library hardening (P3471)", contracts (P2900), and `std::execution` (P2300). Profiles are not on this list. Based on a personal trip report from the March 2026 Croydon meeting (mp-units blog). Subsequent schedules for profiles were not confirmed in the inspected sources. [S-53]

### 2.4 Supply Chain Security

**[R10-C26]** [verified] The current version of the SLSA specification is v1.2 ("This is Version 1.2 of the SLSA specification"). Version 1.2 reintroduces source-code coverage via the Source Track ("In 1.2 the Source Track reintroduces coverage of source code"). Earlier versions used a single track (SLSA 1–4) and narrowed to the Build track in 1.0. [S-15][S-16]

**[R10-C27]** [verified] SLSA v1.2 Build track levels (summary of source). [S-16][S-17]

| Level | Name | Producer Requirements | Build Platform Requirements | Scope of Protection (Source Description) |
|-------|------|-----------------------|-----------------------------|------------------------------------------|
| L0 | No guarantees | None | None | - |
| L1 | Provenance exists | Consistent build process, build on an L1-compliant platform, distribute provenance | Automatically generate provenance (builder, build process, top-level inputs) | Mistake prevention; "trivial to bypass or forge" |
| L2 | Hosted build platform | Build on a hosted platform | Generate and sign provenance directly | "Forging the provenance or evading verification requires an explicit 'attack'"; consumers verify provenance authenticity |
| L3 | Hardened builds | Build on an L3-compliant hosted platform | Isolate builds from affecting each other (even within the same project); isolate provenance signing secrets from user-defined build steps | "beyond the capabilities of most adversaries"; intended for "Most software releases" |

**[R10-C28]** [verified] SLSA marks SLSA Provenance as the "RECOMMENDED" provenance format and states that producers "MUST distribute provenance" to consumers. It explicitly clarifies that L3's Isolated requirement does not prohibit build steps from calling external services. [S-17]

**[R10-C29]** [verified] The 20 OpenSSF Scorecard checks and their risk levels (verbatim): Binary-Artifacts (High), Branch-Protection (High), CI-Tests (Low), CII-Best-Practices (Low), Code-Review (High), Contributors (Low), Dangerous-Workflow (Critical), Dependency-Update-Tool (High), Fuzzing (Medium), License (Low), Maintained (High), Packaging (Medium), Pinned-Dependencies (Medium), SAST (Medium), SBOM (Medium), Security-Policy (Medium), Signed-Releases (High), Token-Permissions (High), Vulnerabilities (High), Webhooks (Critical). The document states it is "continually changing". [S-18]

**[R10-C30]** [verified] Scorecard check details: `Signed-Releases` searches the assets of the last 5 releases for `*.minisig`, `*.asc`, `*.sig`, `*.sign`, `*.sigstore`, `*.sigstore.json`, and `*.intoto.jsonl`, awarding 8 points if all releases have signatures and the maximum 10 points if all release assets include an SLSA provenance file (`*.intoto.jsonl`). It states: "It ignores the source code-only releases that are created automatically by GitHub.", so signature and provenance files must be uploaded as explicit release assets to be detected ("The check does not verify the signatures."). `Token-Permissions` awards top score when top-level workflow YAML `permissions` are read-only. `Pinned-Dependencies` requires hash-pinned dependencies and inspects Dockerfiles, shell scripts, and GitHub workflows. `Dangerous-Workflow` checks combinations of `pull_request_target`/`workflow_run` with PR checkouts and script injection patterns. `Vulnerabilities` checks open vulnerabilities via the OSV service. `SBOM` checks for an SBOM in source or release artifacts. `Fuzzing` checks OSS-Fuzz registration, ClusterFuzzLite deployment, and language-specific fuzzing functions, noting "A project that fulfills this criterion with other tools may still receive a low score on this test." None of the listed language-specific detectors target C/C++. [S-18]

**[R10-C31]** [verified] OpenSSF Best Practices Badge: `criteria.md` in the repository states that the criteria moved to the website (`bestpractices.dev`) and preserves the older text. Security-related MUST criteria in that text (with identifiers): `sites_https`; `vulnerability_report_process` (public reporting process, URL required); `vulnerability_report_private`; `vulnerability_report_response` (initial response within 14 days for reports over the past 6 months); `warnings` (compiler warning flags, "safe" language mode, or linter); `warnings_fixed`; `know_secure_design`; `know_common_errors`; `crypto_published`; `crypto_keylength`; `crypto_working`; `crypto_random`; `delivery_unsigned`; `vulnerabilities_fixed_60_days` ("no unpatched vulnerabilities of medium or higher severity that have been publicly known for more than 60 days"); `no_leaked_credentials`; `static_analysis` (at least one static analysis tool beyond compiler warnings when FLOSS tools exist for the language); `static_analysis_fixed`; `release_notes_vulns` (identify fixed vulnerabilities with assigned CVEs in release notes). SUGGESTED items include `dynamic_analysis`, dynamic tooling paired with memory-safety detectors for memory-unsafe languages, `dynamic_analysis_enable_assertions`, and `static_analysis_often`. [S-19]

**[R10-C32]** [verified] The current edition of the OpenSSF OSPS Baseline (Open Source Project Security Baseline) is v2026.08.28, and states: "Only the version labeled as 'current' should be used for new compliance efforts". The checklist totals 64 controls (Level 1: 24, Level 2: 19, Level 3: 21), all MUST. Controls directly relevant to repository operations with IDs and levels: AC-01.01 MFA (L1), AC-03.01 prevent direct commits to default branch (L1), BR-01.01/01.03 CI handling of untrusted inputs/code (L1), BR-07.01 prevent secret storage (L1), VM-02.01 security contact (L1), QA-05.01/05.02 prohibit generated executables / unreviewable binaries (L1), AC-04.01 minimize default CI permissions (L2), BR-04.01 feature and security changelog in releases (L2), BR-05.01 standard dependency tooling (L2), BR-06.01 signed releases or signed hash manifest (L2), QA-06.01 automated CI testing (L2), SA-01.01 design documentation (L2), SA-02.01 external interface descriptions (L2), SA-03.01 security assessment (L2), VM-01.01 CVD policy with response SLA (L2), VM-03.01 private vulnerability reporting channel (L2), VM-04.01 vulnerability disclosure (L2), AC-04.02 per-job least privilege (L3), DO-03.01/03.02 release integrity and identity verification instructions (L3), DO-04.01/05.01 support scope/duration and end-of-security-updates notice (L3), QA-02.02 SBOM for compiled release assets (L3), QA-07.01 at least one non-author approval (L3), SA-03.02 threat modeling and attack surface analysis (L3), VM-04.02 VEX for non-impacting vulnerabilities (L3), VM-05.01–05.03 SCA thresholds, pre-release resolution, and automated blocking (L3), VM-06.01/06.02 SAST thresholds and automated blocking (L3). Additionally, AC-02.01 least-privilege default for collaborators (L1), GV-03.01 contribution process description (L1), QA-02.01 direct language dependency list (L1), DO-06.01 documentation of dependency selection/tracking (L2), GV-03.02 contributor guide (L2), LE-01.01 verification of contributor legal rights (L2), and BR-07.02 secrets management policy (L3) are in the checklist. [S-20]

**[R10-C33]** [verified] The joint CISA et al. "2026 Minimum Elements for a SBOM" was published on 2026-07-29 (document history v2.1; v2.0 draft was 2025-08-22) and "updates and replaces" the 2021 NTIA Minimum Elements. Co-authoring agencies include KISA, BSI, ANSSI, NCSC-NL, and others. New elements: SBOM Author Signature, SBOM Data Format Name, SBOM Data Format Version, SBOM Generation Context, SBOM Tool Name, SBOM Tool Version, SBOM Version, Component Hash Value, Component Hash Algorithm, Component License. Substantially modified: SBOM Author, Component Identifiers, Component Producer, Component Version, Accommodation of Updates to SBOM Data, Coverage, Explicitly Identifying Unknown Information, Machine-Processable Data. Minor updates: SBOM Timestamp, Component Name, Component Dependency Relationship, Distribution and Delivery, Frequency. The Access Controls element was removed and absorbed into Distribution and Delivery. The document cites SPDX and CycloneDX as widely used formats, and notes that software such as AI and SaaS may require additional elements. [S-21]

**[R10-C34]** [verified] Current editions of SBOM formats: the SPDX specifications page lists "Current Version" as 3.0 and cites SPDX as "ISO/IEC 5962:2021", listing prior editions 2.3, 2.2, and 2.1. The CycloneDX specification overview lists the current edition as 1.7 (released 2025-10-21), standard ECMA-424 (published 2025-12-10), developed by the OWASP Foundation and Ecma TC54. [S-22][S-23]

**[R10-C35]** [verified] Sigstore overview: Cosign performs signing, the Fulcio CA binds identities, and the Rekor transparency log records entries, enabling "keyless" or ephemeral-key signing that eliminates long-lived key pairs. Verification checks the signature, the identity in the certificate, the Sigstore trust root, and the log inclusion proof. [S-24]

**[R10-C36]** [verified] OSV-Scanner's C/C++ support assumes no central package manager and relies on "commit-level data" to detect vendored/submodule dependencies; the documentation warns that while OSV's commit-level data covers the "majority", some vulnerabilities may be missed. `conan.lock` is also on the supported list. A known issue regarding SPDX output (`--format=spdx` on `osv-scanner.json` format) is also documented. [S-25]

**[R10-C37]** [verified] GitHub Actions security hardening (secure use reference): (a) setting default `GITHUB_TOKEN` permissions to `contents: read` is "good security practice"; (b) "Pin actions to a full-length commit SHA", because an attacker would have to generate a SHA-1 collision, and verify the SHA belongs to the upstream repo rather than a fork; (c) forbid combining `pull_request_target`/`workflow_run` with untrusted PR checkouts; (d) script injection mitigations; (e) keep action references up to date via Dependabot version updates; (f) use the Scorecard action; (g) "self-hosted runners should almost never be used for public repositories". [S-26]

### 2.5 Vulnerability Response Procedures

**[R10-C38]** [verified] Structure of the OpenSSF "Guide to implementing a coordinated vulnerability disclosure process for open source projects" (`maintainer-guide`): security policy (contact method, option to keep reports private, setting reporter expectations), forming a Vulnerability Management Team (VMT), intake channels (GitHub private vulnerability reporting if on GitHub, otherwise email), private patch development, obtaining a CNA contact, optional embargo list, communication templates, and response workflow/runbook (acknowledgment, triage/assessment, embargo period negotiation, patching, CVE assignment, disclosure date selection, embargo notification, release and disclosure). [S-30]

**[R10-C39]** [verified] Timelines noted in the same guide: acknowledgment "say within 1-2 days"; the `distros` mailing list prefers embargoes under 7 days with an absolute maximum of 14 days; CERT/CC discloses 45 days after report; the CERT guide is cited for 24–48 hours acknowledgment and 45–90 days as a normal disclosure range; "90 days is the longest embargo period entertained by various groups as a default". Regarding embargo lists, it notes: "Unless your project has a significant vendor ecosystem, embargoed notification is probably not necessary." It recommends disclosing Monday through Wednesday and avoiding Friday through Sunday. [S-30]

**[R10-C40]** [verified] GitHub private vulnerability reporting: enabled in Repository Settings > Advanced Security (permissions: repository owner, organization owner, security manager, admin); researchers submit privately via "Report a vulnerability" on the Advisories page. The default form requires summary, details, proof of concept (PoC), and impact, and can be customized via `.github/VULNERABILITY_REPORT.yml`. Submissions are also possible via REST API. [S-27]

**[R10-C41]** [verified] GitHub repository security advisories: private discussion in a draft advisory, collaborative fixes in a temporary private fork, and publication after the fix. GitHub is a CVE Numbering Authority (CNA) and "usually reviews ... within 72 hours" for CVE requests. GitHub cannot assign CVEs for projects covered by another CNA's scope. Published advisories enter the GitHub Advisory Database and can trigger Dependabot alerts (up to 72 hours). Including the patched version before publishing is recommended. Publishing an advisory posts the CVE to the MITRE database. [S-28]

**[R10-C42]** [verified] `SECURITY.md`: GitHub documentation instructs creating `SECURITY.md` via the repository Security tab's "Security policy" to provide "information about supported versions of your project and how to report a vulnerability". [S-29]

### 2.6 Threat Modeling

**[R10-C43]** [verified] OWASP Threat Modeling Cheat Sheet: four questions from the Threat Modeling Manifesto ("What are we working on? / What can go wrong? / What are we going to do about it? / Did we do a good enough job?"); system modeling uses Data Flow Diagrams (DFDs), which must provide "a clear view of trust boundaries, data flows, data stores, processes, and the external entities"; STRIDE is "a mature and popular threat modeling technique" using six categories (Spoofing–authentication, Tampering–integrity, Repudiation–non-repudiation/accountability, Information Disclosure–confidentiality, Denial of Service–availability, Elevation of Privilege–authorization). The cheat sheet recommends STRIDE as a starting point for technical design and notes it can be combined with other techniques. [S-31]

**[R10-C44]** [verified] Microsoft's threat categories documentation defines the same six categories (Spoofing, Tampering, Repudiation, Information Disclosure, Denial of Service, Elevation of Privilege). [S-32]

**[R10-C45]** [verified] Public example applied to a library: Trail of Bits' "cURL Threat Model" (2022-12-13 edition), commissioned by OpenSSF and OSTIF, was conducted from 2022-09-06 to 10-07 by two consultants analyzing cURL and libcurl as a "component-focused threat model". Artifacts include High-Level Data Flow, Binary Data Flow, Components, and Trust Zones, evaluated across 10 control categories: Access Controls, Audit and Accountability, Awareness and Training, Configuration Management, Cryptography, Denial of Service, Identification and Authentication, Risk Assessment, System and Communications Protection, and System and Information Integrity. Findings totaled 7 items (1 High, 3 Medium, 3 Informational). The report states it was "time-boxed" and "should not be considered to be a comprehensive list". Whether STRIDE was used could not be confirmed from the document (the string "STRIDE" does not appear in the text). [S-33]

**[R10-C46]** [verified] The OSPS Baseline requires projects "When the project has made a release" to perform a security assessment (SA-03.01, L2) and, at L3, "threat modeling and attack surface analysis" (SA-03.02). Update frequency (e.g., per release) is not specified in the text (C32). [S-20]

### 2.7 Medical Device Software Requirements

**[R10-C47]** [verified] The current edition of FDA guidance "Cybersecurity in Medical Devices: Quality Management System Considerations and Content of Premarket Submissions" was issued on 2026-02-03 (FDA page "Content current as of 02/03/2026", docket FDA-2021-D-1158), superseding the 2025-06-27 "Quality System Considerations..." edition. It is non-binding guidance addressing FD&C Act Section 524B. It presents the Secure Product Development Framework (SPDF) as one way to satisfy QMSR for cybersecurity risk management. [S-34]

**[R10-C48]** [verified] FDA threat modeling expectations: the threat model must identify system risks and mitigations, state environmental assumptions (verbatim example: "hospital networks are inherently hostile, therefore manufacturers are recommended to assume that an adversary controls the network with the ability to alter, drop, and replay packets"), and cover risks across supply chain, manufacturing, deployment, interoperability, maintenance, and decommissioning. Submissions should justify the methodology chosen, and a footnote references the MDIC/MITRE "Playbook for Threat Modeling Medical Devices". Traceability is recommended among the threat model, risk assessment, SBOM, component support information, and vulnerability assessments. [S-34]

**[R10-C49]** [verified] FDA third-party software component expectations: evaluate and document cybersecurity risks for all components (proprietary, third-party, and open-source). The SBOM must be machine-readable and align with the minimum elements ("baseline attributes") from the "October 2021 National Telecommunications and Information Administration (NTIA) Multistakeholder Process on Software Component Transparency document 'Framing Software Component Transparency: Establishing a Common Software Bill of Materials (SBOM)'", and additionally include for each component: (1) "level of support provided through monitoring and maintenance from the software component manufacturer (e.g., the software is actively maintained, no longer maintained, abandoned)" and (2) end-of-support date. Submissions must include risk assessments and controls for every known vulnerability (including CISA KEV), plus plans to update or replace third-party components when support ends. Note that the document cited by FDA is the October 2021 "Framing" document, which is distinct from the NTIA "Minimum Elements" (history v1.0 2021-07-12) superseded by CISA's 2026 document in C33. It was verified in the opened PDF that the FDA guidance does not mention CISA's 2026 minimum elements (FDA guidance was published 2026-02-03, CISA's document 2026-07-29). [S-34]

**[R10-C50]** [verified] Statutory obligations in the FDA guidance: the guidance notes that Section 524B(b)(1) requires manufacturers of a "cyber device" to have a plan to monitor, identify, and address vulnerabilities and exploits including "coordinated vulnerability disclosure", and Section 524B(b)(3) requires providing an SBOM including "commercial, open-source, and off-the-shelf software components". For unresolved anomalies, it recommends a security impact assessment including "Common Weakness Enumeration (CWE) categories". Section 524B also applies to modifications of cyber devices. [S-34]

**[R10-C51]** [verified] The FDA guidance treats source code retention as a manufacturer configuration management responsibility (escrow or backup), and where source code for third-party software cannot be obtained, requires submitting "plans for how third-party software components could be updated or replaced if support ends". Labeling must provide users with known vulnerabilities, configuration specifications, and related details. [S-34]

**[R10-C52]** [verified] The currently valid edition of IEC 62304 is IEC 62304:2006+AMD1:2015 (Edition 1.1), and the IEC webstore lists its stability date as 2028. The abstract states: "Defines the life cycle requirements for medical device software ... common framework for medical device software life cycle processes". The body text (including SOUP clauses) is paywalled and could not be opened. [S-35]

**[R10-C53]** [verified] IEC SC 62A's "Design Specification for the second edition of IEC 62304" was produced by the drafting team between 2022-05 and 2023-04 for the 2nd edition, proposing to broaden scope to "health software" and simplify software safety classification into two levels. Under architectural design items, it states: "cybersecurity requirements that should be addressed outside of IEC 62304 (IEC 62304 should reference cyber security standards)". Whether and when Edition 2 was published could not be verified from the inspected sources. [S-55]

**[R10-C54]** [verified] IEC 81001-5-1:2021 (published 2021-12-16, Edition 1.0, stability date 2028) states in its abstract: "defines the LIFE CYCLE requirements for development and maintenance of HEALTH SOFTWARE needed to support conformance to IEC 62443-4-1". The webstore copy is "CORRECTED VERSION 2025-12" and incorporates Interpretation Sheet 1 (2025-12). The clause-by-clause list of activities is behind a paywall and could not be opened. [S-36]

**[R10-C55]** [secondary] SOUP (Software of Unknown Provenance) management: MedDeviceGuide's commentary lists the following: include all SOUP items and configuration/change management in the software development plan; record each SOUP's title, manufacturer, and exact version ("not 'latest'"); define functional and performance requirements for SOUP; evaluate known anomalies (bugs, vulnerabilities) against the device's intended use and document CVE review outcomes; identify and control hazardous situations arising from SOUP failures; monitor new anomalies and vulnerabilities post-market; perform regression verification and retain change histories on version updates. The same article recommends maintaining an SBOM and pinning exact versions. The clause number mappings (5.3.3, 5.3.4, 7.1.2, 7.1.3, 8.1.2) are as stated by the commentary and were not verified against the standard text itself. [S-37]

### 2.8 Regulatory Timelines

**[R10-C56]** [verified] EU Cyber Resilience Act (Regulation (EU) 2024/2847): entered into force 2024-12-10; main obligations apply from 2027-12-11; reporting obligations apply from 2026-09-11 (European Commission page, last updated 2026-11-23). The Commission notes it issued practical guidance for manufacturers and developers on 2026-07-27. Thus, as of 2026-12-06, reporting obligations are already in effect while main obligations are not yet in effect. [S-38]

**[R10-C57]** [verified] Article 2(2) of the CRA provides that the CRA does not apply to products covered by Regulation (EU) 2017/745 (medical devices) or Regulation (EU) 2017/746 (in vitro diagnostic medical devices). The recitals explain that those two regulations already address cybersecurity risks and follow "particular approaches". [S-40]

**[R10-C58]** [verified] Treatment of open source under the CRA: according to the Commission page, only FOSS supplied on the market in the course of a commercial activity falls within CRA scope; providing FOSS that is not monetized by a manufacturer is not considered a commercial activity, and individual developers contributing source code to FOSS for which they are not responsible are not covered. A new category, "open-source software steward", is defined in Article 3 as "a legal person, other than a manufacturer, that has the purpose or objective of systematically providing support on a sustained basis for the development of specific products with digital elements, qualifying as free and open-source software and intended for commercial activities, and that ensures the viability of those products". Under Article 24, stewards must put in place and document in a verifiable manner a cybersecurity policy (fostering secure development and vulnerability handling, and facilitating voluntary vulnerability reporting by developers), cooperate with market surveillance authorities, and are subject to Article 14 reporting obligations insofar as they are involved in development. The Commission page states that stewards are not subject to administrative fines under Article 64(10). [S-39][S-40]

**[R10-C59]** [verified] Manufacturer obligations in the CRA related to components: Article 13(5) requires due diligence when integrating third-party components ("including when integrating components of free and open-source software that have not been made available on the market in the course of a commercial activity"); Article 13(6) requires reporting any identified vulnerability in a component to its manufacturer or maintainer and sharing fix code or documentation "where appropriate in a machine-readable format"; Article 13(8) sets the support period to "at least five years" (or the expected use period if shorter than five years). Article 14 requires for actively exploited vulnerabilities an early warning within 24 hours of awareness, a vulnerability notification within 72 hours, and a final report within 14 days after a corrective or mitigating measure is available. Article 25 empowers delegated acts to establish voluntary security attestation programs for FOSS. [S-40]

**[R10-C60]** [verified] Summary of CRA Annex I Part II (vulnerability handling requirements): (1) identify and document components and draw up a "software bill of materials in a commonly used and machine-readable format covering at the very least the top-level dependencies"; (2) address and remediate vulnerabilities without delay, including security updates; (3) apply "effective and regular tests and reviews of the security"; (4) publicly disclose fixed vulnerabilities; (5) put in place a CVD policy; (6) share vulnerability information including third-party components and provide a contact address for reporting; (7) provide mechanisms for secure distribution of updates; (8) distribute security updates without delay and free of charge. A recital notes: "Manufacturers should not be obliged to make the SBOM public." Part I includes release without known exploitable vulnerabilities, secure-by-default configuration, limiting attack surfaces, and exploitation mitigation techniques. [S-40]

**[R10-C61]** [verified] Other documents: (a) the NIST SP 800-218 SSDF Version 1.1 page (published 2022-02) shows that edition as the latest finalized release. CSRC also hosts a page for "SP 800-218 Rev. 1 (Initial Public Draft), SSDF Version 1.2" with Date Published 2025-12-17 and comment deadline 2026-01-30 ("public comment period is CLOSED"). Thus v1.1 is the finalized edition and v1.2 is at draft stage (as of verification date). [S-54] (b) FDA 524B and CISA Secure by Design documents are covered above (C22, C47–C50).

### 2.9 Cryptographic Modules (FIPS 140-3)

**[R10-C62]** [verified] FIPS provider certificates on the OpenSSL project page (inspected 2026-12-06): #5586 FIPS 140-3, module version 3.5.9, Active, certificate end date 2031-11-12; #4985 FIPS 140-3, 3.1.2, Active, 2030-03-10; #4282 and #4811 FIPS 140-2, 3.0.8 and 3.0.9, Historical, 2026-09-21. Support policy: "a module is supported for the lifetime of its certificate, up to the certificate end date above, regardless of the support status of the OpenSSL Library release version it was built from." NIST CMVP's page for #5586 lists Module Name "OpenSSL FIPS Provider", Standard FIPS 140-3, Status Active, Sunset 11/12/2031, Overall Level 1, Software module. [S-42][S-43]

**[R10-C63]** [verified] OpenSSL's announcement states that the 3.1.2 FIPS provider (certificate #4985) is "compatible with any version of OpenSSL 3.0, 3.1, 3.2, 3.3, 3.4 and future 3.5". OpenSSL documentation `fips_module(7)` (3.0) notes that "Some released versions of OpenSSL do not include a validated FIPS provider" and that the FIPS provider must be built from a validated version's source. The configuration file holds the FIPS module's self-test status and integrity data, and applications can load the provider implicitly or explicitly. Provider loading must be "one of the first things", because if a cryptographic function is called beforehand, the `default` provider is loaded automatically. [S-41][S-44]

**[R10-C64]** [verified] The Caveat on NIST CMVP certificate #5586 begins with "When operated in approved mode" and states there is no assurance as to the minimum strength of keys/SSPs generated or the security of externally loaded SSPs. Validation applies strictly to operation within the module boundary. [S-43]

### 2.10 Security Reviews and Audits

**[R10-C65]** [verified] The OWASP Code Review Guide is an OWASP Lab project licensed under CC BY-SA 4.0 (project page). Checklist structure was not detailed on that page. The latest stable release of OWASP ASVS is 5.0.0. [S-45][S-46]

**[R10-C66]** [verified] ASVS 5.0.0 V12 "Secure Communication" requirements (levels L1–L3): 12.1.1 only latest recommended TLS versions (TLS 1.2, 1.3; latest preferred) L1; 12.1.2 recommended cipher suites only L2 (L3 requires forward secrecy); 12.1.3 mTLS client certificate trust verification L2; 12.1.4 certificate revocation checking (OCSP stapling) L3; 12.1.5 ECH L3; 12.2.1 TLS required for external HTTP services with no unencrypted fallback L1; 12.2.2 publicly trusted certificates L1; 12.3.1 TLS on all inbound and outbound connections L2; 12.3.2 TLS client verification of server certificates L2; 12.3.3 TLS for internal HTTP services L2; 12.3.4 restrict internal certificates to trusted CAs L2; 12.3.5 strong inter-service authentication (TLS client authentication) L3. [S-46]

**[R10-C67]** [verified] Audit history of the curl project (inspected 2026-12-06): 2016 Cure53; 2022 Trail of Bits (threat model + code review and testing analysis); 2024 Trail of Bits (HTTP/3 components, published 2024-02-23); 2026 Trail of Bits ("informal ... 40 engineering hours", 1 low-severity CVE); 2026 Aisle (audits and scanning 2025-09 to 2026-10, "hundreds of bugfixes and thirty-five published vulnerabilities"). [S-47]

**[R10-C68]** [verified] Cure53 2016 curl report: 23 issues found in a 20-day code audit (9 actual security vulnerabilities, 14 general weaknesses), 0 Critical, 4 of the 9 rated "High" (potentially leading to RCE), with "overall impression ... was positive". Tools used were ASAN (memory errors) and Helgrind (synchronization errors). Finding categories (IDs): OOB write, double-free, heap overflow, and negative index stemming from integer arithmetic flaws: multiplication overflows (CRL-01-005 "OOB write via unchecked multiplication", -007 "Double-free in aprintf() via unsafe size_t multiplication", -006 "Potentially unsafe size_t multiplications"), integer truncation (-013 "Heap overflow via integer truncation"), integer overflow (-014 "Negative array index via integer overflow"), double-free from unchecked `realloc` (CRL-01-009), UAF due to insufficient locking on shared cookies (CRL-01-021), `%n` support (-008), unsafe `snprintf` (-016), null dereference (-018), unchecked memory allocation failure (-020), lack of PIE and RELRO in default builds (CRL-01-015), and weak SSH host key fingerprint (MD5-only check, -012). [S-48]

**[R10-C69]** [verified] Trail of Bits 2022 curl security assessment: findings table lists 14 issues (2 High, 5 Low, 5 Informational, 2 Undetermined). The summary table in the same report states "Informational 6" (total 15), an internal discrepancy within the report (directly counting the findings table yields 5). High findings are a double-free when using an HTTP proxy with specific protocols (TOB-CURL-7) and a UAF when using parallel options/sequences (TOB-CURL-10). Other categories: non-constant-time secret comparison (-4, Low), failure to strip cookies after redirect (-9), redirect access to local network (-13, SSRF-like), insufficient input validation in URI and Alt-Svc parsers (-2, -3), memory leak (-11), and redirect URL parsing bug (-14, titled "URL parsing from redirect is incorrect when no path separator is provided", category Undefined Behavior). The report includes a fuzzing coverage evaluation and strategic fuzzing recommendations. [S-49]

**[R10-C70]** [verified] Trail of Bits 2024 curl HTTP/3 report: 6 engineer-weeks; "We did not identify any memory safety, data handling, or state maintenance issues in cURL's HTTP3 components"; instead it found large coverage drops due to fuzz-test regressions and gaps, recommending "Implement measures to detect regressions in fuzzing coverage". Internals of `ngtcp2` and `nghttp3` were out of scope, and further audits of those libraries were recommended. [S-50]

## 3. Design Implications

This section contains interpretation; supporting claim IDs are cited in parentheses.

### 3.1 Interpretation Caveats When Applying to a Library Repository

- The OpenSSF compiler guide targets "application binaries" and assumes GNU ld for linker options (C01; note on LLD/gold in the guide text). It does not separately address static-library or header-only distributions (C71e), while explicitly requiring linker options on shared libraries (C71a, b). Accordingly, responsibilities are divided by distribution form as follows (interpretation):

| Distribution Form | Repository (Library Build) Responsibilities | Consumer (Final Link) Responsibilities |
|-------------------|---------------------------------------------|----------------------------------------|
| Shared library (`.so`) | All compile options (warnings, `_FORTIFY_SOURCE`, stack protection, `-fPIC -shared`, CET/BTI, etc.) and `-Wl,-z,relro -Wl,-z,now -Wl,-z,noexecstack` when linking the shared object. Consider `-Wl,-z,nodlopen` if the library is not meant for `dlopen`. Rationale: a non-RELRO library disables RELRO for the entire application (C71a) | Executable PIE (`-fPIE -pie`) and linker options, plus compile options for the consumer's own code |
| Static library (`.a`) | Compile options (since object code enters the consumer executable, compile-time protections are embedded in library objects). Linker options do not apply at static archive creation time | Final-link `-z relro/now`, `noexecstack`, PIE, and consumer-side compile options. The repository documents recommended options |
| Header-only | Full guide options on the library's own test and example executables. No library build options exist because no compiled artifact is produced | All compile and link options and standard-library hardening macros in the translation units instantiating the headers |

  Because the guide does not directly specify responsibilities for static or header-only forms, rows 2 and 3 of this table are derived interpretations rather than statements from the guide. Providing consumers (PACS) with a document of "recommended consumer build options" is an explicit deliverable across all forms (C01, C06).
- For header-only or template-heavy components, `_GLIBCXX_ASSERTIONS` and `_LIBCPP_HARDENING_MODE` are determined in the consumer's translation units. The library must be tested with these macros both enabled and disabled (C08–C10, ABI note in C06). Because libstdc++ enables `_GLIBCXX_ASSERTIONS` by default in unoptimized builds (C10), testing the "disabled" configuration requires building with `-O1` or higher or defining `_GLIBCXX_NO_ASSERTIONS`. Because `_GLIBCXX_DEBUG` alters the ABI, it is used exclusively in CI test builds (C08).
- Do not embed blanket `-Werror` in distributed source builds; enable it only in CI (C04).
- If Windows is supported, MSVC is not yet covered by the OpenSSF guide, so `/GS` (default), `/guard:cf` (off by default), `/sdl`, `/Qspectre` (applicable because inputs cross trust boundaries, C14), `/DYNAMICBASE`, and `/CETCOMPAT` must be specified separately (C11–C15).

### 3.2 Security Controls to Embed in the Repository from Day One

| # | Control | Supporting Claims |
|---|---------|-------------------|
| 1 | `SECURITY.md` (supported versions, reporting channel, response SLA), enable GitHub private vulnerability reporting, optional `VULNERABILITY_REPORT.yml` | C40, C42, C31 (14-day response), C32 (VM-01.01, VM-02.01, VM-03.01) |
| 2 | CVD policy document (1–2 day acknowledgment target, default embargo window, CNA contact) | C38, C39, C41, C60 (Annex I Part II 5–6) |
| 3 | Block direct pushes to default branch, require at least 1 non-author approval, MFA, least-privilege collaborators | C32 (AC-01.01, AC-02.01, AC-03.01, QA-07.01), C29 (Branch-Protection, Code-Review) |
| 4 | GitHub Actions hardening: pin actions to full commit SHAs, top-level workflow `permissions: contents: read`, prohibit `pull_request_target`, prohibit self-hosted runners, Dependabot for action updates | C37, C30, C32 (BR-01.01, BR-01.03, AC-04.01, AC-04.02) |
| 5 | Pin compiler hardening and warning flags in CMake presets; if distributing shared libraries, include shared-object linker flags (`-z relro -z now -z noexecstack`) in presets. GCC and Clang builds in CI (MSVC optional when Windows is supported) | C02–C06, C11–C15, C71(a, b) |
| 6 | Test matrix covering standard-library hardening enabled and disabled builds | C08–C10, C24 |
| 7 | Sanitizer CI (ASan+UBSan, separate TSan; disable `_FORTIFY_SOURCE` in sanitizer builds) | C07, C19 (CP.9), C31 (`dynamic_analysis` suggested) |
| 8 | Fuzzing (parsers, frame decoders, etc. at byte-stream boundaries exposed to handlers) and fuzzing coverage regression monitoring | C31, C30 (Fuzzing check), C70 (coverage regression), C69 |
| 9 | Static analysis (SAST) and findings threshold policy. Requirement tiers: running SAST is Badge MUST (`static_analysis`), "every commit or at least daily" is SUGGESTED (`static_analysis_often`), automated evaluation/blocking on every change is OSPS L3 (VM-06.02) | C31, C32 (VM-06.01, VM-06.02) |
| 10 | Dependency inventory and pinning (lockfiles or pinned submodules) plus automated SCA such as OSV-Scanner and threshold policy. Requirement tiers: QA-02.01 L1, DO-06.01 L2, VM-05.01–05.03 L3. Caveat: OSV's C/C++ support uses commit-level data so vulnerabilities can be missed, and vcpkg is not on its supported list (C36) | C32, C36 |
| 11 | Secret leak prevention (scanning, push protection) and credential management policy | C32 (BR-07.01, BR-07.02), C31 (`no_leaked_credentials`) |
| 12 | Do not commit binary artifacts or generated executables to the repository | C32 (QA-05.01, QA-05.02), C29 (Binary-Artifacts) |
| 13 | Maintain threat model document (DFD, trust boundaries, assumption: hostile network) in the repository and update on changes | C43, C45, C46, C48, C32 (SA-03.01, SA-03.02) |
| 14 | Design documentation and external interface specifications | C32 (SA-01.01, SA-02.01) |
| 15 | Coding rules declaration (Core Guidelines CP and R sections, with coroutine rules CP.51 and CP.52 as review checklist items) and CERT C++ rules (CON50–56, MEM50–57, CTR50–55 including CTR54, EXP53/54/61, INT50) as review items | C19, C20, C20a, C16 (CWE-787, 416, 125, 120, 476, 20, 770, etc.) |
| 16 | Security code review checklist (ASVS V12 communication items, memory/validation items from CWE Top 25, curl audit defect classes: integer multiplication overflow, double-free, unlocked-state UAF, parser input validation, constant-time comparison, redirect handling) | C66, C68, C69, C16 |
| 17 | Support policy document (support scope, duration, end-of-security-updates notice) | C32 (DO-04.01, DO-05.01), C49 (FDA support level and end date). Note: CRA 5-year support (C59) binds manufacturers placing products on the market in a commercial activity, whereas non-monetized FOSS supply is not a commercial activity (C58); treat this not as a library obligation directly, but as input data required by downstream consumers (manufacturers) who carry the 5-year support obligation |
| 18 | Risk entry in the security plan for "memory safety of a new C++ implementation", documenting rationale for language choice and mitigations (C++26 hardening, compiler hardening flags, sanitizers, fuzzing). Maintain a public roadmap-style document to communicate these mitigations (see Section 3.5 item 3 for interpretation and limits) | C21, C22, C24, C06 |
| 19 | Contributor guide, provenance confirmation (e.g., DCO), and contribution requirements | C32 (GV-03.01, GV-03.02, LE-01.01) |
| 20 | Precondition checking policy: choose contract/check mechanism for the library's own API | C24 (P3471), C09 |

### 3.3 Artifacts to Update on Every Release

| # | Artifact | Supporting Claims |
|---|----------|-------------------|
| 1 | Signed release assets (Sigstore signature or signed hash manifest) and verification instructions. Because Scorecard ignores GitHub's auto-generated source-only releases, upload signature and provenance files as explicit release assets | C35, C30 (Signed-Releases), C32 (BR-06.01, DO-03.01, DO-03.02) |
| 2 | Build provenance (SLSA provenance). Achieving Build L2 or higher is a target choice rather than an SLSA mandate (SLSA positions L3 for "Most software releases") | C27, C28, C30 |
| 3 | SBOM (SPDX or CycloneDX, including 2026 minimum elements: generation tool, context, hash, license, signature). Distribute with compiled release assets when present (QA-02.02, L3; source-only releases are outside that control). Since the CRA recital states "Manufacturers should not be obliged to make the SBOM public.", C60 grounds a manufacturer's obligation to create an SBOM rather than public distribution | C33, C34, C32 (QA-02.02), C30 (SBOM check), C60 |
| 4 | Feature and security changelog in release notes, identifying fixed CVEs | C32 (BR-04.01), C31 (`release_notes_vulns`) |
| 5 | Unique version identifiers (including per-asset identification) | C32 (BR-02.01, BR-02.02), C55 (exact version) |
| 6 | (Consumer input data) Known anomalies list: unresolved bugs/vulnerabilities and CWE classification. Because FDA recommends security impact assessment to the device manufacturer, the library supplies input data only | C50, C55 |
| 7 | Security advisories (GitHub Security Advisory, CVE), vulnerability disclosure data, and VEX for non-impacting vulnerabilities | C41, C32 (VM-04.01, VM-04.02), C60 (Annex I Part II 4) |
| 8 | Updated threat model and security assessment reflecting changes at release | C46, C32 (SA-03.01, SA-03.02), C48 |
| 9 | Dependency vulnerability scan results and evidence of meeting SCA thresholds | C32 (VM-05.02), C36 |
| 10 | (Optional artifact, not required by cited guidance) Summary of SAST, fuzzing, and sanitizer runs. Guidance requires execution (C31) and threshold policy (VM-06.01) | C31, C32 (VM-06.01), C70 |
| 11 | Updated support level and end-of-support date (data needed for consumer SBOMs) | C49, C32 (DO-04.01, DO-05.01) |
| 12 | Recommended build and link options guide for consumers (compiler and standard-library macro compatibility matrix). Partition by distribution form into "options already applied by repository" and "options decided by consumer" (Section 3.1 table). Explicitly document for shared libraries that RELRO and related linker flags are already applied | C06, C08, C09, C71 |
| 13 | Change log (for consumer SOUP evaluation): inter-version changes, compatibility and ABI changes | C55, C49 |

### 3.4 Activities, Artifacts, and Automation Feasibility by Guideline (Interpretive Matrix)

"Automation feasibility" reflects the author's judgment; supporting claims are in parentheses.

| Guideline | Required / Recommended Activities | Artifacts | Automation in Library Repo |
|-----------|-----------------------------------|-----------|----------------------------|
| OpenSSF Compiler Hardening Guide (C01–C10) | Apply warning, runtime protection, and linker flags; sanitizer and debug modes for test builds | Build configuration (presets), option compatibility matrix | Feasible: CMake presets, CI matrix. Performance impact requires measurement (depends on consumer workload) |
| MSVC options (C11–C15) | `/GS`, `/guard:cf`, `/sdl`, `/Qspectre`, linker protections | Build configuration | Feasible: MSVC CI job. Requires Spectre-mitigated CRT installation |
| CWE Top 25 (C16) | Use weakness taxonomy in threat modeling, reviews, and defect classification | CWE-tagged defects and advisories | Partial: SAST rule mapping is automatable, classification judgment is manual |
| Core Guidelines (C18–C20) | Follow CP and R rules; check profiles (`type`, `bounds`, `lifetime`) | Rule declarations, suppression list | Partial: `clang-tidy` etc. configuration (tool coverage not verified in this research) |
| CISA Memory Safety (C21, C22) | Record new C++ implementation as a risk entry with language choice rationale and mitigations (Section 3.5 item 3). Public roadmap and external C/C++ dependency plan communicate those mitigations | Risk register entry, memory safety roadmap doc | Documentation is manual; hardening flags are automated |
| SLSA v1.2 (C26–C28) | Generate, sign, and distribute provenance; isolated builder | Provenance file | Feasible: whether GitHub-hosted builders achieve L2+ was not verified in this research |
| Scorecard (C29, C30) | Pass 20 checks | Check results (SARIF, etc.) | Feasible: Scorecard action (C37) |
| Best Practices Badge (C31) | Criteria self-assessment | Badge | Partial: some criteria are auto-evaluated |
| OSPS Baseline (C32) | 64 controls | Checklist | Partial: repo settings and CI are automatable; documentation items are manual |
| SBOM (C33, C34) | Generate, sign, and distribute SBOM per release | SPDX or CycloneDX file | Feasible: generated at build time. Non-CMake dependencies (submodules, vendored code) require manual supplementation |
| Signing (C35) | Cosign keyless signing | Signature, certificate, log entry | Feasible: GitHub OIDC |
| OSV (C36) | Dependency scanning | Scan results | Feasible, though C/C++ relies on commit-level data and may miss vulnerabilities |
| Actions hardening (C37) | SHA pinning, least privilege | Workflows | Feasible: linters, Dependabot |
| CVD (C38–C42) | Policy, intake channel, response procedure, CVE requests | `SECURITY.md`, advisories | Intake and advisories use GitHub features; triage/judgment is manual |
| Threat Modeling (C43–C46) | DFD, trust boundaries, STRIDE, etc. | Threat model document | Manual (only change detection on doc files can be automated) |
| FDA (C47–C51) | Consumer submits SBOM, threat model, unresolved anomaly assessment, end-of-support date | (Consumer documentation) | Library provides input data only |
| IEC 62304 SOUP (C52, C55) | Consumer SOUP identification and evaluation | (Consumer documentation) | Library provides version, anomalies, and change history |
| CRA (C56–C60) | Manufacturer component due diligence; steward policy and reporting | Policy, SBOM | Partial |
| FIPS (C62–C64) | Use validated module | Configuration guide | Library documents TLS backend selection |

### 3.5 Decision Handoff Notes for Downstream Documents

- If PACS falls under medical device regulations, it may be excluded from direct CRA applicability under Article 2(2) (C57), whereas if the library itself is provided in the EU in the course of a commercial activity, its own status requires separate assessment (C58). Legal determinations are outside this document's scope and require jurisdiction-specific review.
- FDA cites the minimum elements from NTIA's October 2021 "Framing" document for submitted SBOMs (C49), whereas CISA's 2026 minimum elements replaced NTIA's July 2021 "Minimum Elements" (C33). These are two distinct documents, and the FDA guidance was issued earlier than CISA's 2026 document. Producing an SBOM satisfying both documents is a safe interpretation, though an element-by-element crosswalk was not constructed in this research.
- CISA Bad Practices distinguishes two cases (C22): (1) developing new product lines for critical infrastructure or NCFs in C/C++ when safe alternatives exist is "dangerous", with the recommendation "develop new product lines in memory safe languages"; (2) lacking a roadmap for existing products is "dangerous", with the recommendation to publish a roadmap. A C++ library written from scratch without asio aligns more closely with "new" under (1) than "existing product" under (2) (interpretation). Accordingly, record "a new C++ implementation may conflict with (1)" as a risk entry in the security plan, documenting language selection rationale and mitigations (C++26 hardening C24, compiler hardening flags C06, fuzzing and sanitizers). A public roadmap serves to communicate those mitigations rather than satisfy (1). Caveats: this guidance is non-binding (C22), and (1) is conditioned on critical infrastructure/NCF use and safe alternatives being "readily available". Whether PACS qualifies as critical infrastructure/NCF use, and whether safe alternatives meet the library's requirements (asynchronous network I/O and integration with existing C++ consumers), were not evaluated here. Selecting C++ is an upstream decision. Adoption of C++26 hardening (C24, C25) supports mitigation rather than eliminating the "new product lines in MSL" recommendation.

## 4. Unverified Items and Limitations

### 4.1 Unopened Primary Sources (Excluded from Main Tables)

| Item | Status |
|------|--------|
| Individual rule bodies and risk levels of SEI CERT C++ | Only rule titles from the index page were verified (C20a). Per-rule descriptions, risk levels (L1–L3), target C++ standard versions, and last-modified dates were not opened. The note that `INT50-CPP` is the only integer rule and integer overflows rely on CERT C rules (referenced by the index page) was not verified per rule. |
| Full text of IEC 62304 and IEC 81001-5-1 | Paywalled. SOUP clauses (including clause numbers) and the 81001-5-1 activity list could not be opened. Only webstore abstracts and edition metadata were verified (C52–C54). |
| Publication status and schedule of IEC 62304 Edition 2 | Only the design specification was verified (C53). Current stage was not confirmed. |
| FDA guidance "Off-The-Shelf (OTS) Software Use in Medical Devices" | Cited by the cybersecurity guidance. Guessed URL returned 404 and the actual document was not opened. Therefore, the list of FDA-recommended documentation items for OTS software (title, manufacturer, version, known anomalies, etc.) is `[unverified]`. |
| Current edition of FDA postmarket cybersecurity guidance | Not opened. |
| Full text of ISO/IEC 5962 (SPDX) and IEC 62443-4-1 | Not opened. |
| Full PDF of CISA/NSA 2025-06 "Memory Safe Languages" | Only the CISA landing page summary was verified (C23). |
| Microsoft documentation options beyond `/GS`, `/guard:cf`, `/sdl`, `/Qspectre`, `/DYNAMICBASE`, `/CETCOMPAT` | This research covered only those six options. `/HIGHENTROPYVA`, `/NXCOMPAT`, `/guard:ehcont`, `/GL`, etc. were not opened. |
| Individual flags in official GCC and Clang manuals | Verified only through the OpenSSF guide (the guide links to the GCC 14 manual for `-fhardened`, which was not opened directly). |
| Third-party audit reports | Only curl reports were opened. Audit reports for OpenSSL, nghttp2, etc. were not opened. For curl's 2026 Aisle and 2026 Trail of Bits informal audits, only the summary page was verified (C67). |
| Attack tree methodology | Not covered in the opened OWASP cheat sheet. Primary sources (e.g., Schneier paper, textbooks) were not opened. |
| Other public threat modeling examples for libraries | None found beyond the curl example (C45). Whether STRIDE was used in that report could not be confirmed. |
| Whether OSV-Scanner supports vcpkg manifests | Only `conan.lock` and commit scanning were verified on the supported languages/lockfiles page. The string "vcpkg" does not appear on that page (verified 2026-12-06). Claims are limited to its absence from that list. |
| Dependabot support for CMake, vcpkg, and Conan | Not opened. |
| Finalization status of NIST SSDF Rev. 1 | Only the draft (2025-12-17) page was verified (C61). Publication status and schedule of the final edition were absent from opened sources. |
| Specific mechanisms for achieving SLSA via GitHub-hosted builders (SLSA generators, artifact attestations) | Not opened. |
| Chapter and checklist structure of OWASP Code Review Guide | Only the project overview page was verified. |
| Current website edition of OpenSSF Best Practices Badge | Read the legacy text ("(OLD) Introduction" onward) in the repository. It may differ from the website criteria, and Silver/Gold tiers were not covered. |
| Per-mode check category lists and performance numbers for libc++ hardening | Category lists were not read. No numbers available. 2025 Google deployment numbers appeared only in secondary summaries and were not opened. |

### 4.2 Conflicts and Caveats Across Sources

- Confirmed non-conflict: For SBOM minimum elements, FDA guidance (citing 2021 NTIA) and CISA (2026 revision) refer to different documents. This reflects timing rather than a contradiction, and both are recorded in C33 and C49.
- The inspected Core Guidelines edition shows different dates in its header ("Jun 14, 2026") and build stamp ("Generated 2026-11-02") (C17). Which reflects content currency could not be confirmed.
- C25 (C++26 finalization and follow-on schedule for profiles) relies on a single personal blog report and was not verified against official WG21 documents.
- Both the OpenSSF guide and MSVC docs mostly describe performance impacts qualitatively. Numeric figures are limited to `_FORTIFY_SOURCE` (~0.1%), `_GLIBCXX_ASSERTIONS` (up to 6% reported in a specific project), `-fzero-call-used-regs` (<1% in kernel), and 32-bit PIC (5–10%), all quoted from sources and not re-measured in this research. Impact on network library throughput is unverified.
- Rankings in the CWE Top 25 table were taken from page order; scores and KEV counts were not transcribed.
- The "traceability recommendation" in C48 and "two additional per-component items" in C49 are phrased as "recommends" by FDA and must be distinguished from statutory mandates under Section 524B.

## 5. Sources

All sources were verified on 2026-12-06.

| ID | Title | URL | Publisher |
|----|-------|-----|-----------|
| S-01 | Compiler Options Hardening Guide for C and C++ (2026-08-20) | https://raw.githubusercontent.com/ossf/wg-best-practices-os-developers/main/docs/Compiler-Hardening-Guides/Compiler-Options-Hardening-Guide-for-C-and-C++.md | OpenSSF Best Practices Working Group |
| S-02 | /GS (Buffer Security Check) | https://learn.microsoft.com/en-us/cpp/build/reference/gs-buffer-security-check | Microsoft |
| S-03 | /guard (Enable Control Flow Guard) | https://learn.microsoft.com/en-us/cpp/build/reference/guard-enable-control-flow-guard | Microsoft |
| S-04 | /sdl (Enable Additional Security Checks) | https://learn.microsoft.com/en-us/cpp/build/reference/sdl-enable-additional-security-checks | Microsoft |
| S-05 | /Qspectre | https://learn.microsoft.com/en-us/cpp/build/reference/qspectre | Microsoft |
| S-06 | /DYNAMICBASE (Use address space layout randomization) | https://learn.microsoft.com/en-us/cpp/build/reference/dynamicbase-use-address-space-layout-randomization | Microsoft |
| S-07 | /CETCOMPAT (CET Shadow Stack compatible) | https://learn.microsoft.com/en-us/cpp/build/reference/cetcompat | Microsoft |
| S-08 | Hardening Modes (libc++) | https://libcxx.llvm.org/Hardening.html | LLVM Project |
| S-09 | Using Macros (The GNU C++ Library Manual) | https://gcc.gnu.org/onlinedocs/libstdc++/manual/using_macros.html | GNU Project |
| S-10 | 2025 CWE Top 25 Most Dangerous Software Weaknesses | https://cwe.mitre.org/top25/archive/2025/2025_cwe_top25.html | MITRE |
| S-11 | C++ Core Guidelines | https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines | Stroustrup, Sutter (eds., isocpp) |
| S-12 | The Case for Memory Safe Roadmaps (page and PDF) | https://www.cisa.gov/resources-tools/resources/case-memory-safe-roadmaps , https://www.cisa.gov/sites/default/files/2023-12/The-Case-for-Memory-Safe-Roadmaps-508c.pdf | CISA, NSA, FBI, et al. |
| S-13 | Memory Safe Languages: Reducing Vulnerabilities in Modern Software Development | https://www.cisa.gov/resources-tools/resources/memory-safe-languages-reducing-vulnerabilities-modern-software-development | CISA, NSA |
| S-14 | Product Security Bad Practices (v2.0, 2025-01-17) | https://www.cisa.gov/resources-tools/resources/product-security-bad-practices | CISA, FBI |
| S-15 | SLSA specification v1.2 (overview) | https://slsa.dev/spec/v1.2/ | OpenSSF SLSA |
| S-16 | SLSA v1.2 Build: Track Basics | https://slsa.dev/spec/v1.2/build-track-basics | OpenSSF SLSA |
| S-17 | SLSA v1.2 Build requirements | https://slsa.dev/spec/v1.2/build-requirements | OpenSSF SLSA |
| S-18 | Scorecard Check Documentation (checks.md) | https://raw.githubusercontent.com/ossf/scorecard/main/docs/checks.md | OpenSSF Scorecard |
| S-19 | Best Practices Criteria for FLOSS (criteria.md) | https://raw.githubusercontent.com/coreinfrastructure/best-practices-badge/main/docs/criteria.md | OpenSSF Best Practices Badge |
| S-20 | OSPS Baseline v2026.08.28 (site and checklist) | https://baseline.openssf.org/ , https://baseline.openssf.org/versions/2026-08-28-checklist.md | OpenSSF Security Baseline SIG |
| S-21 | 2026 Minimum Elements for a SBOM (page and PDF) | https://www.cisa.gov/resources-tools/resources/2026-minimum-elements-software-bill-materials-sbom , https://www.cisa.gov/sites/default/files/2026-07/2026_cisa_sbom_minimum_elements_508c.pdf | CISA, NSA, FBI, and international partners |
| S-22 | SPDX Specifications | https://spdx.dev/use/specifications/ | SPDX Project |
| S-23 | CycloneDX Specification Overview | https://cyclonedx.org/specification/overview/ | OWASP / Ecma TC54 |
| S-24 | Sigstore Overview | https://docs.sigstore.dev/about/overview/ | Sigstore |
| S-25 | OSV-Scanner, Supported languages and lockfiles | https://google.github.io/osv-scanner/ , https://google.github.io/osv-scanner/supported-languages-and-lockfiles/ | Google OSV |
| S-26 | Secure use reference (GitHub Actions) | https://docs.github.com/en/actions/security-for-github-actions/security-guides/security-hardening-for-github-actions (redirected current page) | GitHub |
| S-27 | Configuring private vulnerability reporting for a repository | https://docs.github.com/en/code-security/security-advisories/working-with-repository-security-advisories/configuring-private-vulnerability-reporting-for-a-repository | GitHub |
| S-28 | About repository security advisories | https://docs.github.com/en/code-security/security-advisories/working-with-repository-security-advisories/about-repository-security-advisories | GitHub |
| S-29 | Adding a security policy to your repository | https://docs.github.com/en/code-security/getting-started/adding-a-security-policy-to-your-repository | GitHub |
| S-30 | Guide to implementing a coordinated vulnerability disclosure process for open source projects | https://raw.githubusercontent.com/ossf/oss-vulnerability-guide/main/maintainer-guide.md | OpenSSF Vulnerability Disclosure WG |
| S-31 | Threat Modeling Cheat Sheet | https://cheatsheetseries.owasp.org/cheatsheets/Threat_Modeling_Cheat_Sheet.html | OWASP |
| S-32 | Threats (Microsoft Threat Modeling Tool) | https://learn.microsoft.com/en-us/azure/security/develop/threat-modeling-tool-threats | Microsoft |
| S-33 | cURL Threat Model (2022-12-13) | https://curl.se/docs/audit/threatmodel-2022.pdf | Trail of Bits (commissioned by OpenSSF, OSTIF) |
| S-34 | Cybersecurity in Medical Devices: Quality Management System Considerations and Content of Premarket Submissions (2026-02-03) | https://www.fda.gov/regulatory-information/search-fda-guidance-documents/cybersecurity-medical-devices-quality-system-considerations-and-content-premarket-submissions , https://www.fda.gov/media/119933/download | FDA CDRH, CBER |
| S-35 | IEC 62304:2006+AMD1:2015 CSV | https://webstore.iec.ch/en/publication/22794 | IEC |
| S-36 | IEC 81001-5-1:2021 | https://webstore.iec.ch/en/publication/63293 | IEC |
| S-37 | SOUP IEC 62304 Compliance Guide for Medical Device Manufacturers (secondary) | https://meddeviceguide.com/blog/soup-software-unknown-provenance-iec-62304-guide | MedDeviceGuide |
| S-38 | Cyber Resilience Act | https://digital-strategy.ec.europa.eu/en/policies/cyber-resilience-act | European Commission |
| S-39 | Cyber Resilience Act - Open source | https://digital-strategy.ec.europa.eu/en/policies/cra-open-source | European Commission |
| S-40 | Regulation (EU) 2024/2847 (CRA) legal text | https://eur-lex.europa.eu/legal-content/EN/TXT/HTML/?uri=CELEX:32024R2847 | EU Official Journal |
| S-41 | OpenSSL 3.1.2: FIPS 140-3 Validated | https://openssl-library.org/post/2025-03-11-fips-140-3 | OpenSSL Corporation / OpenSSL Library |
| S-42 | CVEs and the FIPS provider | https://openssl-library.org/news/fips-cve/index.html | OpenSSL Library |
| S-43 | CMVP Certificate #5586 (OpenSSL FIPS Provider) | https://csrc.nist.gov/projects/cryptographic-module-validation-program/certificate/5586 | NIST CSRC |
| S-44 | fips_module(7) (OpenSSL 3.0) | https://docs.openssl.org/3.0/man7/fips_module/ | OpenSSL Project |
| S-45 | OWASP Code Review Guide | https://owasp.org/www-project-code-review-guide/ | OWASP |
| S-46 | OWASP ASVS project page and 5.0.0 V12 Secure Communication | https://owasp.org/www-project-application-security-verification-standard/ , https://raw.githubusercontent.com/OWASP/ASVS/v5.0.0/5.0/en/0x21-V12-Secure-Communication.md | OWASP |
| S-47 | curl security audits | https://curl.se/docs/audits.html | curl project |
| S-48 | Pentest-Report cURL 08.-09.2016 | https://curl.se/docs/audit/cure53-curl-report-2016.pdf | Cure53 |
| S-49 | cURL Security Assessment (Code Review & Testing Analysis, 2022) | https://curl.se/docs/audit/codereview-2022.pdf | Trail of Bits |
| S-50 | cURL HTTP/3 Components Security Assessment (2024) | https://curl.se/docs/audit/trail-of-bits-http3-report.pdf | Trail of Bits |
| S-51 | Trip report: February 2025 ISO C++ standards meeting (Hagenberg, Austria) | https://herbsutter.com/2025/02/17/trip-report-february-2025-iso-c-standards-meeting-hagenberg-austria/ | Herb Sutter (personal blog, committee member) |
| S-52 | P3471R4 Standard library hardening | https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3471r4.html | ISO C++ Committee (WG21) paper |
| S-53 | Report from the Croydon 2026 ISO C++ Committee meeting (secondary) | https://mpusz.github.io/mp-units/HEAD/blog/2026/03/28/report-from-the-croydon-2026-iso-c-committee-meeting/ | mp-units blog |
| S-54 | NIST SP 800-218 SSDF Version 1.1 | https://csrc.nist.gov/pubs/sp/800/218/final , https://csrc.nist.gov/pubs/sp/800/218/r1/ipd | NIST |
| S-56 | SEI CERT C++ Coding Standard (rule list) | https://cmu-sei.github.io/secure-coding-standards/sei-cert-cpp-coding-standard/rules/ , https://cmu-sei.github.io/secure-coding-standards/sei-cert-cpp-coding-standard/ | Carnegie Mellon University SEI |
| S-55 | Design Specification for the second edition of IEC 62304 | https://assets.iec.ch/public/sc62a/IEC%2062304%20Ed.%202.0%20Design%20Specification.pdf | IEC SC 62A |
