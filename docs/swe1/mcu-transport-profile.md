# SWE.1 — MCU communication transport profile MCU-CAN-1

Date:2026-11-22. Status:**complete engineering draft for review**, no implementation/capability test executed, not a normative baseline. Author: delegated transport reviewer under user authorization. User allocation: MCU owns CAN/ISO-TP and external response matching; RemoteDiag handles MCU API framing/chunk assembly; ADA owns UDS request/response validation. Reference [diagnostic agreements](../proposals/diagnostic/architecture.md), especially §15 synchronous contract, [ADA requirements](ada-requirements.md), and [deferred decisions](../proposals/diagnostic/open-points.md). Earlier asynchronous APIs,256-byte PDU cap and16-concurrent examples are not this profile.

All concrete limits/timers below are selected project defaults unless explicitly recorded user agreements. They do not claim all Linux/Ubuntu versions support the same options or represent complete ISO15765-2/ISO14229 conformance. ISO14229-1:2013 is available for UDS/session interpretation; the applicable ISO15765-2 edition and implementation timing conformance still need reference verification before any conformance claim.

## 1. Boundary and scope

MCU is a dedicated adaptation process, not the external ECU and not physical MCU hardware. Selected implementation wraps Linux `CAN_ISOTP` and SocketCAN on real `vcan` network interfaces. Kernel handles ISO-TP segmentation/reassembly/Flow Control; MCU service owns configured mappings, channel/resource lifetime, source association, transport errors, partial-network interface and synchronous API response stream. External ECU response simulators are separate peers.

RemoteDiag never supplies raw SF/FF/CF/FC frames. It supplies UDS PDU plus resolved/pinned transport route. MCU never classifies a UDS payload as positive/NRC/pending/final, does not own P2/P2*/S3 and does not interpret DID/session/security. Only a separately authorized narrow maintenance operation may validate the exact functional `3E 80` pattern; this is not a general UDS engine in MCU.

Initial scope: Classic CAN,11-bit IDs, normal addressing, maximum4095-byte TX/RX UDS PDU. CAN FD,29-bit,extended/mixed addressing,DoIP,ISO-TP extended-length4096+ and arbitrary raw-frame caller APIs are outside this profile.4095 is a deliberately selected profile bound, not a claim about every ISO-TP edition's maximum.

## 2. Concrete bus/address fixture

| Logical bus | Linux interface | Partial-network identifier | ECU | Tester physical TX / ECU RX | ECU physical TX / tester RX | Functional request TX |
|---|---|---|---|---|---|---|
| CAN_1 | vcan0 | PN_CAN_1 | ECU_A |7E0 |7E8 |7DF |
| CAN_1 | vcan0 | PN_CAN_1 | ECU_B |7E1 |7E9 |7DF |
| CAN_2 | vcan1 | PN_CAN_2 | ECU_C |7E0 |7E8 |7DF |

All IDs hexadecimal. Identity key includes **bus plus mapping**, never CAN ID alone: CAN_1/7E8 is A, CAN_2/7E8 is C. LOCAL_TCU has no CAN mapping and never creates an MCU transfer. The registry may contain at most8 responder mappings across the two buses; this initial fixture defines3. Adding a responder requires pinned authorized group/profile configuration, not automatic enrollment by observed CAN frames.

MCU supports one active **main** transfer handle globally. One functional handle may own branches on both buses, with at most8 configured responders total. It arms all responder channels before any branch functional TX, then sends one functional SF per selected bus. A physical handle selects one ECU. No second caller/concurrent-main policy is introduced.

## 3. ISO-TP parameters and observability

