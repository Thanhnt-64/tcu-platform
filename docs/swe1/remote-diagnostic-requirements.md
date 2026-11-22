# Software Requirements Specification — RemoteDiag Service

Document: SRS-RD-001. Version:1.0 engineering draft. Date:2026-11-22. Owner: `remote-diagnostic-service`. Status: consolidated from user-reviewed scope plus current MCU contract; not implemented, not whole-system baseline. This file supplies the standalone SWE.1 artifact previously missing from the pushed package.

## 1. Purpose, sources and precedence

RemoteDiag bridges ADA execution requests to Diagnostic local or MCU external transport, using synchronous calls, caller-supplied routing/timer configuration and MCU API message assembly. It is **not** the old durable cloud-job service or a UDS client/server business engine.

Sources: user agreements in [diagnostic proposal](../proposals/diagnostic/architecture.md) (local path, ADA configuration owner, synchronous chain, MCU wire matching, Remote chunk assembly/timeout); [ADA SWE.1](ada-requirements.md); [MCU ICD](mcu-interface-contract.md); [local Diagnostic SRS](diagnostic-requirements.md). System parents: [SYS-RD addendum](../sys2/remote-diagnostic-addendum.md). Older proposal paragraphs assigning route-policy decisions or complete-PDU-only forwarding to RemoteDiag are historical; this contract consolidates the later clarifications.

No new generic multi-caller/Ethernet/thread model is selected. DP-015 remains deferred. UDS normative reference is ISO14229-1:2013 where ADA/server interpretation applies; RemoteDiag does not claim to validate UDS protocol semantics on ADA's behalf.

## 2. Responsibility boundary

| Owner | Responsibility |
|---|---|
| ADA |Validate request/response, resolve ECU/network/session/operation policy, acquire/renew/release MCU PN, choose timer configuration and functional completion rules, return final tester result |
| RemoteDiag |Validate execution/API envelope, select supplied route, pack MCU calls, run configured waits, check chunk integrity, assemble response bytes, return complete/partial/error information |
| Local Diagnostic |Current ECU UDS server business, including supported DID/DTC/dynamic definition profile |
| MCU |PN resource state; CAN/ISO-TP; wire source matching; complete-PDU delivery through bounded API chunks |

RemoteDiag may check that supplied route is supported by current backend capabilities. It must not re-resolve business ECU/network mapping from a second independent table, silently change target, enter extended session, schedule TesterPresent, release ADA's PN or retry an ECU request on its own.

## 3. Semantic input/output

### 3.1 ADA input

Authenticated caller/request identity; LOCAL or EXTERNAL route for physical access, or explicit ADA-resolved local and/or external branch directives for a supported mixed functional plan; logical target/group and source constraints; pinned profile/config revision; raw UDS request bytes; addressing; selected channel/branch configuration and delegated PN tokens for external route; timer profile and caller deadline; declared receive directive and result capacity.

This is **execution configuration ADA derives**, not extra CAN/PN fields required from the tester. Per-branch details use the [MCU ICD](mcu-interface-contract.md); local route omits irrelevant CAN fields. Unknown/inconsistent configuration fails before dispatch. Authenticated caller context is not trusted solely from text in the request.

### 3.2 Synchronous result to ADA

Return request identity and complete response entries with backend source identity, raw UDS bytes and original receive context; typed route/transport/API errors as applicable. If an assembly is incomplete, return a separately marked partial-data entry with source, response identity, expected total length when known, actual received length/prefix and timeout/failure cause. Never label partial bytes a complete valid UDS response.

A subset of complete functional responder PDUs is distinct from an incomplete PDU prefix. ADA interprets the raw responses and applies operation success/negative/first-positive/collection rules. Remote transport-level OK is not proof of UDS positive response. No public tester lifecycle/progress model, callback stream, durable job store or application result ACK is introduced. For mixed functional plans RemoteDiag dispatches only the supplied branches and preserves branch-specific results/errors; it does not discover membership or choose completion policy. A failure after another branch dispatched is an explicit partial-dispatch outcome, not rollback or proof no ECU acted.

