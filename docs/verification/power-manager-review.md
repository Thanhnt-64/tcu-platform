# PowerMgr — Developer role review

Date: 2026-11-22, Asia/Saigon. Scope: PWR-SIM-1 engineering draft, reviewed by the delegated Developer role agent after the Customer/Architect discussion. This is a separate AI role review of the author's draft, not acceptance by the real user, an independent automotive assessment, or product verification.

Inputs: [PowerMgr SRS](../swe1/power-manager-requirements.md), [SYS-PWR addendum](../sys2/power-policy-addendum.md), [boundary](../swe1/diagrams/power-boundary.puml), [hold/stop sequence](../swe1/diagrams/power-hold-lifecycle.puml), and the [public discussion](../proposals/power/design-discussion.md).

## Assessment

The draft preserves the important business boundaries: PowerMgr owns canonical input quality and proposed hold policy; LifecycleMgr owns operating mode and the existing five-second software-stop deadline. Supply UNKNOWN is distinct from LOST, the 60-second epoch does not force eligibility under bad quality, and an observed idle decision is not permission to execute sleep. Cached operations cannot recreate an expired grant simply by retrying. No physical board-power function has been assigned to the diagnostic MCU.

Disposition after author revision: suitable for user review as a proposed profile. Findings PWR-REV-001/002/003/005 are clarified at document-review level; their runtime behavior is **NOT VERIFIED**. **Do not call this implementation-ready or baseline-complete.** Resolve PP-002/003/004 before affected implementation/integration. Numeric defaults and restart-OFF behavior still require real-user review under PP-001.

## Findings recorded at initial review

The original findings, severities and requested changes are preserved below for traceability. Their initial state is historical; the current disposition is recorded in the author-revision review that follows.

| ID | Severity / state | Finding and concrete requested change | Evidence / verification |
|---|---|---|---|
| PWR-REV-001 | High, author clarification requested before integration | The SRS names producer/gate generations and ordered revisions, but does not explicitly define rejection of delayed input from a retired generation after resync. UUID/generation identifiers cannot be ordered by numeric or lexical value. Require one authenticated active producer/gate generation selected by resync, reject lower/equal revisions within it as duplicate/obsolete without new effects, and reject packets from retired generations. A disconnect or gate-generation replacement makes the gate UNKNOWN until its current snapshot is synchronized. Old RUNNING must not reopen a newer STOPPING gate or create a new ignition epoch. Exact field/binding rules remain PP-002/003. | Sections 3.2, 4; SWE-PWR-002/008/009/025. Extend VPWR-04/10/13 with queued old-generation events and same-generation out-of-order/duplicate revisions. Clarify that each newly produced ignition sample has a new sample revision even when its value is unchanged. |
| PWR-REV-002 | Medium, author clarification requested | Cached historical outcome and current admission checks need explicit precedence. Authenticate and identify the current Power generation first; an exact retained operation then returns its original outcome plus separately evaluated current token validity, even if its old epoch/gate/TTL is no longer live. Apply deadline/current-epoch admission checks to unknown operations. Changing content/deadline under the same ID is invalid; old Power generation never resurrects. Keep absence of a historical record distinct from proof that an operation never happened. | Sections 4.1 and SWE-PWR-018..022; VPWR-11 should retry an original success after token expiry, after active ignition closes its epoch, after STOPPING, after 120-second record expiry, and after PowerMgr restart. All cases NOT RUN. |
| PWR-REV-003 | Medium, author clarification requested | ListHolds and CLI need an explicit distinction between a safe diagnostic hold identifier and the opaque token used by an owner to mutate its hold. Aggregate status/logs must not expose mutation tokens or credentials; owner-authorized API replies may return the caller's own token. This is compatible with owner authentication and does not require selecting a token encoding now. | Section 4 ListHolds, SWE-PWR-012/028 and SYS-PWR-007; VPWR-15 compares owner API, observer CLI and logs. Authentication and token representation remain PP-003. |
| PWR-REV-004 | Gate, already tracked | Finite count limits do not yet prove bounded total memory. Owner-instance/token-history tables, encoded request lengths, observer queues/counts, log bytes, latency and RSS/CPU allocation are PP-003/004, explicitly open in the SRS. No performance/resource acceptance Pass is supportable yet. | SWE-PWR-008/029, section 6 and PP-003/004. Before code, choose exact finite budgets and rejection/slow-consumer behavior; measure on documented Ubuntu builds. |
| PWR-REV-005 | Confirmed design constraint; retain in tests | Gate UNKNOWN must block acquire/renew and eligibility while source reads remain usable. It must not silently convert a normal owner release into a requirement for RUNNING/source/FRESH eligibility; release is still identity/envelope/resource checked. If the result cache is full, no mutation occurs and the original hold still expires by its prior deadline. | Sections 4/4.1; SWE-PWR-013/016/021/023/031. Extend VPWR-05/11/16 with source/gate outage, release, and a full cache; NOT RUN. |