| Parameter | Selected profile | Meaning / qualification |
|---|---|---|
| Link | Classic CAN payload8bytes;11-bit normal addressing | vcan has no real radio/bitrate; physical bus arbitration performance is not proven |
| Physical UDS TX/RX size |1..4095bytes inclusive |TX4096 rejected before socket send; incoming oversize is rejected before API publication, never truncated. Kernel may allocate before userspace validation; see bounded kernel gate below |
| Functional UDS TX size |1..7bytes inclusive |Single Frame only; no functional multi-frame transmission |
| Tester receive Flow Control |BS=8,STmin=05 (5ms),WFTmax=0 |Tester emits CTS for ECU response; no generated WAIT policy. Kernel option support/observed wire behavior must be verified |
| Tester TX pacing |Follow the peer's received BS/STmin |Do not force TX_STMIN to ignore peer FC; a peer pacing requirement may exhaust the bounded transfer budget |
| Padding |TX padding00, fixture DLC8 |RX padding content is not semantically part of PDU. Strict content validation disabled in this profile; malformed PCI/length still errors |
| Transport FC-wait watchdog |1,000ms from FF/block boundary while awaiting FC |Chosen failure ceiling, not ISO-mandated number; actual kernel timing/errno is recorded by capability tests |
| Transport consecutive-frame watchdog |1,000ms from FF/previous CF while incomplete |Separate from an empty UDS-response wait before any SF/FF; wrong sequence and timeout are transport failures |
| Full outgoing PDU budget |default5,000ms after transport dispatch, bounded by handle lifetime |Includes peer FC/block/pacing delay; budget is not UDS P2. Configure shorter only with explicit profile change |
| Full incoming PDU watchdog |5,000ms from initial FF, bounded by handle lifetime |A long response cannot extend context forever; abort/fault safely if kernel activity cannot be stopped immediately |
| Main handle lifetime |1..30,000ms from BeginTransfer admission |Caller supplies bounded deadline; includes Begin validation/arming/TX and Read waits, not just PDU wire time |
| MCU API chunk payload |1..256bytes for DATA |Only split **already complete** ISO-TP PDU. A4095-byte PDU yields15 chunks256 plus final255 |
| Retained stream data |64KiB PDU payload and32 complete response PDUs per handle |Up to512 DATA descriptors (32×16); metadata/event pools separately bounded by shared contract. Terminal record reserved outside payload/event credit; no silent overwrite |
| API read wait |0..1,000ms per ReadChunk |Never implicitly extends handle lifetime;0 is nonblocking |
| Channel quiet guard |200ms quiescent interval; maximum2s drain attempt |New observed late transport/frame activity resets quiet timer; if no safe release within2s, quarantine affected channel and reject reuse |

With4095bytes, FF carries6data bytes,585CF carry the remaining4089bytes;5ms pacing costs about2.925s before FC/scheduling overhead. Thus5s is feasible for controlled vcan fixture traffic with prompt peers, not a promise under arbitrary bus load or maximum legal peer delays. Measure actual scheduling and timer support before acceptance.

Kernel buffer profile: set requested SO_RCVBUF/SO_SNDBUF=16384 bytes on each of at most8 physical ISO-TP sockets and2 raw functional TX/observer sockets; verify returned/effective values≤32768 bytes per direction. Requested values are Linux accounting limits, not proof of exact physical allocation. At most one active ISO-TP reassembly per receiver; verify/configure kernel per-socket PDU allocation ceiling≤32768 bytes before advertising ready (a kernel with fixed4095 is acceptable). This bounds configured socket allowance≤640KiB plus≤256KiB incomplete-PDU capacity for8receivers, separately from userspace retained64KiB. If runtime/kernel cannot establish a bounded maximum or options are clamped incompatibly, capability is NOT_READY/BLOCKED and profile/implementation must be reviewed. Do not invent a universal socket option: use verified kernel behavior/module settings as applicable. Incoming4096 may already be allocated by kernel; it still cannot be published as a valid4095 response.

Transport watchpoints above describe required externally visible ceilings. Linux may expose fixed internal timeout constants rather than setter APIs; do not invent socket options for them. A service watchdog may impose an earlier safe cancellation/quarantine boundary. If observed kernel behavior cannot meet the selected ceilings or reports insufficient cause detail, mark capability unsupported and revise implementation/profile explicitly, not silently relabel a generic timeout as a precise ISO timer event.

## 4. Synchronous transfer and API-chunk contract

The integrator's shared ADA/RemoteDiag/MCU API contract is authoritative for field names/encoding. The semantics below allocate MCU transport behavior and must remain consistent with that shared contract.

### 4.1 Main operation sequence