Exact ADA–Remote method signatures/continuation behavior are a SWE.2/interface gate under DP-009. They must preserve synchronous semantics and allow ADA to validate an intermediate NRC78 and continue an existing receive context without retransmitting the main request. Do not solve this by having RemoteDiag parse NRC or inventing an asynchronous tester API.

## 4. Requirements and planned scenarios

| ID | Software requirement | Source / parent | Verification intent |
|---|---|---|---|
| SWE-RD-001 |Accept only authorized ADA invocation and valid execution envelope/configuration; reject missing/invalid route, channel, revision or bounds before any downstream send |User/API safety;SYS-RD-001 |VRD-01 |
| SWE-RD-002 |Use ADA-resolved LOCAL/EXTERNAL target/configuration, not an independent business routing decision; never silently substitute channel/ECU/session |User ownership;SYS-RD-001 |VRD-01/02 |
| SWE-RD-003 |LOCAL forwards raw request through local Diagnostic synchronous API and returns its response/source without MCU PN/CAN operation |User local agreement;SYS-RD-002 |VRD-02 |
| SWE-RD-004 |EXTERNAL encodes MCU Begin configuration using supplied target/group, bus branches, addressing, PN delegation and pinned profile; unsupported backend capability fails before TX |User external route;SYS-RD-003 |VRD-03 |
| SWE-RD-005 |Preserve MCU-provided source/matching metadata; associate API result with current caller/context but do not implement a second on-wire UDS request-ID correlation system |User MCU matching;SYS-RD-003 |VRD-03/04 |
| SWE-RD-006 |Keep ADA–Remote call budget distinct from Remote–MCU operation budgets and ISO-TP/UDS timers. Run waits according selected timer contract using monotonic time |User timer agreement;SYS-RD-004 |VRD-05 |
| SWE-RD-007 |Use confirmed TX/backend timestamps where the selected timer profile requires them, not IPC acceptance; retain perbranch dispatch outcome and uncertainty |MCU ICD;SYS-RD-004 |VRD-05/06 |
| SWE-RD-008 |Clamp Begin/Read/control deadlines to remaining MCU/caller budgets and reserve bounded cleanup/return overhead. Do not start another long blocking read after outer time budget expired |User sync;MCU ICD;SYS-RD-004 |VRD-05/10 |
| SWE-RD-009 |Validate MCU record major/type/length/boot/handle/sequence/source/offset/total/end invariants before copying or allocating. Wrong API metadata is transport/API integrity error, not a fabricated ECU NRC |MCU ICD;SYS-RD-005 |VRD-07 |
| SWE-RD-010 |Assemble ordered API chunks per MCU response identity/source into at most4095bytes per PDU; API assembly is separate from MCU ISO-TP reassembly. Re-read of identical cursor must not append duplicate bytes |User chunk agreement;SYS-RD-005 |VRD-08 |
| SWE-RD-011 |Advance ACK only after chunk bytes/event context safely accepted into Remote's own bounded result state; retry safe ACK/cursor operations without resending UDS |MCU ICD;SYS-RD-005 |VRD-08 |
| SWE-RD-012 |At response-assembly deadline before completion, return received prefix as incomplete plus timeout, expected/received lengths if known. Never return it as a complete UDS response or replace missing bytes with zeros |User partial agreement;SYS-RD-005 |VRD-09 |
| SWE-RD-013 |Distinguish partial API bytes, MCU ISO-TP reassembly failure (possibly no bytes), and partial functional response collection. Absence of an ECU response is not itself an invented NRC or guaranteed missing record |User/MCU ICD;SYS-RD-005 |VRD-04/09 |
| SWE-RD-014 |Preserve complete UDS bytes unchanged for ADA validation, including wrong-DID response or NRC78; do not classify positive/NRC/final or automatically adjust P2* from payload |User ADA validation;SYS-RD-001/005 |VRD-04 |
| SWE-RD-015 |Interpret NO_DATA as bounded read outcome, END_PDU as one PDU boundary and TERMINAL/END_OF_STREAM as backend resource events per MCU ICD; none alone means ECU diagnostic success |MCU ICD;SYS-RD-005 |VRD-08/09 |
| SWE-RD-016 |Report MCU/kernel/network/local-backend errors with distinct origin/cause to ADA; no synthetic7F SID NRC for transport or storage fault |User error agreement;SYS-RD-006 |VRD-06/09 |
| SWE-RD-017 |Never automatically reissue main UDS after response timeout, Begin reply loss or backend restart. Use stable MCU operation identity/query/retry-same-Begin contract only for reply reconciliation |User retry limit;MCU ICD;SYS-RD-006 |VRD-06/10 |
| SWE-RD-018 |End MCU contexts through bounded Close/Cancel and respect guard/reuse semantics; Close only after needed bytes copied. Cleanup cannot block ADA return indefinitely; uncertain cleanup remains explicit and has backend lifetime bound |MCU ICD;SYS-RD-006 |VRD-10 |
| SWE-RD-019 |Do not acquire/renew/release ADA-owned PN, switch sessions or originate maintenance without ADA request. Ordinary10/3E requests forwarded under supplied configuration are supported, not self-scheduled |User owner agreement;SYS-RD-001 |VRD-11 |
| SWE-RD-020 |On MCU boot/profile/context invalidation reject stale chunks/handles, preserve only known result/prefix safely, report interruption and do not mix old bytes with a new transfer |MCU ICD;SYS-RD-006 |VRD-10 |
| SWE-RD-021 |Enforce finite assembly/result buffers, descriptors and caller limits. On result capacity exhaustion return explicit platform failure/incomplete outcome without silent truncation or unbounded allocation |SYS-RD-007 |VRD-07/12 |
| SWE-RD-022 |Support one ADA execution context at a time for current slice; do not require generic multiclient/Ethernet concurrency or prescribe threads to satisfy this spec |User deferred concern;SYS-RD-007 |VRD-12 |
| SWE-RD-023 |Do not expose credential/lease secrets in logs; record bounded request/transfer/source/error/timer metadata to diagnose failure without adding required public progress API |System security intent;SYS-RD-007 |VRD-11/12 |
| SWE-RD-024 |Keep source/field definitions and failure behavior aligned with versioned MCU/local Diagnostic contracts. Profile changes cannot silently reinterpret an active response buffer or cause retransmission |SYS-RD-001/007 |VRD-07/10 |

