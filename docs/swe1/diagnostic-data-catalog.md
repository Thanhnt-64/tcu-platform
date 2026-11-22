# SWE.1 — Local Diagnostic DID/DTC catalog, profile LOCAL-DATA-1

Date: 2026-11-22. Status: **derived educational profile under user delegation, for review**, not a baseline or executed test result. Owner: local Diagnostic UDS server. The fixtures and bounds below are project choices, not data assigned by ISO or an OEM. Input references: [ADA requirements](ada-requirements.md), [diagnostic open points](../proposals/diagnostic/open-points.md), actual uploaded ISO 14229-1:2013 clauses 10.2, 10.6, 11.3 and Annex D.4. Only the relevant protocol conclusions are summarized; the licensed standard is not copied into the repository.

This catalog resolves the data-profile portion of DP-016/017. It specifies the local UDS server; it does not redefine external ECU simulator catalogs. CLI→ADA→RemoteDiag→Diagnostic is the local path. No MQTT, CAN, MCU network preparation, extended-session preparation or SecurityAccess is required for these local data operations. Local profile uses default session only and no security-protected DID. Whole-request maximum64 bytes; whole positive-response maximum128 bytes. Suppression/addressing/envelope rules are defined by the enclosing Diagnostic/ADA contract; golden responses below use physical requests with positive responses enabled.

LOCAL-DATA-1 is the data subprofile of LOCAL-DIAG-1 in [Diagnostic requirements](diagnostic-requirements.md), not a different server mode.

## 1. Protocol-source conclusions and project decisions

| Source in ISO 14229-1:2013 (printed pages) | Verified conclusion | Profile allocation |
|---|---|---|
| 10.2.1 pp106–107; Figure15 p110 | One response contains supported requested DIDs; repeated DID occurrences are repeated in response. A mixture is not necessarily all-or-fail | Read at most4 DID occurrences, preserve request order, omit ordinary unsupported entries; NRC31 if no requested DID is supported, with explicit unassigned allocated-dynamic exception below |
| Table146 p109 | Invalid request length/excess DID count→NRC13; response too long→NRC14; none supported/unassigned dynamic DID→NRC31 | Check full response size before producing a positive response; never truncate records |
| 10.6.1 p141 | Multiple definitions concatenate; redefinition requires clear. Overflow leaves the existing definition unchanged. Dynamic lifetime may be supplier-defined | Append references atomically;32 bytes/8 ranges per dynamic DID; volatile until clear or process restart |
| Table192 p143; Table193 p144 | Clear with DID clears that DID; no DID clears all. Clearing valid-range identifier must not fail merely because not presently defined | Define only F300–F303; accept clear for F200–F3FF, including undeclared identifiers as positive no-op |
| Table194 pp144–145; Table197 p146 | Position is1-based; unsupported source/target, invalid position/size and excessive composite length use NRC31 | Only static catalog sources; no memory-address or dynamic-to-dynamic definition |
| 11.3.1.2/.3 p180; continuation p181 | Status-mask matching is nonzero bitwise AND; only supported mask bits are used. No matching DTCs gives a positive empty result | Availability09; effective mask=request mask &09 |
| 11.3.1.4 p181 | 1903 enumerates stored snapshot associations as DTC number + record number, not snapshot data | Persist actual captured fixture records; 1903 returns only their identities |
| Annex D.4/Table D.14 p369 | DTCFormatIdentifier01 is ISO_14229-1_DTCFormat; this does not supply OEM meanings for project DTC numbers | Choose01 and explicitly fictional project DTC identities |

The selected data contents, sort order, persistence, fixture injection and resource caps are engineering choices. They are not normative claims about an actual vehicle.

## 2. Static DID catalog

DID number is two-byte unsigned big-endian. Data has no implicit NUL terminator or extra length byte. ASCII is US-ASCII. Numeric fields are unsigned big-endian with exact widths and no offset.

