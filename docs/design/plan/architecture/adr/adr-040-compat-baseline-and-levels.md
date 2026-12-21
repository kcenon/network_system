---
doc_id: "NET-ADR-024"
doc_title: "ADR-040 Compatibility Baseline and Levels, Classification of Breaking Changes, and Concrete-Class Consumer Strategy"
doc_version: "1.0.0"
doc_date: "2026-12-21"
doc_status: "Released"
project: "network_system"
category: "ADR"
---

# ADR-040 Compatibility Baseline and Levels, Classification of Breaking Changes, and Concrete-Class Consumer Strategy

- Status: Proposed (2026-12-07, Revision 3 — **D5 / Open Question 1 user decision incorporated: concrete-class compatibility adapters confirmed**)
- Difficult to reverse: Yes (public API baseline). Before finalization, complete Pre-Verification `PV-42` and the `ASM-21` header comparison
- Related: `../api-compatibility.md` §1, §4. ADR-042, ADR-043, ADR-045. Requirements API Decisions 4.1, 4.7. Scope document D5

## Context

- Scope document D5's initial recommendation was: "Source compatibility at the public interface (`i_*`) level; consumers depending on concrete classes and Asio types are handled via a migration guide and adapters."
- The compatibility reference is the public header contract and actual consumer usage, not the behavior of the legacy implementation (`meta/plan-conventions.md` §3, Requirements API §0.1).
- Actual consumer usage (R4):
  - The 4 server-side callbacks plus `start(port)` and `stop()` are used by `pacs_system`, `database_server`, and `common_game_server` (`R4-C44`).
  - On the client side, both the observer pattern and individual callbacks are used (`R4-C45`).
  - `pacs_system` directly calls `send`, `close`, `is_connected`, and `id` on `i_session` (`R4-C79`).
  - `pacs_system` receives `i_protocol_client` via `auto`, so it does not show up in name searches (`R4-C45`).
  - Consumers using only interfaces and facades are `messaging_system`, `database_server`, and `common_game_server` (`R4-C99`).
  - Consumers depending on concrete classes are `pacs_system` (`R4-C96`), `file_trans_system` (`R4-C97`), `pacs_bridge` (`R4-C98`), and `monitoring_system` (`R4-C41`, OFF by default).
- Baseline candidates diverge from one another:
  - Facades in `784f226` return `Result<shared_ptr<…>>` (`R4-C38`), whereas three consumers use the return value directly as `shared_ptr`. Those lines are inferred not to compile against `784f226` (`R4-C39`, not actually built).
  - Pinned consumers compile against SHAs other than `784f226`, whose headers could not be opened (`ASM-21`).
- The public include tree and installed tree of `784f226` differ:
  - `messaging_session` resides in the public tree (`include/kcenon/network/detail/session/`) and is included by `session/session.h` (`R4-C95`).
  - `messaging_server`, `messaging_client`, `secure_messaging_client`, and `http_client` reside in `src/internal/` (`R4-C36`, `R4-C37`), but are copied to `include/kcenon/network/internal/` during installation and used as if they were public paths (`R2-C03`).
- The judgment table in Requirements API §2.0 defines breaking changes. Unused public layers (`i_client`, `i_server`, `unified::*`, `protocol::*` factories) are not compatibility targets (`R4-C32`, `ASM-20`).
- Requirements: `REQ-API-01`, `REQ-API-02`, `REQ-API-03`, `REQ-API-06`, `REQ-MIG-06`, `REQ-MIG-07`, `REQ-MIG-10`, `REQ-MIG-11`, `REQ-MIG-14`.

## Options

### Baseline (Decision 4.1)

#### (A) Public headers of `784f226`
- Pros: a single pinned revision; declaration diff tables can be generated mechanically.
- Cons: already mismatches the facade usage of three consumers (`R4-C39`), and may differ from the revisions pinned consumers actually compile against (`ASM-21`).

#### (B) Intersection of consumers' pinned SHAs
- Pros: closer to what pinned consumers actually compile.
- Cons: contents of pinned SHAs could not be inspected (`ASM-21`); unpinned consumers (`R4-C105`) have no baseline; differing facade return types across revisions (`R4-C39`, `R4-C31`) leave the intersection empty.