1. Caller holds required partial-network acquisitions; MCU validates caller, registry/profile revision, branch targets, payload bounds and resource availability.
2. `BeginTransfer` reserves one main handle, arms **all** configured RX channels, then transmits physical request or one functional SF per bus branch. Arming failure before any TX returns explicit failure and sends no branch.
3. Begin synchronously returns handle/generation and per-branch TX result/timestamps, including partial-dispatch failure if an earlier branch transmitted before another failed. Once anything may have transmitted, result does not claim no ECU action. No automatic UDS resend.
4. `ReadChunk(handle,cursor,max_wait_ms)` returns immutable stream records, or nonterminal NO_DATA; caller repeats until operation policy closes/cancels or lifetime terminal event. Complete UDS response processing policy belongs ADA, not MCU.
5. `AckRecords` acknowledges accepted stream records by monotonic sequence. Only a contiguous acknowledged prefix advances release, and a complete-PDU payload allocation is released only after all its chunks are acknowledged. Acknowledging early chunks does not pretend the fullPDU buffer was partially freed. Caller acknowledges only after copying/accepting the data in its own bounded buffer.
6. `CloseTransfer` ends observation normally; `CancelTransfer` requests stop without undoing transmitted data. Both invalidate future dispatch, preserve safe stream/final error semantics and start/continue drain/guard. Handle clean-up and request side effects are different concepts.

### 4.2 Identity, immutable records and completion

- Begin has caller identity,operation_id,profile/route revision,addressing,payload,branch mappings and lifetime. `(caller,operation_id)` is idempotent within one MCU boot: retry with identical canonical content returns same handle/status, **not retransmit**; different content returns ID_CONFLICT. Restart changes MCU boot generation; no cross-boot idempotency/resume promise.
- Context handle includes boot generation and is unguessable/ownership-checked. Source MCU route ID and bus/CAN metadata come from observed configured receive channel, not caller assertion or UDS data bytes.
- Stream sequence/cursor is unsigned64 starting0. DATA record carries `response_id`,source ECU,bus,configured RX CAN ID metadata,complete-PDU receive timestamp,total PDU length,offset,payload bytes and`end_pdu`. The shared reference header is64bytes, networkbyteorder: versionu16,typeu8,flagsu8,bootid16,transferu64,sequ64,responseidu32,busu16,responderu16,offsetu32,totalu32,datalenu16,resultcodeu16,rx_completed_monotonic_nsu64. RX CAN ID is resolved by pinned bus/responder profile or associated metadata; do not add an undocumented extra header field.
- All chunks of one `response_id` describe one fully reassembled PDU with stable bytes/total length and are contiguous in stream order. Offset0 starts a PDU; successive offsets are0,256,...; nonfinal chunk length256. end_pdu flagbit0 is set iff offset+length=total. Response IDs increase within handle; sequence is global across all stream records. Each next chunk continues exactly. Data record may be re-read with same sequence before acknowledgement and is byte-identical, with no destructive pop.
- `end_pdu=true` terminates one response, **not the main handle or functional collection**. Multiple complete PDUs can arrive from one responder (for example pending followed by final); MCU does not parse them. Only explicit TERMINAL record describes closed/cancelled/expired/faulted handle.
- `NO_DATA` means no record became available within that read's bounded wait; it is neither UDS timeout nor terminal success. An active-phase read reaching lifetime creates/returns terminal as cursor permits; retained data remains drainable for5s after terminal without restarting RX. Pastterminalcursor returns canonical END_OF_STREAM, not indefinite wait.
- Requesting an acknowledged/released prefix returns `CURSOR_EXPIRED` and known contiguous release position, not fabricated replay. Future/invalid cursor returns CURSOR_AHEAD. Acknowledgements are idempotent; skip-ahead acknowledgements cannot release missing records.
- Terminal stops RX immediately and retains result/terminal stream for5s, not extended by reads, then auto-closes. Explicit Close deliberately discards remaining records and invalidates data handle. Close/Cancel acknowledgment≤100ms starts cleanup asynchronously; Cancel preserves terminal result retention unless subsequently closed. An operation tombstone retains idempotency/status300s. Pool capacity is bounded by shared contract; reject new Begin rather than evict required live tombstones.
- No new main transfer until prior data slot is closed and channel guard clears. Network pin lasts at most30s admitted transfer+2s guard=32s;5s retained result does not pin network. Close of unconsumed results is caller-chosen loss of that API data, not an ECU error.

### 4.3 Two meanings of partial data

**Incomplete ISO-TP:** kernel normally returns a complete reassembled PDU or an error. It may discard incomplete fragments internally. MCU does **not** promise to expose partial ISO-TP bytes on sequence/CF-timeout failure; report transport error, source and safe counters/timestamps.

