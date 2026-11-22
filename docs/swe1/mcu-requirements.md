# Software Requirements Specification — MCU Communication Service

**Document:** SRS-MCU-001; **version:**1.0 engineering draft; **date:**2026-11-22; **profile:**MCU-SIM-1. Author/root integrator + network/transport peer agents. Review: AI peer review, not independent automotive assessment. User delegated concrete profile decisions; those defaults are not falsely recorded as individual user approvals. No implementation or hardware/ISO conformance evidence.

## 1. Purpose and document set

Specify an implementable simulated lower MCU communication service for the TCU platform. It owns partial-network resources and external CAN/ISO-TP transfer, while RemoteDiag assembles MCU API chunks and ADA owns diagnostic validation/session/operation policy.

| Read order | Artifact | Authority |
|---|---|---|
|1|This SRS|Scope, responsibility, selected limits and overarching requirements|
|2|[API/data-record ICD](mcu-interface-contract.md)|Exact operations, response/cursor/ACK/timeout semantics,64byte record layout,error codes|
|3|[MNET-1 network profile](mcu-network-profile.md)|Partial-network state, acquisition/release/retry/lease behavior|
|4|[MCU-CAN-1 transport profile](mcu-transport-profile.md)|CAN addresses, ISO-TP profile, frames/kernel capability gates|
|5|[Verification plan](../verification/mcu-verification.md)|Traceability,test procedures,boundary/fault campaigns|

Where wording overlaps, shared ICD numeric error names/encoding and lifecycle limits are canonical; network/transport docs may explain symbolic kernel causes but cannot redefine API return values. An actual behavioral conflict is a review defect, not permission for implementation to choose either. Version change requires impact review across all four specs.

Diagrams: [boundary](diagrams/mcu-boundary.puml), [chunk transfer](diagrams/mcu-chunk-transfer.puml), [PN states](diagrams/mcu-network-states.puml).

## 2. Sources and scope

User-confirmed sources: synchronous ADA→RemoteDiag→MCU calls; ADA direct MCU API for partial network; MCU owns network readiness and CAN/ISO-TP/source matching; RemoteDiag assembles MCU API chunks and returns timeout/partial bytes when applicable; ADA–Remote and Remote–MCU timeout agreements differ; MCU simulation only; multiple unrelated callers/transports explicitly deferred. See [diagnostic scope](../proposals/diagnostic/architecture.md) and [open decisions](../proposals/diagnostic/open-points.md).

Normative protocol reference available: ISO14229-1:2013 for UDS-facing distinctions/functional3E80 exception only. CAN transport is an explicitly restricted classic ISO-TP profile; ISO15765-2 edition not yet supplied/selected for conformance. Linux kernel behavior/options must be verified, not inferred from a generic Ubuntu label. We do not claim full AUTOSAR partial networking or ECU firmware implementation.

In scope: one mcu-communication-service process, two real virtual CAN interfaces, network/control API, physical+functional transport, complete-PDU receive and API chunk delivery, deadlines/resources/security/health, restart/fault behavior, separately configured external ECU responders.

Out of scope: realMCU firmware, vehicle power actions, actual transceiver/NM wake frames, Ethernet/DoIP/CANFD/29bit/extended-addressing/extended-length4096+, persistent diagnostic jobs, automatic UDS retry, arbitrary rawCAN API, UDS DID/NRC/session business, independent new diagnostic callers. Libraries/kernel usage is implementation; external ECU simulator remains distinct equipment.

## 3. Functional allocation and terminology

```text
ADA -------- Acquire/Renew/Release PN --------> MCU control API
ADA -> RemoteDiag -- Begin/Read/ACK/Close ----> MCU transfer API
                                             CAN_ISOTP / SocketCAN
                                             vcan0 / vcan1 -> ECU simulators
```

