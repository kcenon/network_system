---
doc_id: "NET-ARCH-027"
doc_title: "corrections_R10. R10 Cross-Verification Correction Log"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ARCH"
---

# corrections_R10. R10 Cross-Verification Correction Log

Target: `research/r10-secure-development.md` / Verification report: `reviews/v1-research/v1-r10.md` / Applied date: 2026-12-06
Principle: Rather than copying the reviewer's proposed edits, each item was re-verified against the primary source before revising. Claim IDs were not changed, and no claims were retracted. New facts were added as `[R10-C71]`.

## 1. Applied Items

### 1.1 Blocking: Section 3.1 First Item (Linked 3.2 #5, 3.3 #12)

1. Section: Section 3.1 first item, 3.2 #5, 3.3 #12
2. Reviewer verdict: Mismatch (when distributing as a shared library), Blocking
3. Before: "Compile-time options ... should be applied to the library itself, while a distinction is needed that linker options (`-z relro/now`, `noexecstack`, PIE) are decided by the downstream consumer performing the final link."
4. After: Rewrote as a table dividing repository and consumer responsibilities by distribution form (shared / static / header-only). For shared libraries, the repository directly applies `-Wl,-z,relro -Wl,-z,now -Wl,-z,noexecstack` (and `nodlopen` if needed), and only PIE is noted as executable-only and the consumer's responsibility. Because the guide does not directly specify static or header-only forms, those rows explicitly state that they are "derived interpretations rather than statements from the guide". Revised 3.2 #5 to include shared-object linker flags in presets and keep MSVC optional when Windows is supported. Revised 3.3 #12 to partition into "options already applied by repository" and "options decided by consumer". Added `[R10-C71]` to Section 2.
5. Verified evidence: Re-opened S-01 (`raw.githubusercontent.com/.../Compiler-Options-Hardening-Guide-for-C-and-C++.md`) and verified: RELRO section line 1041 "To benefit from partial and full RELRO both the application executable and any libraries that are linked to the application must be built with the appropriate compiler options. If `ld.so` loads any non-RELRO libraries, RELRO will be disabled for that application."; in the same section "Full RELRO is necessary for effective mitigation for GOT overwrite attacks; partial RELRO is not sufficient."; `nodlopen` section line 954 "The `nodlopen` option passed to the linker when building shared objects will mark the resulting object as not available to `dlopen(3)` calls."; line 971 cannot be used for applications relying on `dlopen`; TL;DR table distinction between `-fPIC -shared` (shared library) and `-fPIE -pie` (executable); `noexecstack` section line 999 "If the marking is missing the kernel or the dynamic linker needs to assume the binary might need executable stack". Searching the full text of the guide for `"static librar"`, `"header-only"`, and `"header only"` returned no matches (the guide makes no static vs. header-only distinction).
   Difference from reviewer's verdict: The reviewer grouped `-z,noexecstack` as mandatory for shared libraries, whereas the only statements verified in the guide as directly required for libraries are RELRO and `nodlopen`. For `noexecstack`, only the statement "if the marking is missing, [it assumes] an executable stack might be needed" was verified, so `C71(d)` was scoped strictly to that statement.

### 1.2 Major: Section 3.2 #18, Section 3.5 Third Item

1. Section: Section 3.2 #18, Section 3.5 third item
2. Reviewer verdict: Partial match, Major
3. Before: 3.2 #18 "Memory-safety roadmap-style document: ... publish mitigation plan"; 3.5 "Because a memory-unsafe language (C++) itself is a subject of CISA concern (C22), a public roadmap determines the trustworthiness of the library."
4. After: Separated CISA's two cases in 3.5: (1) developing new product lines for critical infrastructure or NCFs in C/C++ when safe alternatives exist (recommendation: develop new product lines in memory-safe languages), and (2) lacking a roadmap for existing products (recommendation: publish a roadmap). Separated the interpretation that a newly written library aligns more closely with (1) and its caveats (non-binding guidance; whether PACS qualifies for critical infrastructure/NCF use and whether safe alternatives are "readily available" under (1) were not evaluated in this research). Recorded "a new C++ implementation may conflict with (1)" as a risk entry, noting that a roadmap serves to communicate mitigations rather than satisfy (1). Revised 3.2 #18 to record the risk entry, language selection rationale, and mitigations. Copied the verbatim text and applicability conditions of both cases into the body of C22.
5. Verified evidence: Re-opened S-14 (`cisa.gov/.../product-security-bad-practices`) and verified: item 1 "The development of new product lines for use in service of critical infrastructure or NCFs in a memory-unsafe language (e.g., C or C++) where readily available alternative memory-safe languages could be used is dangerous"; followed by "For existing products written in memory-unsafe languages, not having a published memory safety roadmap is dangerous"; "Recommended action: ... Software manufacturers should develop new product lines in memory safe languages. For existing products, software manufacturers should publish a memory safety roadmap by the end of 2025"; "This voluntary guidance", "The guidance contained in this document is non-binding".