**Incomplete MCU API delivery:** kernel has supplied a complete4095-byte PDU, but RemoteDiag receives only the first chunks before its own budget expires. RemoteDiag may return those copied bytes as incomplete API-delivery data with response ID/source/expected length/received length. It must not validate them as a complete UDS response. MCU can still hold a complete PDU while RemoteDiag result is incomplete. A subset of fully delivered functional responses is a third independent case, not an ISO-TP fragment error.

## 5. Functional receiving, isolation and late data

- MCU opens one physical response receiver per configured responder before functional SF transmission. A response fromA on CAN_1/7E8 is reassembled with FC transmitted on CAN_1/7E0; B uses7E9/7E1; C uses CAN_2/7E8/7E0. Never send FC on functional7DF.
- Functional SF transmit uses `CAN_ISOTP_SF_BROADCAST` only if verified on selected kernel; otherwise a bounded SocketCAN raw transmitter generates the single permitted SF. It does not become a second userspace ISO-TP reassembler. Physical RX channels remain CAN_ISOTP-owned; avoid duplicate RX stack endpoints that could emit duplicate FC.
- Unknown responder CAN IDs are not enrolled into active result stream. Drop/count safely at bus-monitor scope; MCU can attribute only configured channels. Missing a configured ECU response is not a fabricated ECU negative response.
- One main handle globally prevents physical/functional overlap from competing on shared responder channels. Exact functional `3E 80` maintenance is a narrow exception: authenticated maintenance path, configured group, required PN ready, raw SF TX serialized with main frame transmission, no general payloads or receive collection/P2 wait. No periodic scheduler in MCU; ADA decides when needed.
- Maintenance must not overwrite/reserve new main response identity or steal physical response receivers. CAN frame transmission is serialized, but keepalive must not be blocked behind a long ordinary main UDS response wait. Eventual scheduling needs an implementation latency budget validated in shared timing profile.
- Close/Cancel stops accepting new response PDUs for the old logical result and requests transport cancellation. Buffers may still receive late wire activity; they are discarded/counted, not attached to a future handle. Release a channel only when kernel transport is quiescent and then quiet for200ms. Late activity resets quiet timer, with maximum2s drain attempt before quarantine/unavailable.
- The200ms guard is a **controlled test-fixture late-response bound**, not proof generic UDS correlation is solved. UDS wire carries no general operation_id. An old same-SID/same-echo response arriving after the guard may be indistinguishable from a new response. Production-strength prevention needs a stronger target/profile/recovery assumption; document that risk instead of claiming MCU token appears on CAN.
- If Linux close/cancel blocks or kernel cannot confirm transmitter quiescence, keep affected channels unavailable and do not acknowledge safe reuse. Cancel acceptance does not claim instant cessation of all wire traffic or rollback of ECU effects.

## 6. Requirements and planned verification