- **Lease:** ADA-owned permission/resource demand for a network;120s expiry, explicit renewal. Not a UDS session or transport handle.
- **Transfer:** one main external execution context, pinned config/PN resources; possibly functional branches across both buses. One globally active main context in initial profile.
- **PDU:** complete UDS payload from ISO-TP, max4095bytes. MCU does not interpret its diagnostic meaning.
- **API chunk:** slice of a complete PDU≤256bytes, header64bytes, sequenced response/source metadata. This is not a CAN frame.
- **Record:** immutable DATA/TRANSPORT_ERROR/TERMINAL stream entry with global sequence.
- **Read timeout:** no next record within one bounded call; does not prove ECU did not respond or operation is final.
- **Terminal:** MCU transport resource collection ended; not a UDS success/NRC judgment.
- **Partial API data:** Remote copied only a prefix of an otherwise complete PDU via chunks. ISO-TP incomplete error may have no extractable bytes; keep distinctions.

The exposed network/transfer state is lower resource-management data. No tester-facing request lifecycle/progress API is imposed; earlier request-status proposal remains excluded.

## 4. Operating environment and profile constants

BBB/Ubuntu runs MCU/RemoteDiag/ADA on a shared Linux monotonic clock. Harness creates isolated vcan0/vcan1 plus ECU responders in same network namespace/kernel. ADA/Remote are distinct authenticated process roles; channel filesystem/group privileges verified at binding setup. No source code or call flag may bypass identities in normal profile. Missing kernel support/privilege yields NOT_READY or test BLOCKED, never fake successful transport.

Main constants:2buses;8configured responders total;1main transfer;64lease slots;120slease with30srenew;50msready fixture,1500msstart deadline/2000msAcquire API;3ADAattempts with200/400ms gaps;4095physical/7functional PDU bounds;256API chunks;64KiB retainedpayload/32PDU/512DATA descriptors;32nonterminal events+reservedterminal;5000msTXbudget;30000msTX/RX lifetime;1000msRead wait;5000msterminal result retention;100msCancel/Close method ceiling;200msquietguard/max2000msquarantine;PN transferpin≤32000ms including guard;300stombstone/1024operation cache. No parameter silently overrides other budget; effective waits clamp to all applicable limits.

Reference normal test workload:3configured ECU peers (A/B CAN_1,C CAN_2), one main physical/functional plan, controlled4095byte responses, Remote consuming/ACKing records, one ADA network owner with two live PN tokens, one maintenance3E80 every2s in applicable scenario. Extended stress has8responders/overflow/slow caller/faults. Budget target MCU userspace RSS≤32MiB excluding external responders/kernel buffers; measure against unchanged whole-TCU target≤256MiB rather than claim achieved. Kernel socket buffers/FDs/pools also bounded and reported. Empty/cold profile setup and all fault-injection states recorded in evidence.

## 5. Top-level software requirements