## 5. Buffer and timeout contracts

Selected receiver limits derive from MCU-SIM-1: PDU1..4095bytes, API DATA≤256bytes, at most8 configured source ECUs in an external plan. Remote result/assembly working set must have declared finite limit before coding (reference64KiB payload/32complete PDUs, separate from MCU credit). If a binding cannot return that result in one envelope, choose an explicit smaller receive batch/result limit or compatible binding in SWE.2; do not exceed its encoded-message bound or silently truncate. A physical response4095bytes must be representable in the chosen first binding.

Two budget agreements remain distinct. Outer ADA deadline includes the execution segments selected by ADA; Remote–MCU Begin/Read/control bounds follow ICD (Begin≤5s, Readwait≤1s, Close/Cancel≤100ms, overhead reserved). A read's expiration does not automatically mean UDS timeout: Remote uses its selected overall/assembly timer contract. The MCU's30s ceiling is resource lifetime, not a command to keep ADA waiting30s.

For configured assembly timeout while a chunk/PDU is incomplete, retain only verified prefix already copied, report timeout and initiate bounded cancellation/close as appropriate. Never renew response timer merely because another chunk arrived unless timer type explicitly specifies a separate inter-chunk timer. No competing duplicated timer silently decides request outcome. Precise initial/pending/inter-chunk/functional timing and continuation rules remain DP-009/005; implementation of those policies is gated, not falsely complete.