| ID | Required behavior | Verification scenario |
|---|---|---|
| SWE-MTR-001 | Enforce configured Classic CAN11bit normal-addressing scope and PDU size1..4095 before caller-controlled unbounded allocation/TX; unsupported TXprofile/4096/empty payload rejects with no request CAN frame. Oversize incoming PDU is rejected before API publication and reported, never silently truncated | V-MTR-01 |
| SWE-MTR-002 | Resolve response identity by bus+configured physical channel and pinned route revision; A andC using same CAN IDs remain distinct | V-MTR-02 |
| SWE-MTR-003 | Handle one active main transfer globally, spanning≤2 branches and≤8 configured responders total; reject BUSY/capacity before TX, no unbounded lower request queue | V-MTR-03 |
| SWE-MTR-004 | Validate/arm all branch receivers before any request send; record branch TX results and monotonic TX completion individually | V-MTR-04 |
| SWE-MTR-005 | For physical transfer use kernel CAN_ISOTP segmentation/FC/reassembly with receive BS8/STmin5ms, respecting peer FC while transmitting | V-MTR-05 |
| SWE-MTR-006 | Functional transmission is one SF≤7bytes per selected bus; reassemble multi-frame response independently per configured responder and send physical FC | V-MTR-06 |
| SWE-MTR-007 | Emit TX completion only from verified driver/transport completion evidence, not merely IPC acceptance. Capability inability gives explicit error/unsupported outcome, never fake timestamp | V-MTR-07 |
| SWE-MTR-008 | Preserve opaque response bytes and observed source metadata; do not classify SID/NRC78/UDS success in generic transport path | V-MTR-08 |
| SWE-MTR-009 | Return API DATA chunks≤256 only from complete kernel PDU; retain immutable response identity/length/timestamp across chunks | V-MTR-09 |
| SWE-MTR-010 | Implement cursor-based immutable read, contiguous-prefix ack and distinct NO_DATA/end_pdu/TERMINAL behavior; replayed Begin does not resend | V-MTR-10 |
| SWE-MTR-011 | Enforce64KiB PDU-payload/32PDU cap with bounded512 DATA descriptors and reserved terminal-error metadata; on capacity exhaustion terminate RX_BUFFER_FULL, stop admitting more receive data and report error, never overwrite unseen data | V-MTR-11 |
| SWE-MTR-012 | Distinguish transport TX/FC/CF/sequence/link errors from UDS response wait expiry and ECU NRC; preserve errno/detail when mapping lacks precise evidence | V-MTR-12 |
| SWE-MTR-013 | Enforce bounded handle/transport/read deadlines without resetting lifetime on each API call/chunk/pending response. Bound per-read wait by remaining lifetime | V-MTR-13 |
| SWE-MTR-014 | Close/Cancel are idempotent for owned handles; do not retransmit or promise undo. Reuse waits for quiescence/200ms guard; repeated late activity exceeding2s quarantines channel | V-MTR-14 |
| SWE-MTR-015 | Context/operation/cursor checks reject wrong caller, old boot generation, collision and malformed chunk requests; faults never cause cross-caller data release | V-MTR-15 |
| SWE-MTR-016 | Count/drop unknown responder data, preserve bus isolation and never create a valid PDU from incomplete ISO-TP frames or fabricated partial bytes | V-MTR-16 |
| SWE-MTR-017 | Narrow functional3E80 maintenance bypass respects configured bus/group/PN readiness, no main context mutation, no P2 wait or autonomous keepalive timer | V-MTR-17 |
| SWE-MTR-018 | Runtime kernel/PN/link failures invalidate affected transfer/channel and report structured reason; restart clears handles/generations, never automatically retries a UDS action | V-MTR-18 |
| SWE-MTR-019 | Kernel capability/config errors block advertised profile readiness instead of silently falling back to incompatible ISO-TP/padding/timer behavior | V-MTR-19 |
| SWE-MTR-020 | Cancel/resource cleanup closes sockets/releases owned RX state and bounded buffers only after required result retention/guard policy; health/status exposes leaks/quarantine/overflow counters | V-MTR-20 |

### Error taxonomy

Configuration/API errors: BAD_ARGUMENT,UNSUPPORTED_PROFILE,INVALID_ROUTE,STALE_ROUTE,PN_NOT_READY,BUSY,ID_CONFLICT,UNKNOWN_HANDLE,WRONG_OWNER,CURSOR_AHEAD,CURSOR_EXPIRED.
Transport/lifetime outcomes (map to canonical ICD codes): TX_TIMEOUT,FC_TIMEOUT,CF_TIMEOUT,SEQUENCE_ERROR,FC_OVERFLOW,FC_WAIT_UNSUPPORTED,LINK_DOWN,KERNEL_IO_ERROR,RX_BUFFER_FULL,TRANSFER_EXPIRED,CANCELLED,CHANNEL_QUARANTINED.
These are semantic labels to map into the shared contract, not ISO NRCs. Emit a precise timeout/sequence cause only when kernel error/capture evidence supports it; otherwise preserve generic KERNEL_IO_ERROR and raw errno. Numeric encoding is owned by shared error contract. Missing response before any ISO-TP SF/FF is **not CF_TIMEOUT**; it remains an empty stream until caller policy closes or handle lifetime expires.

## 7. Golden CAN frames and segmentation fixtures

All CAN IDs hexadecimal, DLC8, normal addressing; padding00 for fixture transmission. PDU data is shown separately from PCI. For ECU C use the same7E0/7E8 IDs on **vcan1**, not vcan0.

### 7.1 Physical ReadVIN and20-byte response on CAN_1

VIN fixture ASCII`TCUDEMO0000000001` is17bytes. Response PDU is20bytes: SID62,DIDF190 and VIN. No API header appears on CAN.

