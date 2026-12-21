---
doc_id: "NET-QUAL-001"
doc_title: "Cross-Verification Protocol (Conservative Posture)"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "QUAL"
---

# Cross-Verification Protocol (Conservative Posture)

This protocol was established before inspecting the research outputs. It applies to both research verification (`reviews/v1-research/`) and plan verification (`reviews/v2-plan/`).

## 1. Principles

1. **Independence** — The verifier works in a separate context from the author, inspecting only the documents and their cited evidence without receiving the author's summaries or conclusions.
2. **Evidence Re-Verification** — The verifier directly re-opens the cited evidence (source lines, URLs) for each claim rather than trusting the author's confirmation tag.
3. **Conservative Ruling** — If the evidence cannot be opened or does not support the claim, downgrade the claim to `[Unverified]`. Unverified claims must not be used as evidence in subsequent design or planning.
4. **Do Not Fabricate Missing Facts** — The verifier proposes a correction only when directly supported by found evidence. Never revise a claim based on speculation.

## 2. Verification Scope

| Claim Type | Verification Scope |
|------------|--------------------|
| Versions, dates, numeric figures, CVE IDs, RFC section numbers, licenses | 100% |
| Security requirements (`MUST`/`SHOULD` citations), thread-safety rules, API semantics | 100% |
| Negative existence claims (e.g., "`thread_system` has no timer") | 100%; verifier independently re-searches |
| Source line numbers, usage counts | 100% for items feeding design decisions; sample of at least 10 per document for the rest |
| General statements | 100% for claims cited in Design Implications; sampled for the rest |

The "Design Implications" section is audited separately: verify whether each implication logically follows from its cited claims without over-generalization.

## 3. Verdicts

| Verdict | Meaning | Action |
|---------|---------|--------|
| Match | Evidence directly supports the claim | None |
| Partial Match | Core meaning holds, but figures, conditions, or scope diverge | Correct the document |
| Mismatch | Evidence differs from or contradicts the claim | Correct the document and re-evaluate all implications relying on this claim |
| Unverifiable | Evidence cannot be opened or does not contain the stated content | Downgrade to `[Unverified]` and move to the "Unverified Items" section |

## 4. Severity

| Severity | Criteria |
|----------|----------|
| Blocking | Leaving it uncorrected would invalidate a design decision or security requirement |
| Major | Affects schedule, scope, or risk assessment of the plan |
| Minor | Notation, 1-2 line number offsets, or details with no impact on conclusions |

## 5. Procedure and Bounds

1. Single full verification pass — The verifier audits the entire document according to the scope above and produces a per-claim verdict table.
2. Corrections — Apply fixes for Blocking and Major findings to the document and log what changed and how in `corrections.md`.
3. Single narrow re-verification pass — Re-check only the items flagged Blocking or Major. Do not expand into new scope.
4. Any item still unresolved after re-verification is downgraded to `[Unverified]` and recorded under "Remaining Limitations". Stop iterating.

## 6. Additional Checks for Plan Verification

Beyond factual auditing, plan documents (`03_`~`07_`) are checked for:

- **Evidence Traceability** — Does every requirement and architecture decision cite research claim IDs? Does any decision rely on an unverified claim?
- **Omissions** — Were any risks or requirements surfaced in research omitted from the plan?
- **Internal Contradictions** — Are there conflicting decisions across documents or within a single document?
- **Optimism Bias** — Are there unsupported optimistic assumptions in schedule, scope, performance, or compatibility? Are the risks of replacing a battle-tested component (Asio) with an in-house implementation adequately accounted for?
- **Verifiability** — Are phase exit criteria stated in observable, pass/fail terms?
- **Reversibility** — Is there a concrete fallback path if a phase fails?