| ID | Requirement | Source/related requirement | Verification |
|---|---|---|---|
| SWE-MCU-001 | Run as dedicated adaptation service, accept only major1 methods/authorized roles and advertised capabilities; never merge external response server or UDS tester policy into MCU | User ownership;SYS-MCU-001 | MC-01/02 |
| SWE-MCU-002 | GetCapabilities reports actual runtime boot UUID, profile revision, CAN/ISO-TP support, mappings, limits and error version before client uses a resource | SYS-MCU-001/007 | MC-01/10 |
| SWE-MCU-003 | Implement synchronous API calls with explicit per-call monotonic deadline; a waiting read or TX must not block control cancel/release/GetState beyond their bounds | User sync;SYS-MCU-002/007 | MC-03/04 |
| SWE-MCU-004 | All handles/leases/cursors bind owner instance, MCU boot and applicable config/network epoch; restart/stale identity rejects without unintended TX/data exposure | SYS-MCU-007/008 | MC-10/11 |
| SWE-MCU-005 | Network acquire returns success only READY+committed token, with idempotent logical acquisition, bounded retry/rollback and shared-hold semantics specified MNET-1 | User PN;SYS-MCU-003 | MN-01..10 |
| SWE-MCU-006 | Transfer admission checks/grabs all branch tokens/receivers/resources atomically before any send; release/fault races have deterministic outcome | SYS-MCU-003/004 | MC-05/06 |
| SWE-MCU-007 | MCU performs only bounded transport/API validation, not SID/DID/session validation; opaque positive/NRC78/error PDUs are returned unchanged | SYS-MCU-001/004 | V-MTR-08 |
| SWE-MCU-008 | Physical targets and functional branch plans use configured bus-addressing; source identity is bus+receiver mapping, not CAN ID alone or caller assertion | SYS-MCU-004 | V-MTR-02/04/06 |
| SWE-MCU-009 | Main transfer lifetime is absolute from admission and not extended by Read/Ack/pending PDUs/lease renew. One globalmain slot, no unbounded queue | SYS-MCU-002/004/007 | MC-04/07 |
| SWE-MCU-010 | Begin operationID idempotency prevents duplicate wire send on retry after reply loss; conflict returns typed error; capacity exhaustion rejects before TX | SYS-MCU-004/007 | MC-05/08 |
| SWE-MCU-011 | Bind request source/timestamps to confirmed transport events; distinguish command accepted from perbranchTX complete; partial dispatch is explicit and cannot undo sent request | SYS-MCU-004/007 | V-MTR-07/MC-06 |
| SWE-MCU-012 | Reassemble CAN/ISO-TP only in MCU/kernel; publish DATA only from whole successfully received PDU. Sequence/FC/link/reassembly failures produce typed events, not partial fabricated success | SYS-MCU-004/005 | V-MTR-05/12/16 |
| SWE-MCU-013 | Split whole PDU into immutable≤256byte chunks with exact64byte header/offset/total/end semantics in ICD;4095bytes yields16chunks, last255 | SYS-MCU-005 | MC-07/09 |
| SWE-MCU-014 | ReadChunk is nondestructive at an unACKed cursor and returns one stable record; request retry never advances position or retransmits diagnostic data | SYS-MCU-005/007 | MC-08/09 |
| SWE-MCU-015 | Contiguous-prefix ACK is idempotent, cannot acknowledge unseen/future records, and frees whole-PDU payload credit only after its finalchunk acknowledged | SYS-MCU-005/007 | MC-07/09 |
| SWE-MCU-016 | API NO_DATA/end_pdu/TERMINAL/transport failure are distinguishable; MCU never ends physical/functional main context merely by inspecting response SID/NRC | SYS-MCU-004/005 | MC-04/07 |
| SWE-MCU-017 | Enforce64KiBpayload/32PDU/512DATA/32events, reserve terminal capacity; capacity failure is visible and never overwrites unACKed bytes or leaks memory indefinitely | SYS-MCU-005/007 | MC-07/12 |
| SWE-MCU-018 | Stop RX at absolute/fatal terminal, retain existing records≤5s fordrain, no lifetime/PNpin extension; auto-close frees data, preserves bounded tombstone | SYS-MCU-005/007 | MC-07/10 |
| SWE-MCU-019 | Close drops caller-unconsumed records and invalidates data handle; Cancel stops execution but retains terminal stream≤5s for owner unless explicitlyclosed. Both acknowledge boundedly and never imply ECU side effects undone | SYS-MCU-006/007 | MC-03/10 |
| SWE-MCU-020 | Endpoint reuse requires safe transport quiescence+200msquiet; hard2s drain ceiling leads channelFAULT,not unsafe reuse. Document late-wire ambiguity beyond fixture guard | SYS-MCU-006 | V-MTR-14/MC-10 |
| SWE-MCU-021 | Network pin ends with RX/TX+guard≤32s, not when last retainedAPI result is read; expired/released ADA token permits no new transfer | SYS-MCU-003/006 | MN-10/11,MC-10 |
| SWE-MCU-022 | Narrow SendMaintenance accepts only configured authenticated functional3E80 withPNready and bounded busTX/rate; no maincontext reset, own receivecollection, periodic scheduler or P2 policy | ISO7.5.6;SYS-MCU-004 | V-MTR-17 |
| SWE-MCU-023 | Malformed API/record/cursor/oversize/security errors cannot create partial side effects; structured errors preserve origin and never manufacture ECU NRC | SYS-MCU-002/007/008 | MC-02/09/11 |
| SWE-MCU-024 | Expose resource/network/transfer health counters and bounded redacted logs; logs show opaque correlation IDs but not credential/plain token material | SYS-MCU-007/008 | MC-11/12 |
| SWE-MCU-025 | Profile/route configuration may change only while inactive/no reservations/tokens/transfers/guards; new config incrementsrevision. Restart creates new boot and no automatic UDS replay | SYS-MCU-007/008 | MN-15,MC-10 |
| SWE-MCU-026 | Supply documented fixture controls for network startfail/linkdown/FC-CFfault/chunkclientdelay/restart tests; normal role cannot issue arbitrary rawCAN or real board power command | SYS-MCU-008 | MC-11/12 |
| SWE-MCU-027 | Reference simulator works with actual vcan protocol frames and separate ECU responders; missingfeature gate is NOT_READY/BLOCKED, never replacing ISO-TP with mockbytes while claiming integration Pass | SYS-MCU-001/004 | V-MTR-19/MC-01 |
| SWE-MCU-028 | Kernel timers/cancel/errno behavior is capability-verified; if precise cause unavailable use generic INTERNAL_ERROR withsafeerrno detail rather than invent preciseISO event or success | SYS-MCU-004/007 | V-MTR-12/19 |
| SWE-MCU-029 | Meet selected control/retention/resource bounds under declared reference load; failed feasibility triggers explicit profile/design review, not silent constraint removal | SYS-MCU-007 | MC-03/12 |
| SWE-MCU-030 | Preserve distinction between partialAPI delivery, incompleteISOtpPDU and partialfunctionalresponse-set in events/docs/tests | User partial;SYS-MCU-005 | MC-07/09 |