| Order / sender | CAN ID | Data bytes | Meaning |
|---|---|---|---|
|1 Tester→A |7E0 |`03 22 F1 90 00 00 00 00` |SF payload3:22F190 |
|2 A→Tester |7E8 |`10 14 62 F1 90 54 43 55` |FF total0014=20,first6PDU bytes |
|3 Tester→A |7E0 |`30 08 05 00 00 00 00 00` |FC CTS,BS8,STmin5ms |
|4 A→Tester |7E8 |`21 44 45 4D 4F 30 30 30` |CF sequence1,7PDU bytes |
|5 A→Tester |7E8 |`22 30 30 30 30 30 30 31` |CF sequence2,remaining7PDU bytes |

Complete API PDU:`62 F1 90 54 43 55 44 45 4D 4F 30 30 30 30 30 30 30 30 30 31`. Size20, one API DATA chunk with offset0,total_length20,end_pdu=true. This does not itself close the main handle.

Negative response example fromA:`03 7F 22 31 00 00 00 00` on7E8 gives opaque PDU`7F 22 31`; MCU does not interpret31. Pending example`03 7F 22 78 00 00 00 00` likewise yields an ordinary complete response record; a later final PDU gets another response_id on the same still-open handle.

### 7.2 Functional ReadVIN with independent responders

Transmit exactly once on7DF per selected bus:`03 22 F1 90 00 00 00 00`. On CAN_1 A/B may return their20-byte responses interleaved:

- A FF7E8→tester FC7E0; B FF7E9→tester FC7E1.
- Each response has its own sequence counter/buffer/source identity. A CF sequence1 must not advance B's sequence.
- CAN_2 C uses7E8→FC7E0 independently; same ID bytes do not collapse A/C identities.
- A/B/C silence is not a transport response PDU. Unknown7EA does not enroll ECU D.
- Functional8-byte UDS request is rejected before CAN transmission, not segmented to functional FF.

### 7.3 Maximum4095-byte transport pattern and sequence wrap

Transport-only fixture PDU is `payload[i]=i mod256` for indices0..4094. It need not be valid UDS and is exercised through authorized transport test controls, not bypassing normal ADA request validation.

- FF: `1F FF 00 01 02 03 04 05` —12-bit payload length0FFF=4095.
- CF#1:`21 06 07 08 09 0A 0B 0C`.
- CF#15:`2F 68 69 6A 6B 6C 6D 6E`.
- CF#16:`20 6F 70 71 72 73 74 75` —sequence wraps F→0, not F→1.
- CF#17:`21 76 77 78 79 7A 7B 7C`.
- CF#584:`28 F7 F8 F9 FA FB FC FD`.
- CF#585/final:`29 FE 00 00 00 00 00 00` —onlyFE is PDU data; final6zeros padding excluded from reconstruction.
- With BS8, receiver sends initial FC and another after each nonfinal block of8CF:74CTS frames in total. Response reconstruction is exactly4095bytes, not4101 with final padding.
- API splitting is15×256bytes and final255bytes,offsets0,256,...,3840; each chunk retains same response_id,total_length4095. API chunk boundaries do not match CAN frame boundaries.

## 8. Kernel and environment capability gates

Before implementation claims support, record Ubuntu release,kernel,architecture,CAN_ISOTP module/build flags and observed socket options. Required gates:

1. CAP_NET_ADMIN in isolated test setup creates vcan0/vcan1 and brings links up; SocketCAN/CAN_ISOTP sockets bind actual interface indices. Missing privilege is BLOCKED, not permission to modify unrelated host routes/interfaces.
2. Verify4095byte TX/RX,Classic CAN/normal-addressing,BS/STmin options,padding handling and sequence error propagation with golden captures. CAN_ISOTP_RECV_FC must produce selected FC. Avoid user-space duplicate FC responder on the same tester receive channel.
3. Verify TX-completion evidence: `CAN_ISOTP_WAIT_TX_DONE` where supported and empirically correct; raw functional TX uses verified local TX confirmation/echo. A successful write alone is not automatically proof of final transmission. If no adequate confirmation exists, fail required capability rather than start P2 on an invented time.
4. Verify functionalSF option availability. `CAN_ISOTP_SF_BROADCAST` absent may use bounded rawSF TX only; do not use unsupported CF-broadcast or pretend FD/extended-length support.
5. Verify cancel/close/read interruption and kernel socket-release behavior within resource budget. A blocking close may require isolated worker/descriptor lifecycle in SWE.2; caller API must remain bounded and channel unavailable until safe.
6. Verify interface-down and missing FC/CF/sequence fault errno semantics. Linux versions may report different details; document mapping and raw evidence rather than promise identical errno everywhere.
7. Verify8configured responder channels/2bus branch collection with one main handle and concurrent narrow maintenance. Validate no CAN channel collisions,wrong-source FC or cross-bus result corruption.