#### (C) Consumer usage corpus itself
- Pros: matches the verification method of `REQ-API-01` and avoids being tied to unused declarations.
- Cons: the corpus captures only call patterns found during research (e.g., the `auto` case in `R4-C45`, `ASM-20`), leaving public declarations outside the corpus unprotected.

#### (D) Use (A) as the source of declarations and (C) together as the pass criterion
- Pros: the declaration diff table (0 missing members) and corpus compilation (0 modified lines) complement each other.
- Cons: requires an explicit rule where the two diverge (facade return type).

### Concrete Classes and Auxiliary APIs (Decision 4.7)

#### (A) Provide a migration guide only
- Pros: keeps the public surface small and avoids recreating Asio coupling (`R1-C86`) and blocking startup (`R2-C17`) in concrete classes.
- Cons: `file_trans_system` (14 touched files) and `pacs_bridge` (3 files) must modify code (`R4-C100`).

#### (B) Provide thin compatibility adapters exposing only consumer-used methods
- Pros: reduces edits required in those two consumers.
- Cons: adapters must emulate legacy semantics (blocking `secure_messaging_client::start`, `R2-C17`; Asio constructor of `messaging_session`, `R4-C48`); unemulatable parts become same-named functions with different behavior, and names that were under `src/internal/` in the baseline are promoted to public contracts for the first time.

#### (C) Provide adapters marked deprecated from day one
- Pros: combines the convenience of (B) with an explicit removal timeline.
- Cons: carries all the costs of (B), and `pacs_system` compiles with `-Wdeprecated-declarations` disabled (`R4-C45`), so warnings alone do not reach it.

## Decision

### 1. Baseline is (D)

- **Source of declarations**: the D5 subset of `784f226` public headers:
  - `i_network_component`, `i_protocol_client`, `i_protocol_server`, `i_session`, `connection_observer`, `null_connection_observer`, `callback_adapter`, and callback type aliases (`R2-C05`~`R2-C09`).
  - `create_client`/`create_server` names and configuration struct fields of `tcp_facade`, `udp_facade`, `websocket_facade`, and `http_facade` (`R2-C19`, `R2-C20`). Protocol scope follows ADR-025.
  - `Result`, `VoidResult`, `error_info` (`R2-C13`).
  - `messaging_session` (the concrete session located in the public tree, `R4-C95`). Handling is specified in ADR-043 Item 3.
- **Pass criterion**: compilation of the consumer usage corpus (`REQ-API-01`), using the corpus with only facade return-value lines updated per ADR-042's migration guide (`REQ-API-02`).
- When the two conflict, the corpus wins. However, if the corpus requires a declaration absent from the baseline, we do not invent it; instead we judge it using the `ASM-21` comparison results.
- If the `ASM-21` comparison reveals interface declarations in pinned SHAs that differ from `784f226`, we decide per difference whether to add the pinned-SHA declaration to the baseline or cover it in the migration guide, and record the decision as a revision to this ADR.

### 2. Classification of Compatibility Levels

Every public element is assigned one of the following levels (full catalog in `api-compatibility.md` §4).

| Level | Meaning | How Consumers Notice |
|-------|---------|----------------------|
| S0 Unchanged | Declaration and contract are unchanged | N/A |
| S1 Kept with behavioral/contract change | Declaration compiles, but contract or behavior changes | Entry in the behavioral-change catalog (`api-compatibility.md` §11) |
| S2 Deprecated | Declaration and behavior kept, annotated with `[[deprecated]]` and a changelog entry | Compiler warning (changelog only for consumers that suppress warnings) |
| S3 Removed | Not defined in the new module | Compile error; entry in the migration guide |
| Pre-Decision | Element gated on a TLS/protocol design decision point (ADR-025 J-1~J-4). Omitted from the initial release and added additively in a minor release if decided "include" | Compile error; consumers using it remain on the legacy module in the meantime (`api-compatibility.md` §4.5) |

### 3. Allowed Scope of Breaking Changes