| DID | Name/source | Data length | Initial value | Initial data bytes | Domain / lifecycle |
|---|---|---:|---|---|---|
| F190 | Project VIN fixture |17 | `TCUDEMO0000000001` | `54 43 55 44 45 4D 4F 30 30 30 30 30 30 30 30 30 31` | Fixed fixture; exactly17 ASCII bytes, not a real registered VIN |
| F189 | Project application software-version fixture |8 | `00.01.00` | `30 30 2E 30 31 2E 30 30` | Fixed fixture; value identifies this educational profile, not the built binary automatically |
| 0100 | `supply_voltage_mv` fixture |2 |12000 mV | `2E E0` |0..65535 mV; initialized to12000 on process start; not read from BBB electrical supply |
| 0101 | `boot_counter` fixture |4 |42 | `00 00 00 2A` |0..4294967295; initialized to42 on process start; does not increment from actual restarts |

F190/F189 are recognizable DID assignments in the standard's DID taxonomy, but the strings are deliberately synthetic. 0100/0101 are chosen project manufacturer-specific identifiers. These fixtures do not introduce Vehicle Data/CAN dependencies. Authorized fixture injection may change0100/0101 for testing; it cannot rewrite F190/F189 through UDS. No WriteDataByIdentifier0x2E is supported.

## 3. ReadDataByIdentifier0x22 behavior

| ID | Required behavior | Verification |
|---|---|---|
| SWE-DATA-001 | Parse request as SID22 followed by1..4 DID occurrences; length must be3/5/7/9 bytes. Other lengths or>4 occurrences return `7F 22 13` before record reads | Zero/odd/incomplete/5-occurrence vectors |
| SWE-DATA-002 | Static records return exact bytes above. DIDs repeated in request return repeated DID/data records in the same order; unknown DIDs are omitted if another requested DID is supported | Duplicate and mixed supported/unknown vectors |
| SWE-DATA-003 | An allocated dynamic DID F300..F303 that is currently undefined causes `7F 22 31` even if the same request also contains supported static DIDs, applying Table146 explicit unassigned-dynamic clause. Ordinary unsupported identifiers such as DEAD or unallocated F304 are omitted when another DID is supported; if none is supported, return `7F 22 31`. No artificial data or placeholder record is added | Unknown-only and dynamic-before-define |
| SWE-DATA-004 | Resolve all requested supported data against one coherent fixture/definition snapshot for that request. Compute full response size first; if>128 bytes return `7F 22 14`, no partial positive payload | Concurrent fixture update and repeated32-byte dynamic DID |

Read response is `62` followed by each supported DID and its exact-length data. No status/length byte is inserted between DID and data. LOCAL-DATA-1 treats Table146’s explicit unassigned-dynamic NRC31 as an exception to Figure15 generic supported-DID filtering; this interpretation is documented rather than silently conflating undefined allocated DID with an unknown static identifier. ADA/client must use the catalog or dynamic definition to validate boundaries. These are diagnostic fixture values, not Vehicle Data quality-wrapper payloads.

## 4. DynamicallyDefineDataIdentifier0x2C

### 4.1 Definition model and bounds

- Allocation targets: **F300, F301, F302, F303** only; at most4 currently defined records.
- Supported operation: `2C 01 <target DID> [<source DID:2><position:1><size:1>]...` with at least1 range and exact4-byte range items.
- Every target holds an ordered list of static-source references, **at most8 ranges and32 resulting data bytes total**. Bounds apply across all append requests, not separately to each request.
- Position is1-based, size≥1 and position+size−1≤source record length. Source must be one of F190/F189/0100/0101; unknown source and dynamic source are rejected.
- For numeric elemental0100/0101, select the whole scalar: position1 and size2/4 respectively. Partial numeric scalar extraction is outside this profile. ASCII record positions are individual character-byte elements, so bounded substring selections from F190/F189 are allowed.
- Definitions hold references, **not copied data at definition time**. Reading a dynamic DID resolves current source bytes within the coherent read snapshot. Source fixture update changes subsequent dynamic reads but never changes stored DTC snapshot captures.
- A define request to an existing target **appends**. To replace, clear first. Validate the entire proposed append before mutation; any invalid range/count/size/target leaves the previous definition unchanged.
- Definition state is local-server shared state within this single-ADA-caller profile, not keyed by a CAN socket or remote ECU. It is volatile and starts empty after Diagnostic process restart. No additional session transition is required/supported by this local profile.

### 4.2 Clear, negative responses and lifetime