## 6. Selected verification cases

All scenarios NOT RUN. Fixtures may substitute API endpoints for component verification; CAN/ISO-TP integration uses actual vcan traffic and separate ECU simulators.

| Case | Input / action | Expected observation |
|---|---|---|
| VRD-01 |External request missing channel/profile; caller tries override unrelated target |Reject before MCU send; no guessed mapping or ADA policy substitution |
| VRD-02 |LOCAL22F190; local positive/NRC/platform error variants |Only local Diagnostic called; no MCU/network frames; original bytes/error origin returned |
| VRD-03 |A onCAN_1 and C onCAN_2 use same CAN response ID7E8 in configured cases; also an ADA-resolved functional plan including CURRENT_TCU and externalA |MCU invocation selects correct bus/source; mixed plan invokes local once plus only specified external branches; source/branch errors preserved without new policy |
| VRD-04 |Functional raw responses B then A, including7F2278 and wrong echoed DID |No source reorder/collapse or Remote semantic success/negative classification; ADA receives raw data |
| VRD-05 |MCU admits command then delays TX; separate short/long ADA-provided timer configurations |Wait follows chosen start marker and budget, not one hardcoded timer; wait never overrides earlier caller deadline |
| VRD-06 |Drop Begin reply after actual transmit; lose final ECU response; inject MCU transport error |Same operation queried/reconciled, no second request; timeout/error distinct from ECU NRC |
| VRD-07 |Corrupt record total/offset/end/boot/source/length; caller result buffer limit |No invalid write/allocation or silent truncate; integrity/resource failure to ADA |
| VRD-08 |Complete4095PDU delivered as15x256+255; lose one read/ACK reply and retry |Exact4095 reconstruction, no duplicate bytes, ACK only accepted prefix, END_PDU not whole collection end |
| VRD-09 |Timeout after two256byte API chunks of known4095PDU; separately MCU fails before complete ISO-TP; separately one functional responder silent |First case512verified bytes+timeout/incomplete (notsuccess); second typed error/no invented bytes; third ADA policy decides collection outcome |
| VRD-10 |Caller deadline/cancel/MCU restart while pending; late old cursor/context; Close reply lost |Bounded return/cleanup, no auto replay, no old/new byte merge, guard/retention follow ICD |
| VRD-11 |No session/network/maintenance directive; authorized ordinary1003/3E request in separate fixture |No spontaneous side effect; explicit request forwarded; ADA PN lease not released by Remote |
| VRD-12 |Burst invocation while one active context, slow MCU and near buffer limit |Bounded admission/resource behavior, no promise of generic multithread fairness, no secret logs/leaks |

## 7. Traceability and deferred gates

| Parent | Software allocation |
|---|---|
| SYS-RD-001 |SWE-RD-001/002/014/019/024 |
| SYS-RD-002 |SWE-RD-003 |
| SYS-RD-003 |SWE-RD-004/005 |
| SYS-RD-004 |SWE-RD-006..008 |
| SYS-RD-005 |SWE-RD-009..015 |
| SYS-RD-006 |SWE-RD-016..018/020 |
| SYS-RD-007 |SWE-RD-021..024 |

[DP register](../proposals/diagnostic/open-points.md) retains operation-specific functional completion/preparation, ADA request/session scheduling, pending continuation/timer ownership and late-wire limitations. MCU API chunk format/credits are now concretely supplied; that does not close all ADA–Remote interface policy. DP-015 multiclient expansion stays deferred by user, no thread model selected. Old cloud durable-job ownership is not resurrected by this SRS. This file closes the missing standalone artifact; unmeasured runtime/profile feasibility and global diagnostic reconciliation remain honestly separate.

Peer-review result: corrected single-route wording to explicitly preserve ADA-resolved mixed local/external functional branches already in scope. No other mandatory contract mismatch found against current MCU ICD; no software tests run.
