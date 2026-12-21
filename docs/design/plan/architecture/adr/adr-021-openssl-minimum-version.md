---
doc_id: "NET-ADR-016"
doc_title: "ADR-021 Minimum OpenSSL Version and Cross-Version Branching Strategy"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-021 Minimum OpenSSL Version and Cross-Version Branching Strategy

- Status: Proposed (2026-12-06)
- Hard to reverse: No. However, the minimum version is exposed in distribution and packaging (`REQ-BLD-12`) and depends on the user decision for D3 in the scope document (`ASM-55`)
- Related: `tls-and-protocols.md` §3.4. ADR-020, ADR-022, ADR-025
- Inputs: `DC-02`, Scope Document D3

## Context

- OpenSSL's supported versions are limited to 4.1 (until 2027-11-23), 4.0 (until 2027-05-14), and 3.5 LTS (until 2030-04-08). Versions 3.0 and 1.1.1 are EOL (`R7-C83`). The next LTS after 3.5 arrives two years later, and starting with 5.0 (2027-10), major releases ship every two years; non-LTS releases are supported for 13 months (`R7-C85`).
- The existing build uses an override pinned to 3.4.1 (`R2-C80`), which is outside the support window (`GAP-TLS-08`).
- Differences across versions:
  - In 4.0, `SSL_set1_host` and `SSL_add1_host` are deprecated. Their replacements (`SSL_set1_dnsname`, `SSL_add1_dnsname`, `SSL_set1_ipaddr`, `SSL_add1_ipaddr`) are absent from 3.5 documentation (`R7-C125`, `ASM-46`).
  - In 4.0, version-specific methods, ENGINE, and SSLv3 were removed (`R7-C86`), along with `ERR_get_state` and related APIs (`R7-C52`).
  - Starting in 4.0, `SSL_get_error` no longer relies on the error queue (`R7-C124`).
  - 4.0 adds TLS 1.2 FFDHE negotiation (`R7-C135`), whereas RFC 10015 marks it MUST NOT (`R7-C70`).
  - DTLS 1.3 and listener-based DTLS support start in 4.1 (`R7-C87`, `R7-C98`). `DTLSv1_listen` does not support DTLS 1.3 (`R7-C126`).
  - Server QUIC and the third-party QUIC TLS API start in 3.5 (`R7-C89`, `R7-C90`).
  - The `enable-sslkeylog` build option starts in 3.5 (`R7-C123`).
  - Starting in 3.5, default key-exchange groups prioritize hybrid post-quantum (PQ) groups (`R7-C82`).
- API and ABI compatibility are guaranteed within the same MAJOR release (`R7-C85`).
- Requirements: `REQ-TLS-30` (supported versions only; configure failure below minimum version), `REQ-TLS-31` (build without deprecation warnings and deliver identical security behavior across all supported versions), `REQ-BLD-12`.

## Options

### (a) 3.5 floor; absorb 4.x differences in one compile-time compatibility module
- Benefits: Accepts the longest-supported release (2030-04-08, `R7-C83`), giving the broadest compatibility with distro packages. Includes server QUIC and the third-party QUIC API (`R7-C89`, `R7-C90`).
- Trade-offs: Requires version-branching code. DTLS 1.3 can be enabled only on 4.1+.

### (b) 4.0 floor
- Benefits: Fewer branches (hostname API, error queue).
- Trade-offs: 4.0 reaches EOL on 2027-05-14 (`R7-C83`), forcing rapid floor bumps to 4.1 and then 5.0. Cannot build in distribution environments that ship only 3.5.

### (c) 4.1 floor
- Benefits: Uses DTLS 1.3 and listeners without version branching.
- Trade-offs: Reaches EOL on 2027-11-23 (`R7-C83`); shares option (b)'s drawback to a greater degree.

### (d) Use only 3.5 APIs with no version branching
- Trade-offs: `SSL_set1_host` triggers deprecation warnings on 4.x (`R7-C125`), violating `REQ-TLS-31` (building with warnings as errors). Rejected.

### (e) Runtime version detection branching
- Benefits: A single binary runs across multiple versions.
- Trade-offs: ABI compatibility across different MAJOR versions is not guaranteed (`R7-C85` covers only the same MAJOR). Would require supporting mismatched header and library versions. Rejected.

## Decision

Select option (a). This matches the recommendation in Scope Document D3 and requires user confirmation (`ASM-55`).