| ID | Required behavior | Verification |
|---|---|---|
| SWE-DATA-005 | Define01 uses append semantics, order and bounds above; successful response `6C 01 <target DID>` | Define then append vs clear-and-redefine |
| SWE-DATA-006 | Malformed define format (no range or nonmultiple-of4 tail), malformed clear length (not2 or4 bytes)→NRC13; unsupported base subfunction including02→NRC12 | Wrong length and unsupported operation |
| SWE-DATA-007 | Unsupported allocation target, source, dynamic source, invalid/partial-scalar range, excessive total byte/range bound→NRC31; rejected append leaves earlier definition unchanged | Boundary/overflow/rollback vectors |
| SWE-DATA-008 | `2C 03 <DID>` accepts any identifier in F200..F3FF and returns `6C 03 <DID>`, removing allocated definition if present; undeclared identifier in that namespace is a positive no-op. Outside namespace→NRC31 | F300 defined/undefined; F304 no-op;0100 rejected |
| SWE-DATA-009 | `2C 03` clears all allocated dynamic records and returns `6C 03`; both specific and clear-all are idempotent | Repeat clear-all;22 dynamic returns31 |
| SWE-DATA-010 | Dynamic definitions are discarded on process restart; no automatic extended-session/security negotiation. A cleared/lost allocated F300..F303 dynamic DID causes31 even in mixed22; unallocated unknown identifiers keep the generic omission rule | Restart/clear and subsequent22 |

No define-by-memory-address02, periodic DID service0x2A, arbitrary memory access or nested dynamic reference is added. F200..F3FF **clear-valid namespace** is broader than the four-slot **define allocation subset**; this distinction is intentional.

## 5. DTC and actual stored snapshot fixtures

### 5.1 Initial committed dataset, revision1

Global `DTCStatusAvailabilityMask=09` (supported bits0 testFailed and3 confirmedDTC). Global `DTCFormatIdentifier=01`. Status values are controlled fixtures, not a real monitor/debounce/aging state machine. Other status bits are zero and cannot be injected as supported without a profile revision.

| DTC bytes / project name | Initial status | Stored snapshot associations |
|---|---:|---|
| `01 23 45` / `DEMO_FAULT_A` |09 | Snapshot record01, captured data below |
| `0A BC DE` / `DEMO_FAULT_B` |08 | Snapshot record02, captured data below |
| `11 22 33` / `DEMO_FAULT_C` |01 | None |

DTC names/numbers have **no claimed OEM meaning**, no assumed SAE P-code decoding and no claim they are assigned real faults. DTCs are sorted by ascending unsigned24-bit code when reported. Record numbers01/02 identify actual persisted snapshot objects associated with their DTCs, not merely hardcoded output labels.

Both initial captures have an immutable captured-values record:

| Stored snapshot key | Ordered captured DID/data fields | Capture payload representation |
|---|---|---|
| `(012345,01)` |0100=`2E E0`;0101=`00 00 00 2A` | Two fields: `01 00 2E E0`, `01 01 00 00 00 2A` |
| `(0ABCDE,02)` |0100=`2E E0`;0101=`00 00 00 2A` | Two fields: `01 00 2E E0`, `01 01 00 00 00 2A` |

The stored representation also records catalog version and fixture revision captured. It is **not** an invented wire response for1904; only1903 snapshot identification is supported here. The ordered field list includes both DID identifiers and exact captured bytes. Later changes to live0100/0101 or DTC status do not mutate existing capture content.

### 5.2 ReadDTCInformation0x19 algorithms

For01/02, `effective_mask=request_mask &09`; select a configured DTC iff `(stored_status & effective_mask)!=0`. Unsupported mask bits are ignored rather than NRC31. Mask00 or mask containing only unsupported bits yields count0/empty list. A DTC with status00 remains configured/stored but does not match these queries. Snapshot03 is **not filtered** by a status mask and may still enumerate a stored capture whose DTC status later becomes00.

| ID | Required behavior | Verification |
|---|---|---|
| SWE-DATA-011 | `19 01 <mask>` exact3 bytes→`59 01 09 01 <count MSB><count LSB>`; count matches selection rule over one committed fixture revision | FF/01/08/00/80 vectors |
| SWE-DATA-012 | `19 02 <mask>` exact3 bytes→`59 02 09` followed by ascending matching `<DTC:3><status:1>` records; zero match gives header-only positive response | FF/01/08/00 vectors |
| SWE-DATA-013 | `19 03` exact2 bytes→`59 03` followed by all stored `<DTC:3><snapshot number:1>` associations, sorted by DTC then record number. No status availability, status byte, field count or captured data is inserted | Initial two captures, empty captures, status00 with capture |
| SWE-DATA-014 |01/02/03 wrong length→`7F 19 13`; unsupported base subfunction including04→`7F 19 12`. Read uses one committed fixture revision and never enumerates an association without a stored capture | Length/unsupported/injection-race vectors |

