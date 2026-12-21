# Local Diagnostic server — minimal profile proposal

Date2026-11-22. User proposes initial supported SIDs22/19/2C (input0x12C interpreted as2C, SID is one byte), ReadDTCInformation subfunctions01/02/03; other services initially negative response as applicable. Concrete catalog/subsets below are proposals, not user acceptance of every fixture. Reference ISO14229-1:2013, targeted clauses10.2,10.6,11.3 and7.5 verified in uploaded text; no implementation evidence.

## ReadDataByIdentifier0x22

A DID catalogue is needed: DID, meaning, source, encoded length/type/byte order, availability behavior, allowed session/security and dynamic-source eligibility. C++ container, config format and DB are design decisions, not mandated here.

Suggested first static DIDs: F190 VIN (17 ASCII fixture bytes), F189 manufacturer ECU software version (length/encoding fixed by project profile). Dynamic candidate F300 reserved in project profile for defineByIdentifier then read via22. Standard DID names checked AnnexC.1; do not assign arbitrary unrelated meanings to standardized F1xx IDs.

Example:22F190 ->62F190 +17 bytes. Read22 contract, multi-DID limits/partial-supported handling and exact NRC precedence must be specified under clause10.2 before coding, not guessed from generic error list.

## ReadDTCInformation0x19

| Subfunction | Request shape | Result meaning |
|---|---|---|
|01 reportNumberOfDTCByStatusMask |19 01 mask|59 01 +availability mask+format identifier+two-byte matched DTC count|
|02 reportDTCByStatusMask|19 02 mask|59 02 +availability mask+matched DTC3byte/status1byte records|
|03 reportDTCSnapshotIdentification|19 03|59 03 +DTC3byte/snapshotRecordNumber1byte records for stored snapshot identifications|

Clause11.3.1.2/.3/.4 and tables256/257 inspected.03 has no status-mask request parameter and does not read snapshot payload;04 is the later read-snapshot-data operation, outside initial scope.

Maintain DTC memory/fixture with code3bytes, status byte and snapshot record associations. Proposed start: two simulated codes012345 and0ABCDE with controlled status/snapshot fixtures. Deterministic fixture injection changes status/snapshot records; no automatic full monitor/debounce/aging/operation-cycle implementation initially. Actual supported status-bit mask, DTC format identifier, persistence/restart guarantees, empty/mask-zero behavior and03 stored-record lifecycle must be selected/tested before baseline. Do not advertise full DTC semantics without implementing them.

## DynamicallyDefineDataIdentifier0x2C

Proposed first subset:01 defineByIdentifier and03 clearDynamicallyDefinedDataIdentifier;02 defineByMemoryAddress deferred. Start with static-source slices, no dynamic-to-dynamic references, bounded definitions/total length. Read dynamic values through22.
Example fixture:2C 01 F3 00 F1 90 01 04 defines F300 from first4 bytes of VIN;22F300 reads those bytes;2C03F300 clears definition. Clause10.6:definition/position/length validation; valid clear even if definition does not exist; overflow must not corrupt prior valid definition. Define lifetime across restart explicitly before implementation.

## Unsupported/error and session constraints

Physical request unknown SID normally7F <SID>11; unsupported subfunction of supported SID uses applicable NRC12; malformed length applicable13. Supported operation failures use its prescribed NRC conditions/precedence; generic gateway errors are not invented NRCs. Functional response suppression follows7.5, so do not mandate every unsupported functional request emits NRC11.

If10/27 are not implemented initially, do not configure implemented22/19/2C operations to require unavailable extended-session/security preparation. Minimal local profile may allow its selected operations in default with no security prerequisite (project policy, not universal ISO rule). Alternatively add minimum1001/1003 later. External ECU fixture/session workflow remains separate; this scope only current ECU Diagnostic server. Earlier extended/unlock-gated2C profile is not automatically inherited.

## Verification seeds

-22 correct VIN/software and unsupported/invalid DID cases; correct lengths/encoding, dynamic read after define/clear.
-1901 count and1902 list consistent for same mask; unsupported bits follow availability; zero matches positive empty/count0.
-1903 lists actual DTC/snapshot identifiers, multiple snapshots one DTC allowed in future; no fabricated payload or status byte.
-2C valid slice/invalid length/out-of-range/bounds/clear; invalid definition does not partially mutate current state.
-Unsupported physical SID vs unsupported subfunction differentiated; functional suppression cases separate.

All tests NOT RUN; DID/DTC catalog details remain reviewable decisions, not normative defaults.

## Completed LOCAL-DIAG-1 engineering draft

Delegated definitions are now specified in [SWE.1](../../swe1/diagnostic-requirements.md) and [DID/DTC catalog](../../swe1/diagnostic-data-catalog.md), with [system parent addendum](../../sys2/local-diagnostic-addendum.md). Earlier suggestions/TBD text above is historical context, not the current source for chosen fixture values. Product verification remains NOT RUN.