1. **Minimum version 3.5.** CMake configuration fails if the discovered OpenSSL version is below 3.5 (`REQ-TLS-30`, `REQ-BLD-12`). Versions outside the supported list (e.g., 3.6) emit a warning at configure time, and the supported list is maintained in a single table in the build configuration (judgment: non-LTS versions are supported for only 13 months (`R7-C85`); 3.6.0 was released on 2025-10-01 (`R7-C84`), so its support window has ended. Corrected in Revision 4; the original wording stated "3.6 was released around the same time as 4.0", which conflicted with `R7-C84`).
2. **Branch in one place.** Calls that differ across versions live solely in a single file `ossl_compat` (illustrative name). No other file may inspect `OPENSSL_VERSION_NUMBER` (audit check). Current branch targets:

   | Item | 3.5 | 4.0+ | Evidence |
   |------|-----|------|----------|
   | Expected hostname/IP setup | `SSL_set1_host` | `SSL_set1_dnsname`, `SSL_set1_ipaddr` | `R7-C125`, `ASM-46` |
   | Error queue clearing | Required | Unnecessary but harmless; kept (ADR-020 Item 2) | `R7-C50`, `R7-C124` |
   | Protocol method | `TLS_method` family + min/max version | Same (fixed-version methods removed in 4.0) | `R7-C78`, `R7-C86` |
   | DTLS 1.3 server | Unavailable | `SSL_new_listener` on 4.1+ | `R7-C98`, `R7-C126` |
   | TLS 1.2 FFDHE | Blocked by cipher list | Same; test that cipher list blocks 4.0's new negotiation | `R7-C135`, `REQ-TLS-25` |

3. **Compile-time branching.** Branches are selected by header version at build time. At runtime, if the linked library's MAJOR differs from the header's MAJOR or its MINOR is lower, TLS context creation returns an error. Judgment: compatibility is documented only within the same MAJOR (`R7-C85`).
4. **Identical security behavior.** ADR-022's policy compiler must produce version-independent outcomes. The same security test suite (`REQ-TLS-15`–`18`, `23`–`25`) runs against every supported version (`REQ-TLS-31`). Settings whose OpenSSL defaults vary across versions (security level, compression, `SSL_MODE_AUTO_RETRY`, legacy server connect option) are configured explicitly rather than relying on defaults (ADR-022).
5. **CI matrix.** For every version in the supported list (currently 3.5, 4.0, 4.1), CI builds with deprecation warnings treated as errors and runs the TLS test suite. EOL versions are removed from the matrix, and new versions are added after release. Updating the supported-version list is owned by the security plan's operational control (advisory tracking).
6. **Use version defaults for key-exchange groups.** OpenSSL 3.5+ prioritizes hybrid PQ groups (`R7-C82`). Judgment: pinning the group list in this library would miss default improvements in newer versions. Instead, tests record the negotiated group for each version.

Rationale:
- Only option (a) provides support through 2030 while covering both 3.5-only environments and 4.x environments, at the cost of the five rows in the branch table above.
- Centralizing version branches in one file gives a single place to update and test when versions change, and `REQ-TLS-31` ("identical security behavior") can be verified by comparing policy compiler outputs rather than proving each version independently.

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-TLS-30`, `REQ-BLD-12` | Satisfied (Item 1) |
| `REQ-TLS-31` | Satisfied (Items 2, 4, 5); if `ASM-46` is false, only the branch condition changes |
| `REQ-TLS-39`, `REQ-TLS-40` | Deferred — DTLS 1.3 is unavailable at the 3.5 floor; if DTLS is implemented, 1.2 is the default and 1.3 is enabled on 4.1+ (ADR-025) |
| `REQ-TLS-43` | Decision Point — third-party QUIC API is available on 3.5+; whether to implement QUIC directly is decided in ADR-025 |
| Operations | Tension — OpenSSL 4.0 and 4.1 reach EOL in 2027, requiring annual updates to the CI matrix and branches; revisit the branch table when 5.0 (2027-10) releases |

## Consequences (Obligations and Constraints)

1. Packaging (vcpkg port, installed packages) declares OpenSSL 3.5 as the minimum dependency. Existing ports are out of scope here, but new ports must apply this (handed off to packaging design).
2. `ossl_compat` is the only file allowed to read `OPENSSL_VERSION_NUMBER` (audit check).
3. Runtime version mismatch surfaces as a TLS context creation error. Add a "TLS library version mismatch" error value to the public error enum (handed off to API design).
4. Distribution `libssl` build options (`enable-sslkeylog`) are handled separately from version selection in ADR-027.

## Cost of Reversal

Low. Raising the floor simply deletes rows from the branch table. Lowering the floor below 3.5 is out of the question because earlier versions are EOL.

## Pre-Verification

- `PV-25` Version-branch verification. Build `ossl_compat` with deprecation warnings as errors against OpenSSL 3.5, 4.0, and 4.1 headers. Confirm `SSL_set1_dnsname` is absent in 3.5 (`ASM-46`). Test whether ADR-022's cipher list blocks TLS 1.2 FFDHE negotiation on 4.0.
  - Decision-changing outcomes: if `SSL_set1_dnsname` exists in 3.5, delete that branch row. If the cipher list does not block FFDHE, explicitly pin the group list (revising Item 6).

## Conditions to Revisit

- If the user chooses a different floor in D3 (`ASM-55`).
- When OpenSSL 5.0 releases or the supported-version list changes (`R7-C85`).
- If DTLS 1.3 server support becomes mandatory (evaluate a 4.1 floor).
- If a FIPS-validated module is required (X-09), as the validated version may differ from the floor.

## Revision History

- **Revision 4 (2026-12-06).** Incorporated second cross-validation (`reviews/v2-plan/`, disposition log `arch-sec.md`). V2-A-05: aligned the 3.6 judgment sentence in Item 1 with the cited claim. Decision unchanged.