## 6. Persistence and fixture-injection boundary

| ID | Required behavior | Verification |
|---|---|---|
| SWE-DATA-015 | DTC statuses plus actual snapshot objects and associations persist across Diagnostic process restart. On genuinely new empty test storage, initialize dataset revision1 once; normal restart does not overwrite an existing valid injected dataset with defaults | Restart after injection |
| SWE-DATA-016 | Before enabling19 reads, load and validate the whole dataset (schema/catalog version, exactly configured DTC codes, status subset09, association uniqueness, numbers01..FE, exact capture DID lengths). Corrupt/unreadable storage marks capability data NOT_READY; do not silently replace it and report valid defaults. Reject through the typed internal/backend-unavailable outcome defined by the enclosing Diagnostic spec; do not fabricate an ECU NRC for storage failure | Corrupt store/read failure; valid malformed request remains13 |
| SWE-DATA-017 | Authorized **test-admin fixture operation**, separate from UDS, replaces a complete validated dataset atomically and publishes success only after durable commit. Failed validation/write leaves old revision observable; racing reads see old or new whole revision, never partial combinations | Kill/write failure and concurrent1903 |
| SWE-DATA-018 | Injection may set only configured DTC statuses00/01/08/09 and up to4 captures per configured DTC, record numbers01..FE unique within that DTC, each capture containing0100/0101 exact-length bytes. It does not create arbitrary DTC codes, unsupported bits or dangling associations | Bounds, duplicate association, unsupported data |
| SWE-DATA-019 | Existing captures are immutable; supplying identical key with changed bytes is rejected. To recapture, allocate a new number or explicitly replace the entire test scenario using reset-fixture operation. Removing captures is an explicit fixture action, not spontaneous status/age behavior | Same-key mutation rejected; explicit sandbox reset |
| SWE-DATA-020 | Test fixture operations are local authorized controls with revision/precondition checks; no diagnostic service14/2E, cloud command, real power monitor, debounce, DTC aging/healing or automatic snapshot capture trigger is introduced | Ensure unsupported UDS remains unsupported and no actual BBB input dependency |

Live source-value fixture updates to0100/0101 are volatile, default on process start and must be explicitly identified as such in fixture controls. DTC snapshot captures persist independently. `boot_counter=42` is synthetic data, not a promise to count restarts. Service storage implementation/transaction mechanism belongs to SWE.2; only atomic/durable visible behavior is specified here.

## 7. Golden UDS PDU vectors

Hex is complete UDS PDU, no CAN PCI/padding, no RemoteDiag envelope. Each group states its precondition. Expected bytes are computed from this educational catalog, not copied OEM fixtures.

### 7.1 Static and mixed22 — initial live fixture

| Request | Expected response |
|---|---|
| `22 F1 90` | `62 F1 90 54 43 55 44 45 4D 4F 30 30 30 30 30 30 30 30 30 31` |
| `22 F1 89` | `62 F1 89 30 30 2E 30 31 2E 30 30` |
| `22 01 00 01 01` | `62 01 00 2E E0 01 01 00 00 00 2A` |
| `22 01 00 DE AD 01 01` | `62 01 00 2E E0 01 01 00 00 00 2A` (unknownDEAD omitted) |
| `22 DE AD` | `7F 22 31` |
| `22 DE AD F3 00` with F300 unassigned | `7F 22 31` |
| `22 01 00 F3 00` with allocated F300 unassigned | `7F 22 31` (explicit dynamic-definition exception) |
| `22 01 00 F3 04` (F304 unallocated/unknown) | `62 01 00 2E E0` (generic unknown-DID omission) |
| `22 01 00 01 00` | `62 01 00 2E E0 01 00 2E E0` (duplicate occurrence preserved) |
| `22 01` or `22` | `7F 22 13` |
| `22 01 00 01 00 01 00 01 00 01 00` (five occurrences) | `7F 22 13` |