- Elements in the D5 subset (Item 1) allow only S0, S1, or S2; S3 is disallowed.
- One exception: `http_facade::create_server` is named in the D5 subset, but the HTTP/1.1 server is Pre-Decision (J-1), so it is classified as "Pre-Decision." Judgment: research identified no consumer calling this function (whether `messaging_system`'s single `http_facade` usage is client or server will be confirmed by the `PV-42` corpus). If a caller is found, omitting it would violate D5, which becomes the trigger for J-1 (`api-compatibility.md` §14 T-11). The TLS design initially proposed keeping the name and returning `operation_not_supported`, but accepted "Pre-Decision" in its rewritten §19 (Revision 2). Judgment: omitting the name surfaces any caller during corpus compilation before the initial release and avoids shipping a permanently failing public entry point and its config struct (spirit of `REQ-SEC-08`, `REQ-API-14`). Adding it later is additive and non-breaking either way. Details in `api-compatibility.md` §4.5.
- Among S1 changes, anything classified as "breaking" in Requirements API §2.0 is disallowed (e.g., removing send-serialization guarantees, changing callback thread rules, or making public functions throw exceptions).
- Elements outside the D5 subset (concrete classes, the rest of `internal/` and `detail/`, unified APIs, unused layers) allow S2 or S3, provided each has an entry in the migration guide (`REQ-MIG-06`).
- Adding members to interfaces is permitted only as virtual functions with default implementations (`REQ-API-03`). The default implementation returns an "unsupported" error (ADR-048) or performs a no-op.
- After the initial release of the new module, any release containing a change classified as "breaking" in Requirements API §2.0 bumps the major version (`REQ-MIG-10`). This is not limited to S1: changing existing public function signatures, adding pure virtual functions to interfaces, moving public header paths, and removing public names (S3) all require a major version bump. Judgment: although the §2.0 table has no explicit removal row, name removal breaks source compatibility at least as severely as a signature change. S1 items in the initial release are announced via the behavioral-change catalog.
- The initial release's major version aligns with the inline namespace name (provisional `abi`, bumped per generation on major/ABI changes, ADR-045 Item 1) and `KCENON_NETWORK_GENERATION` in the version macro table. The legacy module's vcpkg port version is 0.1.1 (`R4-C83`), so the initial release containing breaking changes relative to the legacy module also has a higher major version. Judgment: because the package name differs (ADR-045 Item 3), version comparison arises once when consumers update their discovery line.

### 4. Concrete-Class Consumers Use (C) Deprecated Compatibility Adapters + Migration Guide (Confirmed 2026-12-07 per D5 / Open Question 1)

- **User Decision (D5, Open Question 1)**: Rather than the initial recommendation ((A) migration guide only), **provide compatibility adapters not only for public interfaces (`i_*`) but also for existing concrete classes (`messaging_server`, `messaging_client`, `secure_messaging_client`, `http_client`, `messaging_udp_client`, etc.)** (Level S2 deprecated adapters paired with a migration guide).
- Adapter scope and constraints:
  - Provide thin compatibility adapters delegating consumer-used methods (`start_server`, `send_packet`, `stop_client`, `http_client`'s `get`/`post`/`put`/`del`/`head`/`patch`, etc.) onto the new runtime and facades.
  - When `verify_cert=false`, `secure_messaging_client(id, verify_cert)` internally delegates to `tls_client_context::insecure_no_verification`, emitting a warning log and incrementing counter `SC-74` (preserving `D10` and `ADR-022` consistency).
  - Constructors directly exposing Asio sockets (the Asio socket constructor of `messaging_session`, `start_session`), `network_system::initialize`/`shutdown`, and unused `unified_*` layers are structurally incompatible with the Asio-removal principle (`REQ-API-04`, `REQ-TST-07`) and are therefore classified as S3 (Removed) with migration-guide coverage.
  - QUIC classes remain "Pre-Decision" (J-3) per the `D2` confirmation.
  - `messaging_session` remains S2 as before (ADR-043 Item 3).
  - Legacy semantics that adapters cannot emulate (e.g., blocking startup `R2-C17`, callback threading changes) are documented in the behavioral-change catalog (`api-compatibility.md` §11) and deprecation notes.
- Handling of `integration::thread_pool_interface` is defined in ADR-047.

### 5. Judgment: The Public/Internal Boundary Follows the Baseline Include Tree

- Declarations located under `include/` in `784f226` are evaluated for retention; declarations installed from `src/internal/` are not retained as public contracts by default.
- Rationale: elevating declarations that the baseline author themselves moved under `internal/` into a public contract would mean the new module is inventing that contract for the first time, which is ungrounded new work (`meta/plan-conventions.md` §6 item 1).

## Satisfied Requirements and Remaining Tensions

| Requirement | Judgment |
|-------------|----------|
| `REQ-API-01` | Satisfied (direction). Sets corpus compilation as the pass criterion (Item 1) |
| `REQ-API-02` | Satisfied (direction). Facade return type is governed by ADR-042 |
| `REQ-API-03` | Satisfied (Item 3: "only as virtual functions with default implementations") |
| `REQ-API-06` | Satisfied (via ADR-043 Item 3) |
| `REQ-MIG-06` | Satisfied (Item 4 migration guide; every row must have a corresponding mapping) |
| `REQ-MIG-10` | Satisfied (Item 3: post-initial releases containing any §2.0 "breaking" change bump the major version, not just S1; initial release major version is higher than the legacy module; per-release check is `TST-API-12`) |
| `REQ-MIG-11` | Tension (S2 definition; for consumers that suppress warnings such as `pacs_system`, only the changelog reaches them) |
| `REQ-MIG-14` | Satisfied (uses the Item 1 pass criterion directly) |
| D5 | Tension (original Item 4 note: guide without adapters; revisit if user defines the D5 adapter as concrete-class adapters — resolved by Revision 3 user decision in Item 4) |

## Consequences (Obligations and Constraints)

1. The consumer usage corpus and declaration diff table are mandatory checks for public header changes (`REQ-MIG-14`). The corpus includes `pacs_system`'s `auto` call pattern (`R4-C45`).
2. Every public element in the `api-compatibility.md` §4 table has a level assigned from S0~S3 (or Pre-Decision). The initial release does not ship if any row is blank.
3. The migration guide provides a mapping for every row in Appendix A and every S2/S3 element.
4. After the initial release, any change classified as "breaking" in Requirements API §2.0 (S1, signature change, adding pure virtual functions, moving header paths, removing public names) bumps the major version.

## Cost of Reversal

High. The baseline defines the catalog of public declarations. Adding a declaration to the baseline after the initial release is additive (low cost), but reviving a declaration already removed as S3 requires redefining its semantics. Changing Item 4 (no adapters) to (B) is medium cost: additive, but requires defining emulated semantics.

## Pre-Verification

- `ASM-21` verification task (comparing `interfaces/` and `facade/` headers across the five pinned SHAs). Any differences trigger a revision to Item 1.
- `PV-42` corpus construction and compiling both options (shared work with ADR-042). What this ADR checks: whether the corpus include list requires any headers outside the Item 1 D5 subset; if so, re-evaluate those headers' levels (S0~S3).

## Conditions for Re-evaluation

- When the user defines the D5 "adapter" as concrete-class compatibility adapters (Requirements API §5.4 item 1).
- When `ASM-20` is falsified and consumers outside the research scope are discovered.
- When the `ASM-21` comparison shows pinned SHAs have different interfaces.

## Revision History

- Revision 1 (2026-12-06): Added the "Pre-Decision" level to align with TLS/protocol design §16 item 16 and moved `http_facade::create_server` and QUIC classes to that level.
- Revision 2 (2026-12-06): Added the rationale for keeping the HTTP server at "Pre-Decision" in Item 3; TLS design accepted this. Aligned `secure_messaging_client` removal with TLS design.
- Revision 3 (2026-12-06): Strict traceability left `REQ-MIG-10` as "Item 3 rule" (tension) because the requirement covers all §2.0 "breaking" changes while Item 3 mentioned only S1. Expanded Item 3 and Consequences Item 4 to all §2.0 "breaking" changes plus public name removal, tied the initial release's major version to the inline namespace, and updated the requirement table judgment to "Satisfied." Handed off to requirements whether to add an explicit removal row to the §2.0 table.
