# SWE.1 — Local Diagnostic server v0.1

Date:2026-11-22. Status: **complete engineering draft for review**, not implementation evidence or a user-approved normative baseline. User delegated fixture definition and requested initial22/19(01,02,03)/2C server. Concrete fixture values/limits are selected educational profile `LOCAL-DIAG-1`, not mandated by ISO. Reference ISO14229-1:2013; [catalog and golden vectors](diagnostic-data-catalog.md), [reviewed reference notes](../references/iso14229-1-2013-review.md), [current proposal](../proposals/diagnostic/architecture.md).

Business flow: [PlantUML](diagrams/local-diagnostic.puml); source describes observable handling, not SWE.2 classes/threads.

## 1. Boundary and source allocation

Diagnostic service is the **UDS server for CURRENT_TCU**, invoked by RemoteDiag, no external CAN/ISO-TP or partial-network control. ADA validates tester-facing requests/responses; Diagnostic independently validates protocol input and enforces local catalog/rules before mutation.

Sources: user agreements A-LOCAL/A-IN/A-RESULT in [ADA spec](ada-requirements.md) and local scope decision22/11. Parent intent STK-011/012; new allocation differs from old SYS-DIAG tester-execution/job interpretation. [Scope impact](#scope-impact) explicitly identifies changed allocation; do not call old SYS-DIAG-001..012 direct parents of all local server requirements. Local parent allocation is supplied by [SYS-LD addendum](../sys2/local-diagnostic-addendum.md); remaining cross-package ADA/RemoteDiag/MCU reconciliation remains DP-013, not a missing local-server parent.

## 2. Selected profile

- Supported SIDs:22,19,2C.19 subfunctions01/02/03.2C subfunctions01/03. All other SIDs including10/11/27/3E are unsupported in this first local profile; this does not remove them from future roadmap or external responder profile.
- One default session, no implemented extended-session switch/security unlock. Selected DIDs/DTC/2C operations have no unavailable session/security prerequisite. No S3/TesterPresent engine required to maintain default session.
- Four static DIDs F190/F189/0100/0101; four dynamic-definition slots F300..F303. Catalog values and exact encoding below are authoritative for fixtures.
- One request PDU ≤64bytes; one positive response PDU ≤128bytes (local response buffer capacity).22 at most4 DID occurrences, duplicates counted. Dynamic DID ≤32bytes and8 source-range definitions each, static sources only. No pagination/truncated positive response.
- Semantic HandleRequest input: authenticated caller/context, target CURRENT_TCU, original addressing PHYSICAL/FUNCTIONAL, raw PDU. Result: original context/source plus complete response PDU or explicit response-suppressed disposition. Suppression is an internal routing outcome, not a public lifecycle/progress model or fabricated ECU response. No transport binding/IDL selected here.
- Synchronous handler returns complete local result under configured local-call deadline; proposed processing target ≤100ms after valid call admission with healthy initialized store and one active handler. If underlying service call fails it is a typed platform/backend error, not invented NRC or empty-success. Platform maps it through existing error contract; no automatic replay.

## 3. Requirements and verification

Each ID below is a software requirement for the selected profile. All procedures are planned; no product test is Pass.

| ID | Requirement | Source | Verification |
|---|---|---|---|
| SWE-DIAG-001 | Accept local request only through authorized RemoteDiag/internal test channel; preserve caller/request/source context and reject wrong local target at API boundary before UDS action | A-LOCAL; profile | Unauthorized caller/wrong target sends no mutation |
| SWE-DIAG-002 | Receive original addressing and suppression bit; validate SID then supported-service format/subfunction according applicable ISO rule, without trusting ADA to have already checked | ISO7.5, profile | Unsupported10 returns service-not-supported under physical addressing; supported19 wrong length vs unsupported subfunction distinguished |
| SWE-DIAG-003 | Implement default-only profile and never demand unsupported1003/27 prerequisite for implemented operation | User scope |22/19/2C succeed from startup without setup;10/27 unsupported |
| SWE-DIAG-004 | Build exact positive PDU with service-specific echo/data and complete length; do not return partial positive as successful | ISO10.2/10.6/11.3 | Golden vectors and buffer-size boundaries |
| SWE-DIAG-005 | For supported service invalid request length return applicable13; unsupported SID physical11, unsupported implemented-service subfunction12. Validate supported subfunction before applying its specific format checks; supported-subfunction bit7 is not part of numeric subfunction ID | ISO7.5/8.2.1 |19 04 rejected12;19 01 missing mask rejected13;19 81 FF parsed as sub01+SPRMIB |
| SWE-DIAG-006 | For19/2C SPRMIB=true execute valid operation but suppress its positive PDU; negative responses follow7.5. No blanket suppression of every error | ISO7.5/8.2.1 |2C81 definition changes state without positive;physical malformed1981 emits negative13 |
| SWE-DIAG-007 | Functional NRC11/12/31/7E/7F suppression follows7.5; applicable13 is not silently discarded. If RCRRP78 is ever emitted, final-response rules apply despite normal suppression; this profile does not generate78 in normal healthy synchronous handling | ISO7.5/AnnexA.1 | Functional unsupported SID silent;functional bad supported request format returns13 |
| SWE-DIAG-008 |22 uses catalog encoding/sources, request minimum3bytes and valid DID-pair length; >4DID occurrences returns13 before provider reads | ISO10.2/Table146;profile |22 only/odd trailing bytes/5DIDs rejected;validzero data preserved |
| SWE-DIAG-009 |22 returns supported requested DIDs in request occurrence order; unknown IDs omitted when supported ones exist; duplicate supported IDs produce duplicate records. No supported DID→31; allocated-but-undefined F300..F303 follows the explicit dynamic exception in010 | ISO10.2.1/Figure15 |Mixed FFFF+0100 returns0100;allFFFF→31;0100 twice repeated |
| SWE-DIAG-010 | Any requested allocated F300..F303 slot still undefined yields31 per explicit dynamic clause in Table146 (even mixed with supported static DID); unallocated IDs follow generic unsupported handling. Defined dynamic read uses current source values at one logical request snapshot, ordered stored ranges, not values frozen at define time | ISO10.6;profile |Read F300 before definition→31;change fixture voltage after define→new dynamic value |
| SWE-DIAG-011 | Before response commit, calculate whole22 response length; if >128bytes return14, no truncated records or partial positive | ISO10.2/Table146/Figure15;profile |Four32byte dynamic DIDs require137bytes→7F2214 |
| SWE-DIAG-012 |2C01 validates target allocation F300..F303, static source existence,1-based position,nonzero size and range bounds;0100/0101 require whole scalar (position1,size2/4), ASCII permits bounded byte slices; invalid ranges return31 with no partial mutation | ISO10.6/Table197 |Zero position/size,beyond source length,dynamic source rejected |
| SWE-DIAG-013 |2C01 request is header4bytes plus ≥1 complete4byte range; malformed structure→13. At most8 cumulative ranges/32cumulative result bytes per DID; exceeding capacity→31, retain entire prior definition | ISO10.6.1/Table197;profile |Valid first definition then invalid/overflow append leaves earlier read unchanged |
| SWE-DIAG-014 |Repeated valid2C01 for existing DID appends ordered source definitions atomically; replacing content requires clear then define | ISO10.6.1 |Define VIN first4 then append voltage2;read6bytes in order |
| SWE-DIAG-015 |2C03 accepts length2(clearall) or4(clearspecified). Clear valid dynamic namespace F200..F3FF succeeds even nonexistent; outside namespace→31. Define allocation remains onlyF300..F303 | ISO10.6/Table192/193;profile |Clear F304 positive no-op,clear F190→31,clearall removes slots |
| SWE-DIAG-016 |Dynamic definitions volatile: after service restart all undefined, no cross-restart persistence promise. Static catalog and persistent DTC records not cleared by dynamic clear | Profile |Define/restart/read→31;DTC state retained |
| SWE-DIAG-017 |19 supports exactly01/02/03 (SPRMIB normalized):01/02 length3 and03 length2; other subfunctions→12, malformed supported format→13 | ISO11.3 |1903 no mask positive;1903FF→13;1904→12 |
| SWE-DIAG-018 |19 uses availability09, format01, registered DTC records/status from catalog; effective mask=requestMask&09; selected iff(status&effectiveMask)!=0 | ISO11.3.1.2/.3,AnnexD.4;profile |FF/01/08/02/00 masks match catalog |
| SWE-DIAG-019 |1901 returns59 01 09 01 countMSB countLSB, computed from one consistent DTC-memory view | ISO11.3/Table271 |Masks FF→3,01→2,08→2,00→0 under initial fixture |
| SWE-DIAG-020 |1902 returns59 02 09 then DTC3byte/status1byte records sorted ascending by DTC for deterministic fixture. No match is positive header only | ISO11.3/Table272;profile |FF list3;00/unsupported-bit-only02 header590209 |
| SWE-DIAG-021 |1903 returns59 03 plus actual stored DTC3byte/snapshotRecordNumber records sorted by DTC then record. No status/availability byte or snapshot payload. Empty snapshot store returns5903 | ISO11.3.1.4/Table273 |Initial two records;empty snapshot fixture;04 staysunsupported |
| SWE-DIAG-022 |Own DTC/snapshot state and bounded persistent representation; initial3 catalog DTCs, max4snapshots/DTC,total12. Seed only on explicit first initialization, never silently overwrite corrupt existing state | User storage scope;profile |First start seed;restart retains state;corrupt store→NOT_READY not zero-DTCsuccess |
| SWE-DIAG-023 |Authorized test injection can atomically set registered DTC status (only supported09 bits) and snapshot records; no create unknown DTC, no automatic monitor/debounce/aging. Positive test-tool mutation ack only after persist, memory view changes after successful commit | Profile |Unauthorized/invalidbits reject;commit fault leaves old status/snapshots;restart after ack recovers |
| SWE-DIAG-024 |Snapshot records contain actual immutable captured fixture0100/0101 values plus record identity/capture metadata;1903 lists only identifiers, no fake record entries. Update/read use coherent state | User03scope;profile |Change current DID later does not mutate already captured snapshot |
| SWE-DIAG-025 |On store failure at startup do not expose fabricated valid DTC results. Existing loaded immutable read view may remain available only while its validity is known; failed fixture updates keep previous committed view and report test-control failure | Profile |Unavailable/corrupt store,atomic update failure,no silent reseed |
| SWE-DIAG-026 |Enforce request/response/buffer and mutation bounds, caller identity and test-only fixture controls; local ECU cannot trigger CAN/network changes or reboot BBB for unsupported11 | A-LOCAL;profile |Oversize API validation,malformed input,11 request no reset |

## 4. Provider/data behavior

Static VIN/software fixtures fixed by catalog.0100 supply voltage and0101 boot counter are **simulated diagnostic records**, not integration with PowerMgr yet. Test-only fixture provider may update them atomically; one22 request captures a coherent view. F189 fixture is not automatically tied to actual executable version; later integration is an explicit profile change.

DTC store statuses deliberately support only testFailed bit0 and confirmedDTC bit3 (mask09). Test injection is the source of these simulated status bits; no claim that a complete ECU diagnostic event manager/operation-cycle lifecycle has been implemented.03 identifiers refer to stored snapshots with captured contents;04 retrieval is unsupported. Test ResetFixture is authenticated/admin, affects only test-owned state, and is not UDS14 ClearDiagnosticInformation or UDS11 ECUReset.

## 5. Errors, readiness and persistence

UDS responses represent valid server protocol outcomes; internal API/storage failure is not converted to an invented NRC. If initialization cannot load coherent data, Diagnostic capability reports NOT_READY and rejects local API handling with typed backend-unavailable outcome; ADA/RemoteDiag maps that to existing platform REQUEST_INTERRUPTED/error cause rather than pretending ECU returned NRC. Healthy supported UDS requests return positive/NRC/suppressed disposition synchronously. No mandatory public progress API or cloud result store.

DTC/snapshot store schema_version1; first initialization explicitly creates deterministic seed. Unexpected/corrupt version →not-ready; operator can explicitly reset isolated fixture, never silently clear faults. Committed DTC/snapshot mutations survive process restart. Abrupt physical power-loss atomicity is not proved by this spec; storage mechanism/durability strategy chosen in SWE.2 must support stated acknowledgement guarantees and be fault tested. Dynamic definitions intentionally RAM-only and clear on Diagnostic process restart. No automatic persistence of local diagnostic session/security because only default/no security exists.

## 6. Verification and completion

[Catalog golden vectors](diagnostic-data-catalog.md) are normative for LOCAL-DIAG-1 fixture bytes, not for all vehicle ECUs. They support future decoder/server tests without mirroring implementation. Each implementation test must cite SWE-DIAG IDs, exact build/profile/input and actual result. Current status: **NOT RUN**, only reference/document inspection performed.

Required campaigns: baseline DID/DTC vectors; multi-DID mixed/duplicate; atomic2C append/clear/restart; out-of-range/source limits; DTC status-mask/filter/snapshot list; suppression/addressing matrix; storage commit/corrupt/startup failure; wrong caller/target/oversized input; no external traffic.

<a id="scope-impact"></a>
## 7. Scope impact and remaining design work

- Earlier SYS.3 Diagnostic=external execution is superseded for this slice by local server direction; MCU/RemoteDiag/ADA are external transport/routing/tester side. Update global allocation and parent IDs through DP-013 before declaring a cross-package baseline, retaining Git history.
- Earlier generic ECU-PROFILE-1 external simulator test default/extended/unlock behavior is not inherited into this local profile. Unsupported10/27 is intentional and cannot gateimplemented22/19/2C.
- DP-016/017 (local DID/DTC profile) are now **specified for review** by this file/catalog: inputs, limits, persistence and scenarios selected. They are no longer missing engineering decisions; do not call full feature verified/useraccepted until review/implementation evidence.
- SWE.2 still chooses catalog representation, provider interfaces, storage transaction implementation, IPC binding and module/thread design. No unresolved business question blocks LOCAL-DIAG-1 implementation after the local spec is reviewed; feasibility and platform baseline reconciliation remain explicit project gates.

## 8. System→software traceability

| Parent | Software requirements | Catalog rules |
|---|---|---|
| SYS-LD-001 | SWE-DIAG-001/026 | Local path/caller boundary |
| SYS-LD-002 | SWE-DIAG-002..007/017 | Protocol/profile source table |
| SYS-LD-003 | SWE-DIAG-008..011 | SWE-DATA-001..004 |
| SYS-LD-004 | SWE-DIAG-012..016 | SWE-DATA-005..010 |
| SYS-LD-005 | SWE-DIAG-017..021 | SWE-DATA-011..014 |
| SYS-LD-006 | SWE-DIAG-022..025 | SWE-DATA-015..019 |
| SYS-LD-007 | SWE-DIAG-001/004..007/026 | Bounds/atomicity/caller tests |
| SYS-LD-008 | SWE-DIAG-023..026 | SWE-DATA-015..020 |

Review findings resolved: specific unassigned allocated-dynamic NRC31 exception vs generic unknown omission; RAM definitions survive separate requests (only clear/restart loses them); persistent store failure is platform readiness failure, not invented serviceNRC.