### 7.2 Define/append/read/clear — ordered sequence, start with all dynamic slots empty

| Step / request | Expected response / postcondition |
|---|---|
|1 `2C 01 F3 00 01 00 01 02` | `6C 01 F3 00`; F300 references whole0100 |
|2 `22 F3 00` | `62 F3 00 2E E0` |
|3 `2C 01 F3 00 01 01 01 04` | `6C 01 F3 00`; append0101, not overwrite |
|4 `22 F3 00` | `62 F3 00 2E E0 00 00 00 2A` |
|5 `2C 01 F3 00 01 00 00 02` | `7F 2C 31`; position0, earlier six-byte definition unchanged |
|6 `2C 01 F3 01 F3 00 01 02` | `7F 2C 31`; dynamic source prohibited, F301 remains unassigned |
|7 `2C 03 F3 00` | `6C 03 F3 00`; F300 now unassigned |
|8 repeat `2C 03 F3 00` | `6C 03 F3 00`; undeclared supported-range clear remains positive |
|9 `22 F3 00` | `7F 22 31` |
|10 `2C 03 F3 04` | `6C 03 F3 04`; valid clear namespace, no definition allocation for F304 |
|11 `2C 03 01 00` | `7F 2C 31`; not dynamic namespace |
|12 `2C 03` | `6C 03`; clear-all, repeat is also positive |
|13 `2C 02 F3 00 11 00 01` | `7F 2C 12`; memory-address subfunction unsupported |
|14 `2C 01 F3 00 01 00 01` | `7F 2C 13`; incomplete source-range tuple |

For the32-byte/8-range boundary: define F303 with eight repetitions of tuple `01 01 01 04`; request length36 bytes; response `6C 01 F3 03`. Read gives `62 F3 03` plus eight repetitions of `00 00 00 2A`. An append of a ninth identical tuple returns `7F 2C 31` and leaves the32-byte definition intact. Request `22 F3 03 F3 03 F3 03 F3 03` would create137 bytes (`1+4*(2+32)`), so response is `7F 22 14`, never truncated positive.

Updating live0100 to11000 (`2A F8`) through the authorized volatile fixture control changes a previously defined F300=`0100+0101` read to `62 F3 00 2A F8 00 00 00 2A`; it must not change the stored DTC snapshots. Restart clears dynamic slots and live0100/0101 defaults, while preserving committed DTC snapshots/status dataset.

### 7.3 DTC vectors — initial committed dataset revision1

| Request | Expected response |
|---|---|
| `19 01 FF` | `59 01 09 01 00 03` |
| `19 01 01` | `59 01 09 01 00 02` |
| `19 01 08` | `59 01 09 01 00 02` |
| `19 01 00` | `59 01 09 01 00 00` |
| `19 01 80` | `59 01 09 01 00 00` (unsupported bit ignored) |
| `19 02 FF` | `59 02 09 01 23 45 09 0A BC DE 08 11 22 33 01` |
| `19 02 01` | `59 02 09 01 23 45 09 11 22 33 01` |
| `19 02 08` | `59 02 09 01 23 45 09 0A BC DE 08` |
| `19 02 00` | `59 02 09` |
| `19 02 80` | `59 02 09` |
| `19 03` | `59 03 01 23 45 01 0A BC DE 02` |
| `19 03 00` or `19 01` | `7F 19 13` |
| `19 04 01 23 45 01` | `7F 19 12` (snapshot data-read subfunction not selected) |

After an authorized atomic fixture update sets012345 status00 but preserves its capture, `19 01 FF` counts2 and `19 02 FF` omits012345; `19 03` is unchanged. After an explicit dataset replacement with no captures, `19 03` returns exactly `59 03`, not invented record identifiers. These updates are fixture controls, not UDS clear-DTC14.

## 8. Completion and verification boundary

The profile closes data-definition decisions with concrete bounded behavior. It does not close ADA/RemoteDiag sync timeout, functional completion, MCU chunk matching, ISO-TP kernel feasibility or broader diagnostic impact reconciliation. Test vectors here still need implementation/execution with revision/evidence before any Pass claim. References to DP-016/017 should be marked resolved only by the integrating owner after cross-review of the enclosing Diagnostic requirements and this catalog.
