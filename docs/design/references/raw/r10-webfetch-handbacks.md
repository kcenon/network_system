---
doc_id: "NET-GUID-063"
doc_title: "R10 Raw Data: Web Fetch Subagent Reports (Unverified)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "GUID"
---

# R10 Raw Data: Web Fetch Subagent Reports (Unverified)

> Raw report transferred from a web fetch subagent spawned by the R10 investigation (secure development lifecycle).
> The report was delivered to the main session rather than R10, so it is stored here. Date received: 2026-12-06.
> These are unverified agent outputs. Cross-verifiers must not cite this file as primary evidence and must reopen the URLs directly.

---

## Report 1 — SEI CERT C++, IEC 62304, IEC 81001-5-1, FDA OTS Guidance

### 1. SEI CERT C++ Rule List

- The wiki URL https://wiki.sei.cmu.edu/confluence/display/cplusplus/2+Rules redirects (301) to https://cmu-sei.github.io/secure-coding-standards/sei-cert-cpp-coding-standard/rules/ (HTTP 200). No date or version is displayed.
- Categories: from "Rule 01. Declarations and Initialization (DCL)" through "Rule 10. Concurrency (CON)", "Rule 49. Miscellaneous (MSC)", plus the STR category. There is no ARR category.
- CON: from "CON50-CPP. Do not destroy a mutex while it is locked" through "CON56-CPP. Do not speculatively lock a non-recursive mutex that is already owned by the calling thread" (7 rules)
- MEM: from "MEM50-CPP. Do not access freed memory" through "MEM57-CPP. Avoid using default operator new for over-aligned types" (8 rules)
- INT: "INT50-CPP. Do not cast to an out-of-range enumeration value" (only one INT rule)
- EXP: from "EXP50-CPP. Do not depend on the order of evaluation for side effects" through "EXP63-CPP. Do not rely on the value of a moved-from object" (14 rules)
- ERR: from "ERR50-CPP. Do not abruptly terminate the program" through "ERR62-CPP. Detect errors when converting a string to a number" (13 rules)
- CTR: from "CTR50-CPP. Guarantee that container indices and iterators are within the valid range" through "CTR58-CPP. Predicate function objects should not be mutable" (9 rules)

### 2. SEI CERT C++ Edition Notice

- https://wiki.sei.cmu.edu/confluence/display/cplusplus/SEI+CERT+C%2B%2B+Coding+Standard redirects (301) to https://cmu-sei.github.io/secure-coding-standards/sei-cert-cpp-coding-standard/ (HTTP 200).
- "The C++ rules and recommendations in these pages are a work in progress and reflect the current thinking of the secure coding community."
- "The CERT C++ Coding Standard does not currently expose any recommendations."
- Links to the book "CERT C++ Coding Standard, 2016 Edition". No target C++ standard version or last-modified date is displayed. Footer: "© 2026 Carnegie Mellon University".

### 3. IEC 62304

- https://webstore.iec.ch/en/publication/22794 (HTTP 200)
- Title: "IEC 62304:2006+AMD1:2015 CSV". Abstract: "Defines the life cycle requirements for medical device software."
- "This consolidated version consists of the first edition (2006) and its amendment 1 (2015). Therefore, no need to order amendment in addition to this publication."
- Publication date 2015-06-26, edition 1.1, stability date 2028. No notice regarding a new edition.
- https://www.iso.org/standard/38421.html failed to open (HTTP 403).

### 4. IEC 81001-5-1

- https://webstore.iec.ch/en/publication/65944 failed to open (HTTP 404).
- https://www.iso.org/standard/76097.html failed to open (HTTP 403).
- Abstract, scope, edition, and date could not be obtained. Other sources were not attempted.

### 5. FDA OTS Software Guidance

- https://www.fda.gov/regulatory-information/search-fda-guidance-documents/off-shelf-software-use-medical-devices failed to open (HTTP 404). This URL was constructed from the title rather than obtained from a link, so it may be incorrect.
- Because a valid fda.gov URL could not be found, the date and list of required documents could not be obtained.
