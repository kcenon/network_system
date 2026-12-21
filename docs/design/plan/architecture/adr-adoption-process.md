---
doc_id: "NET-ADR-035"
doc_title: "ADR Adoption Process (`WBS-0.4`, `ISS-007`)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR Adoption Process (`WBS-0.4`, `ISS-007`)

> **Status**: Confirmed (2026-12-07)  
> **Basis**: [`wbs.md`](../execution/wbs.md) `WBS-0.4`, [`roadmap.md`](../execution/roadmap.md) §§2.1, 4, 6, Second Verification Judgment J11 (`RISK-20`, `RISK-71`).

## 1. Purpose and Scope

This document defines the formal process for transitioning all ADRs under `docs/plan/architecture/adr/` (`ADR-001`–`ADR-050` and any future `ADR-028+` created by `J-1`–`J-4` decisions) from **`Proposed` → `Accepted`**, or returning them to the design owner based on pre-verification (PV) results.

## 2. ADR Adoption Criteria (Four Mandatory Requirements)

No ADR may be changed to `Accepted` status until **all four** of the following requirements are met:

| Requirement | Verification Item | Basis and Evidence |
|---|---|---|
| (1) Pre-verification (PV) complete | All `PV-*` items specified in the ADR's "Pre-Verification" section have been executed and result reports recorded in the repository | `docs/plan/execution/pv-reports/pv-nn.md` and associated test logs |
| (2) No decision-reversing outcome | Confirmed that none of the "Decision-Reversing Outcome" conditions in each PV were triggered | Verdict table in the PV result report (`PASS` / `NO-REVERSAL`) |
| (3) Dependent user decisions confirmed | All scope decisions (`D1`–`D11`), security decisions (`U-1`–`U-14`), and open requirement questions on which the ADR depends are confirmed | [`scope.md`](../charter/scope.md), [`security-plan.md`](../security/security-plan.md), [`index.md`](../requirements/index.md) |
| (4) Independent reviewer sign-off (Judgment J11) | Approval sign-off from at least one independent reviewer who did not participate in authoring the ADR or related design documents | Git PR review approval record and sign-off in the adoption table below |

## 3. Authority and Recording Locations

- **Transition authority**: The architecture owner (ADR owner) submits a PR satisfying requirements (1)–(3) and merges it to `main` after obtaining approval from at least one independent reviewer (requirement (4)).
- **Recording locations**:
  1. Top metadata of each ADR file: `- Status: Accepted (YYYY-MM-DD, Reviewer: <name/handle>, Basis PV: PV-nn)`
  2. Batch recording by bundle (`WBS-0.5`, `0.6`, `0.7`, `0.8`, `0.94`) in §5 **ADR Adoption Status by Bundle** of this document
  3. Gate passage records (`P-2`, `P-3`, `P-4`) in [`roadmap.md`](../execution/roadmap.md)

## 4. Rollback Path on Decision-Reversing Outcome

If executing a PV produces a "Decision-Reversing Outcome":

1. Keep the ADR's status at **`Proposed`** (never promote it to `Accepted`).
2. Record the empirical evidence and reversal reason in the PV report, and re-open affected ADRs and WBS items according to the "ADRs and Tasks Re-opened When Results Reverse a Decision" table in [`roadmap.md`](../execution/roadmap.md) §6.2.
3. The design owner authors a revised ADR (with a new revision number) using an alternative option, executes any additional PVs required for the revised premises, and passes all four requirements in §2 again.
4. Implementation phases (Phases 1–4) that depend on the ADR are held until the ADR reaches `Accepted`.

## 5. ADR Adoption Status by Bundle

| Bundle | WBS | Target ADRs | Prerequisite PV / Decisions | Status |
|---|---|---|---|---|
| Bundle A (Hard-to-reverse runtime) | `WBS-0.5` | `ADR-001`, `002`, `003`, `005`, `009`, `010`, `011` | `PV-01`–`06`, `09`, `13`–`15`, `WBS-0.91`, `0.96` | Pending |
| Bundle B (Remaining runtime) | `WBS-0.6` | `ADR-004`, `006`, `007`, `008`, `012` | `PV-07`, `08`, `10`, `11`, `12` | Pending |
| Bundle C (TLS) | `WBS-0.7` | `ADR-020`, `021`, `022`, `023`, `027` | `PV-20`–`27`, `31`, `33`–`36`, `U-1`, `U-3` | Pending |
| Bundle C2 (Protocols) | `WBS-0.94` | `ADR-024`, `025`, `026` | `PV-32`, `U-8` | Pending |
| Bundle D (Compatibility & public API) | `WBS-0.8` | `ADR-040`–`050` | `PV-40`–`52`, `WBS-0.92` | Pending |