Review notes do not change requirements by themselves. The reviewed author changes and current disposition are recorded explicitly below.

## Author revision and current disposition

Second reading performed on 2026-11-22 after the author revised the SRS. These dispositions mean the requested external behavior is now stated consistently in the document, not that an implementation or test passed.

| Finding | Document-review disposition | Inspected author revision | Remaining evidence / gate |
|---|---|---|---|
| PWR-REV-001 | Clarified in revised document | Section 3.2 selects active producer/gate generations through authenticated resync, treats generation IDs as unordered identities, drops retired-generation events and non-increasing revisions without effects, and requires a new revision for newly produced equal-value samples. Gate disconnect/replacement becomes UNKNOWN. SWE-PWR-002/004/025 and VPWR-04/10/13 now reflect this rule. | Field/binding/authenticated resync details remain PP-002/003. Delayed/duplicate/restart runtime cases NOT RUN. |
| PWR-REV-002 | Clarified in revised document | Section 4.1 and SWE-PWR-018..020 explicitly order authentication/current Power generation/clock/content checks, exact retained retry lookup, and unknown-operation admission. Historical success is returned with current token validity even after epoch closure or STOPPING/UNKNOWN; old Power generation fails first. VPWR-11/13 exercise those distinctions. | Canonical envelope/content binding and identity mapping remain PP-003. Cache-window/replay/restart runtime cases NOT RUN. |
| PWR-REV-003 | Clarified in revised document | Section 4 ListHolds and owner API rules, SWE-PWR-012/028 and VPWR-15 distinguish public non-authorizing debug hold_id from owner mutation token; aggregate CLI/observers/logs redact token/credentials. | Authentication/authorization and token encoding remain PP-003; disclosure tests NOT RUN. |
| PWR-REV-004 | Open implementation gate retained | PP-003/004 still explicitly require finite owner/history/observer/log/byte budgets, performance targets and actual measurements. The author did not replace this gate with an unsupported performance claim. | Define limits and verify on the documented Ubuntu deployment before affected code/acceptance. No runtime resource measurement performed. |
| PWR-REV-005 | Clarified in revised document | Section 4 and SWE-PWR-016 allow owner release without source/ignition/gate eligibility, retaining identity/envelope/current Power/cache checks. Full cache rejects before effect without extending the existing hold. VPWR-05/11/16 explicitly cover outage and rejected release. | Owner identity, finite history and byte limits remain PP-003/004. Outage/expiry/cache-full runtime cases NOT RUN. |

No additional mandatory contradiction was found in this second reading of the scoped author changes. No globally atomic sleep/stop claim was introduced; actual sleep remains deferred under PP-005. User acceptance is still outstanding under PP-001.

## Planned boundary checks

All checks below are **NOT RUN**; no daemon, IPC stack, test harness or board action was executed by this review.

- Maintain valid OFF samples at the existing one-second cadence when testing the 15-second TTL and 60-second epoch. Without those samples, the three-second stale rule correctly blocks idle first.
- At `now == expires_at`, the hold is ineffective and renewal fails regardless of delayed timer callbacks. Renewal/reacquire never moves the original epoch end.
- At exactly 3000 ms after the last valid ignition reception, the value is STALE; attributable invalid input does not refresh that reception time.
- Replaying exact cached acquire/renew/release replies never changes the current effective-hold count or expiry. An expired historical success is visibly historical.
- Same-generation OFF recovery retains its original epoch; a producer restart invalidates prior input/epoch/tokens and OFF alone provides no fresh budget. Old generation events cannot reverse that reset.
- Lifecycle stop may race with a grant before gate observation, but never waits for its expiry or for PowerMgr to respond. The existing total five-second stop contract remains unchanged.
- Abrupt-loss injection may terminate the scoped workloads before any LOST event; successful cleanup, a final response or physical BBB power control is not implied.

## Review evidence boundary

Performed: read and cross-checked the SRS, proposed system addendum and two PlantUML sources; compared roles, authority labels, expiry/cap rules, retry model and existing signal quality semantics. This review did not run structural/PlantUML tools, product tests, BBB tests, fault injection or benchmarks. Root records final structural tool evidence after integrating the author revision. The complete public role statement is to be retained in the discussion transcript.

## Root structural evidence — 2026-11-22

- `python3 tools/check_specs.py`: PASS, 228 local Markdown links, 337 unique system/software requirement IDs, 17 PlantUML source envelopes across the repository. This checks structure, not requirement correctness or runtime behavior.
- PlantUML 1.2025.2 engine `-checkonly` on the two new PowerMgr sources: exit 0. Fontconfig emitted a cache-directory warning; no syntax error. This is a source syntax check, not hardware or product verification.
- `git diff --check`: PASS after integrating the author clarification. Product tests, fault injection, resource measurements and BBB actions: NOT RUN.