No gate has been run for this draft. vcan verifies stack/protocol/frame behavior, not actual transceiver timing, power behavior, bus-off electrical effects or real bus throughput. Link-down injection and kernel faults are labeled simulated equivalents, not physical bus-off certification.

## 9. Verification catalogue

| Scenario | Procedure / expected evidence |
|---|---|
| V-MTR-01 | Physical lengths1/7/8/4095 succeed within valid fixture;0/4096 and functional8 rejected before send. Capture no forbidden frames |
| V-MTR-02 | A onvcan0 andC onvcan1 reply using7E8 simultaneously within one functional handle; distinct source/bus records |
| V-MTR-03 | Busy secondBegin fails without send; one handle may reserve2branches and≤8receivers, ninth rejected |
| V-MTR-04 | Inject receiver-arm failure before TX; zero frames. Inject second-branch send failure after firstTX; partial-dispatch result contains both branch outcomes |
| V-MTR-05 | Golden physicalVIN and4095pattern,FC block count/pacing,sequence wrap and payload checksum/correct reconstructed length |
| V-MTR-06 | FunctionalSF before rapid A/B responses; all RX armed beforehand,interleavedFF/CF handled with correct physicalFC |
| V-MTR-07 | Compare BeginTX completion with candump/verified driver confirmation; no timestamp emitted merely for API queue admission |
| V-MTR-08 | Positive/NRC31/NRC78/arbitrary bytes yield opaque completePDU records; no transport-synthesized final ECU result |
| V-MTR-09 | Delay MCU API delivery after complete4095reassembly;Remote obtains bounded prefix then readtimeout; expected partialAPI classification,not false partialISOtp |
| V-MTR-10 | Samecursor reread returns same immutable record;ack duplicate safe;releasedcursor error;end_pdu notTERMINAL;Begin retry no duplicateCANsend |
| V-MTR-11 | Peer emits many PDUs while caller does notack;64KiB/32PDU ceiling returnsRX_BUFFER_FULL plus terminal evidence,no silentoverwrite/unboundedRAM |
| V-MTR-12 | DropFC;injectFCoverflow/WAIT;dropCF;wrongCFsequence;linkdown. Capture precise error where supported and genericrawerrno otherwise |
| V-MTR-13 | RepeatedReadChunk and completePDUs cannot extend absolute lifetime;oneRead maxwait1000;cancel during blocked TX yields boundedAPI behavior |
| V-MTR-14 | Late oldresponse during200ms guard resetsquiet;continuouslate beyond2s quarantines;new request blockeduntilsafe. Late beyondfixturebound documentednotclaimedsolved |
| V-MTR-15 | Wrongcaller/bootgeneration/cursor/opIDcontent conflict;no memory/data leakageorCANsend |
| V-MTR-16 | Unknown7EA;malformedFF;incompletekernelPDU;no inventedresponder or validpartialpayload |
| V-MTR-17 | While main responder pending, authorized functional3E80 sent on preparedbus without resetting main handle or consuming/clearing itsresponses;othermaintenancepayload rejected |
| V-MTR-18 | CrashMCU/linkloss;invalidatesgeneration,callergets error,no autoUDSreplay |
| V-MTR-19 | Run kernel feature matrix;unsupported option/TXconfirmation explicitlyblocks readinessratherthan fakePass |
| V-MTR-20 | Repeatedstart/cancel/close/restart:FDs,buffers,receivers andPNtokensreturn toboundedbaseline;faultedchannelvisible |

Verification results are **NOT RUN**. Future evidence must include exact MCU/profile/kernel revisions,scenario seed,rawCAN capture,API transcript,clock/timer readings and resource measures. This document specifies the transport slice; ADA operation-specific functional completion, route/network acquisition policy and full shared API lifetime/error encoding remain owned by their corresponding specs, not silently inferred from a CAN frame example.
