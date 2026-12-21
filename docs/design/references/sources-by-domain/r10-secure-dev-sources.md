---
doc_id: "NET-SECU-006"
doc_title: "R10. Secure Development, Supply Chain, and Regulatory Sources (CISA, SLSA, OSPS, FDA, IEC 62304)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "SECU"
---

# R10. Secure Development, Supply Chain, and Regulatory Sources (CISA, SLSA, OSPS, FDA, IEC 62304)

> **Source Research Document**: [`research/r10-secure-development.md`](../../research/r10-secure-development.md)  
> **First Cross-Verification**: [`reviews/v1-research/v1-r10.md`](../../reviews/v1-research/v1-r10.md)  
> **Scope**: 56 unique source IDs (`S-01` ~ `S-56`), 64 external URLs  
> **Canonical Notice**: This file is a catalog extracted verbatim from the `Sources` section of the source research document. Source IDs (`S-nn`) are numbered independently per research document ([`meta/namespaces.md`](../../meta/namespaces.md) Table 2).

---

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
| S-11 | C++ Core Guidelines | https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines | Stroustrup, Sutter eds. (isocpp) |
| S-12 | The Case for Memory Safe Roadmaps (page and PDF) | https://www.cisa.gov/resources-tools/resources/case-memory-safe-roadmaps , https://www.cisa.gov/sites/default/files/2023-12/The-Case-for-Memory-Safe-Roadmaps-508c.pdf | CISA, NSA, FBI, et al. (joint) |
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
| S-26 | Secure use reference (GitHub Actions) | https://docs.github.com/en/actions/security-for-github-actions/security-guides/security-hardening-for-github-actions (current redirected page) | GitHub |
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
| S-47 | curl security audits | https://curl.se/docs/audits.html | curl Project |
| S-48 | Pentest-Report cURL 08.-09.2016 | https://curl.se/docs/audit/cure53-curl-report-2016.pdf | Cure53 |
| S-49 | cURL Security Assessment (Code Review & Testing Analysis, 2022) | https://curl.se/docs/audit/codereview-2022.pdf | Trail of Bits |
| S-50 | cURL HTTP/3 Components Security Assessment (2024) | https://curl.se/docs/audit/trail-of-bits-http3-report.pdf | Trail of Bits |
| S-51 | Trip report: February 2025 ISO C++ standards meeting (Hagenberg, Austria) | https://herbsutter.com/2025/02/17/trip-report-february-2025-iso-c-standards-meeting-hagenberg-austria/ | Herb Sutter (personal blog, committee member) |
| S-52 | P3471R4 Standard library hardening | https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3471r4.html | ISO C++ Committee (WG21) paper |
| S-53 | Report from the Croydon 2026 ISO C++ Committee meeting (secondary) | https://mpusz.github.io/mp-units/HEAD/blog/2026/03/28/report-from-the-croydon-2026-iso-c-committee-meeting/ | mp-units blog |
| S-54 | NIST SP 800-218 SSDF Version 1.1 | https://csrc.nist.gov/pubs/sp/800/218/final , https://csrc.nist.gov/pubs/sp/800/218/r1/ipd | NIST |
| S-56 | SEI CERT C++ Coding Standard (rule list) | https://cmu-sei.github.io/secure-coding-standards/sei-cert-cpp-coding-standard/rules/ , https://cmu-sei.github.io/secure-coding-standards/sei-cert-cpp-coding-standard/ | Carnegie Mellon University SEI |
| S-55 | Design Specification for the second edition of IEC 62304 | https://assets.iec.ch/public/sc62a/IEC%2062304%20Ed.%202.0%20Design%20Specification.pdf | IEC SC 62A |