### 1.3 Partial Matches (7 Items)

| ID | Before | After | Verified Evidence |
|----|--------|-------|-------------------|
| C06 | `-fstrict-flex-arrays=3` performance cell: "no performance mention" | "There is normally no significant performance trade-off for this option" | Verified original sentence in S-01 `-fstrict-flex-arrays` section |
| C22 | "The document does not state legal bindingness and labels it 'Recommended action'"; S-14 publisher CISA | Explicitly stated "non-binding" and "voluntary guidance", publishers CISA and FBI, added distinction between the two sentences and applicability conditions | Original text of S-14: "CISA and the Federal Bureau of Investigation (FBI)—hereafter referred to as the authoring organizations", "non-binding" |
| C24 | Marked (a) as `[verified]` | Downgraded only (a) to `[secondary]` with rationale (under project conventions, a blog is secondary and could not be verified via WG21 primary materials). Kept (b) and (c) unchanged | Confirmed S-51 is a personal blog and S-52 body lacks an adoption statement. Did not open primary materials (meeting minutes), so only downgraded the tier |
| C46 | "Requires a security assessment on every release" | Performed by projects "When the project has made a release"; update frequency is not specified in the original text | Wording of SA-03.01 and SA-03.02 in S-20 checklist |
| C49 | "Aligns with 2021-10 NTIA minimum elements", "based on the 2021 NTIA document" | Cited the document title referenced by FDA ("Framing Software Component Transparency ...", 2021-10) and noted it is a separate document from NTIA "Minimum Elements" (v1.0 2021-07-12) referenced in C33 | Relevant sentence in S-34 PDF; revision history "1.0 July 12, 2021" in S-21 PDF |
| C68 | "... stemming from integer multiplication overflows (CRL-01-005, -007, -013, -014, -006)" | Separated into multiplication overflows (-005, -007, -006), integer truncation (-013), and integer overflow (-014), quoting report titles | Report titles in S-48 |
| C69 | "14 issues (High 2, Low 5, Informational 5, Undetermined 2)", described -14 as "undefined behavior" | Noted internal conflict between 14 issues in the findings table and "Informational 6" (total 15) in the summary table; corrected -14 to title "URL parsing from redirect is incorrect when no path separator is provided" and category Undefined Behavior | S-49 summary table "Informational 6", directly counted 14 entries in the findings table (Informational: 1, 5, 6, 8, 13) |

### 1.4 NIST SSDF Draft (Informational Finding)

1. Section: C61, 4.1
2. Reviewer verdict: Missed fact (Minor)
3. Before: "(whether a subsequent revision exists was not verified)", 4.1 "Latest revision of NIST SSDF: checked only the v1.1 page"
4. After: Added SP 800-218 Rev. 1 Initial Public Draft (SSDF v1.2), published 2025-12-17, comments due 2026-01-30 (closed), noting that the finalized version remains v1.1. Revised the 4.1 row to "whether Rev. 1 has been finalized is unverified". Added the URL to S-54.
5. Verified evidence: Directly opened `csrc.nist.gov/pubs/sp/800/218/r1/ipd` and verified "Date Published: December 17, 2025", "Comments Due: January 30, 2026 (public comment period is CLOSED)", "(Initial Public Draft)".

### 1.5 Additional Minor Findings Applied from Reviewer Feedback