## 6. Exceptional behavior and implementation constraints

- Before-admission errors emit no request. After-transmission error cannot guarantee ECU did not act; retained tx outcome/bytes explicitly signal uncertainty. No automatic UDS request retries in MCU.
- Empty stream before any FF is not ISO-TP CF timeout. Read timeout is NO_DATA; transferexpiry is different. MCU does not synthesize NRC for ECU silence.
- Network fault revokes epoch and fails affected transfer even with valid lease; application result spool does not keep hardware PN active.
- Faulted local bus resource must not silently take down another unrelated host interface or PowerMgr. Control state may be unavailable onlywithreported reason; process supervision handled by systemd, product softwarestop differs abrupt power loss.
- Arrays/integers must be length/overflow checked beforeallocation (offset+length in widened arithmetic), memory ownership explicit for returned records, bytesimmutable until ACK/close. No unbounded per-call thread creation required or allowed by resource envelope. C++ containers/RAII/thread pool/eventloop are SWE.2/3 choices, not dictated by this SRS.
- Synchronouscancel responsiveness must be tested with blocked read/TX/kernelclose. Returning cancellationaccepted is not the same as safechannelreuse. If nativeAPIcannotinterrupt reliably, quarantine/reset/service supervision must maintain bounded resources and explicit error.
- Selected same-host monotonic and localIPC referencebinding cannot be reused unmodified for real separate MCU hardwareclock; physical MCU link needs its own framing/clock/security profile.

## 7. Traceability and readiness

[SYS-MCU addendum](../sys2/mcu-communication-addendum.md) supplies system-level parent allocation. [ICD](mcu-interface-contract.md), SWE-MNET-001..024 and SWE-MTR-001..020 elaborate this SRS, not competing implementations. DP-008/012/014 are specified for MCU-SIM-1 at engineering-draft level; DP-009 timer nesting is closed here onlyforMCU API bounds, ADA/Remote policy remains separate. Multiindependentcaller concern DP-015 remains deferred.

Complete draft means business/API/error/limit/scenario choices are written and cross-reviewed. It does **not** mean kernel feasibility, physical conformance, implementation tests, whole SYS.3 updated baseline or user approval of every derived default. SWE.2 can now allocate modules/IDL/binding/threads/storage for this MCU slice; run capability gates before accepting codeagainsttheseprofiles.