| Section | What Was Changed | Verified Evidence |
|---------|------------------|-------------------|
| 3.1 second item | Because `_GLIBCXX_ASSERTIONS` is defined by default in unoptimized builds, testing the "disabled" configuration requires `-O1` or higher or `_GLIBCXX_NO_ASSERTIONS` | S-09 (C10) |
| C32 | Added control IDs missing from the body (`AC-02.01`, `GV-03.01`, `QA-02.01`, `DO-06.01`, `GV-03.02`, `LE-01.01`, `BR-07.02`) and their levels | S-20 checklist (direct comparison) |
| C20a / 3.2 #15 | Added `CTR54-CPP` title; explicitly named `CTR54` in #15 | `cmu-sei.github.io/.../rules/` list |
| C30 / 3.3 #1 | Added provenance (`*.intoto.jsonl`) requirement for score 10 on Signed-Releases, ignoring auto-generated source-only releases, and no signature verification | Original text of S-18 |
| 3.2 #9 | Distinguished requirement tiers (Badge MUST / SUGGESTED / OSPS L3) | S-19, S-20 |
| 3.2 #10 | Specified requirement tiers (L1/L2/L3), OSV's C/C++ limitations, and absence of vcpkg | S-20, S-25 |
| 3.2 #17 | Marked CRA 5-year support to be read as consumer input data rather than a requirement on this library | C58, C59 |
| 3.3 #2 | Noted Build L2+ is a target choice and SLSA positions L3 for "Most software releases" | S-16 |
| 3.3 #3 | Clarified QA-02.02 applies only when compiled assets exist and C60 is not grounds for public distribution | S-20, full text of S-40 |
| 3.3 #6 | Marked as "(Consumer input data)" and noted FDA recommends security impact assessment to device manufacturers | S-34 |
| 3.3 #10 | Marked as "(Optional artifact, not required by cited guidance)" | S-19, S-20 |
| 3.5 second item | Distinguished NTIA 2021-10 "Framing" from 2021-07 "Minimum Elements" | Same as C49 verification |
| 4.1 | Narrowed to the fact that `"vcpkg"` does not appear in the OSV supported ecosystem list | S-25 supported ecosystems page |

## 2. Unapplied Items and Rationale

1. **Re-verifying primary sources for C24 (a)**: One branch of the reviewer's suggestion (re-verifying via WG21 meeting minutes, etc.) was not taken. I could not pinpoint a specific primary source to open, so I chose the other branch: downgrading the tier.
2. **libc++ ABI options in Section 3.1 second item** (supplementing that ABI-altering checks such as `_LIBCPP_ABI_BOUNDED_ITERATORS` can be enabled when building libc++): Did not include this because I did not read the option names and effects in that section ("ABI options") during this verification. Because the supported macro names were not verified against the primary source, I did not fill them in from memory.
3. **Verification report Section 4 item 5** (`"Under development / Approved for CD"` string on the IEC webstore page): The reviewer also could not determine whether this indicated a revision stage, and I did not re-check that string. Kept C53's "2nd edition schedule unverified" as is.
4. **Reviewer's grouping of `noexecstack` as mandatory for shared libraries**: As noted in 1.1, the only requirements verified directly in the guide for libraries are RELRO and `nodlopen`, so `noexecstack` was scoped to `C71(d)`. The Section 3.1 table cites the guide's primary evidence (`C71 a, b`) and includes `noexecstack` in the "options applied by repository" list (interpretation).
5. **Items judged as Match (e.g., C25, C21)**: No changes made.

## Post-Re-Verification Adjustments (2026-12-06, Main Session)

Fixed two remaining minor items from the re-verification (`v1-r10.md` Section 6) that did not affect the verdicts. No new facts were introduced.

| Location | Before | After | Reason |
|----------|--------|-------|--------|
| 3.4 interpretive matrix CISA row | Activities listed only "Publish roadmap, external C/C++ dependency plan" | Recorded new C++ implementation as a risk entry, and noted publishing a roadmap communicates mitigations | Align with 3.5 third item |
| C61 body | Missing period between two adjacent sentences in the original text | Restored the missing period between the two sentences | Missing period |
