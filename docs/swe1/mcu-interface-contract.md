# MCU API / data-record ICD — MCU-SIM-1, version 1.0

Date:2026-11-22. Status: selected engineering contract under user delegation; reviewable, not implemented or ISO compliance evidence. Read [MCU requirements](mcu-requirements.md), [network profile](mcu-network-profile.md) and [transport profile](mcu-transport-profile.md). MUST/SHALL statements below define the project interface. JSON examples and record layout are original project design, not ISO wire formats.

## 1. Roles, binding and clocks

- ADA authenticated role NETWORK_MANAGER: GetCapabilities/GetNetworkState/AcquireNetwork/RenewNetwork/ReleaseNetwork/SendMaintenance.
- RemoteDiag role DIAG_BRIDGE: BeginTransfer/ReadChunk/AckRecords/GetTransfer/CancelTransfer/CloseTransfer; uses ADA-granted PN tokens, cannot renew/release ADA ownership.
- TEST_ADMIN may configure fault fixtures/reset isolated state while inactive. No public unauthenticated endpoint, caller-provided role string or arbitrary shell command.
- API operations are synchronous. MCU may process I/O/control concurrently internally; this is not a generic multi-caller business profile. A blocked ReadChunk cannot prevent CancelTransfer or PN management from being served within their budgets.
- MCU-SIM-1 runs on the same BBB Linux host/clock domain as ADA and RemoteDiag. Deadlines/timestamps are CLOCK_MONOTONIC nanoseconds; UTC has no role. MCU boot UUID changes on service restart, independently of kernel boot.
- Semantic API and binary data record are normative. **Optional reference binding** for the simulator is local Unix SOCK_SEQPACKET with request/reply JSON, not a mandate for all platform IPC. Alternate CommonAPI/etc binding must preserve semantics and tests. No CAN PCI appears in UDS payload/API chunks.
- Control envelope: `api_major:1`, `rpc_id` (unique per call), `caller_instance_id`, `expected_mcu_boot_id` (all calls except initial GetCapabilities), `call_deadline_mono_ns`, `operation`, `arguments`. Caller identity is verified against authenticated channel/instance registration, not trusted from the JSON string.
- Reply: same rpc_id, `mcu_boot_id`, numeric `code`, symbolic `error`, `result` or null. Long IDs/deadline timestamps are decimal strings; UUIDs canonical text; byte strings uppercase even-length hex without whitespace; lengths are nonnegative integers. No secrets in error details. Control message maximum64KiB encoded. Unknown major/operation rejected; optional unknown fields ignored only if declared optional, required fields/types validated before mutation.
- `call_deadline_mono_ns` is checked before operation admission and during waits; a delayed expired request never starts a new action. Method budget begins at MCU entry but cannot outlive supplied absolute deadline. In reference healthy load, reply transport overhead allowance20ms must be reserved by caller outside method wait; if no such budget exists, reject/shorten wait instead of overrunning silently. Real-time guarantees are not claimed.

GetCapabilities/GetNetworkState/RenewNetwork/ReleaseNetwork/GetTransfer/AckRecords have100ms method ceiling under normal reference load (or earlier caller deadline); they never wait for a full transfer/network shutdown. Acquire/Begin/Read use their explicit bounded waits below. Configuration/fault-test methods are not callable through the ordinary data role.

Identifiers (rpc_id, caller_instance_id, acquire/renew/operation_id, network/group names) are1..64 ASCII bytes, excluding control characters; boot UUID has canonical36-character text. Opaque lease tokens≤128 ASCII bytes, error detail≤256 UTF-8 bytes, each idempotency metadata entry≤4096bytes and never retains a whole diagnostic payload. Store a fixed-size content fingerprint over normalized typed arguments, not arbitrary JSON text/key order; route branches are unique and canonically sorted bybus. Cache limits apply separately to network acquisition/renewal records and Begin records,1024 each; no unbounded third replay cache. Caller-supplied oversized identifiers fail before side effects.

## 2. Selected limits

| Parameter | Value / meaning |
|---|---|
| Main active transfer |1 globally, possibly spanning2 configured CAN branches, max8 configured responders total |
| Main TX/RX lifetime |1..30000ms from Begin admission; not reset on chunks, read, ACK or renew |
| Begin TX budget |1..5000ms, no more than remaining transfer/call budget |
| Read wait |0..1000ms each; effective=min(requested wait, call remainder, transfer remainder) |
| UDS PDU |1..4095bytes; functional TX≤7bytes in selected Classic CAN profile |
| API chunk payload |1..256bytes, fixed256 except last |
| Buffered data |≤65536 UDS payload bytes and≤32 complete PDU objects per transfer; no unbounded kernel/userspace staging |
| Descriptor/event bound |≤512 DATA descriptors (32*ceil4095/256),≤32 nonterminal error events; one separately reserved terminal record |
| Terminal result retention |5000ms from terminal state, not extended by reads; no transfer RX/network pin during retention |
| Close/Cancel control |≤100ms MCU method budget, return before caller deadline; guard/drain continues bounded internally |
| Channel quarantine |200ms quiet since last received diagnostic frame after close; maximum2000ms total, then affected channel FAULT/reset required |
| Operation tombstones |300000ms after operation terminal and resources released; max1024 Begin IDs, reject new Begin on safe-cache capacity exhaustion |
| Disconnect |Detected RemoteDiag instance loss grace5000ms, then cancel; hard transfer deadline remains independent bound |

These values are selected profile parameters, not ISO minimum/maximum timing rules. Kernel socket resource buffers are separately bounded in transport profile; data-byte quota is not a statement about total RSS.

Resource states (MCU management only): ADMITTED/TRANSMITTING/RECEIVING, TERMINAL_RETAINED, CLOSED. Admission publishes operationID→handle before blocking TX so GetTransfer/CancelTransfer(operation_id) can reconcile a lost Begin reply. Close/Cancel also accept same-owner operation_id if the handle is unknown; an unknown query never proves the wire request was not sent. Resource state is not an added tester progress model.

## 3. Network methods

Detailed semantics, generation/retry/refholds and fixtures are in [MNET-1](mcu-network-profile.md).

| Operation | Inputs | Success / failure contract |
|---|---|---|
| GetCapabilities |Expected major; no boot required for initial connect |Returns fresh boot UUID, profile/config revision, supported buses/targets/networks, numeric limits, error dictionary and transport feature support; never reports unsupported kernel feature usable |
| GetNetworkState |network_id; optional same-owner acquire_id |Current OFF/STARTING/READY/STOPPING/FAULT, epochs/reason; authorized acquisition outcome only, not another owner's token |
| AcquireNetwork |network_id, acquire_id, attempt_no, expected_profile_revision, requested lease120000ms, call deadline |Wait until READY+committed token or bounded typed failure; max2000ms. Same logical acquisition cannot create duplicate lease. Reply includes lease_token, epoch/generations and remaining lease |
| RenewNetwork |lease_token, renew_id and generations |New120s expiry only once per new renew_id, duplicate returns original result; expired/revoked token never resurrected |
| ReleaseNetwork |lease_token OR same-owner acquire_id, generations |Idempotent admission revocation/cancel pending acquisition; returns bounded remaining transfer-hold indication, not promise immediate interface powerdown |

The acquisition token permits DIAG_BRIDGE delegation only under configured owner→bridge policy; it is not permission to release or renew the ADA lease. Concurrent release vs transfer admission is atomic: admitted first gets finite hold; release first denies new transfer. Unknown acquisition result is reconciled/query/released by acquire_id, never blindly replaced by a new ID. A stale MCU boot returns STALE_GENERATION and never creates resources in the new generation.

## 4. Diagnostic transfer methods

### BeginTransfer

Inputs:

```json
{
  "operation_id": "101",
  "expected_profile_revision": 1,
  "addressing": "PHYSICAL",
  "branches": [{
    "bus_id": 1,
    "network_id": "PN_CAN_1",
    "lease_token": "<ADA granted token>",
    "target_id": 1
  }],
  "uds_hex": "22F190",
  "tx_budget_ms": 5000,
  "lifetime_ms": 15000
}
```

`PHYSICAL` exactly one branch/target. `FUNCTIONAL` one or two branch entries contain configured `group_id` instead of target_id, one request SF per bus branch. Request PDU must be identical across functional branches. Profile registry provides CAN mapping/responder set; caller cannot inject arbitrary CAN IDs inconsistent with selected revision. Capability validation is MCU transport safety, not ADA's service/session policy.

Before any wire effect: validate identity, expected generations/profile, request length/addressing, PN tokens/READY, capacity and main slot; reserve all responder receivers and pins. Arm all receive channels before any functional send. If reservation fails, emit zero CAN requests. After dispatch starts, wire sends are not atomic across buses: a later branch failure is PARTIAL_DISPATCH with individual branch outcomes, never rollback claim.

Return: stable `transfer_handle` (bootUUID +opaque64bit transfer_id), admitted profile revision, per-branch tx outcome/time and remaining absolute lifetime. Successful TX only means transport sent, not ECU processed. MCU does not parse response SID/NRC or wait for a positive ECU result before returning Begin. TX failure can still return admitted handle so caller can inspect/drain/close affected context; pre-admission failure returns no handle.

A fresh Begin absolute call deadline must be in (now, now+5000ms] at MCU entry; an envelope already expired is rejected before admission. RPC ID/deadline are excluded from operation content identity so a bounded reply-reconciliation call may differ without retransmission. Unique operation IDs must not be reused after cache eviction; replay protection is guaranteed within the retained-idempotency window, not as a persistent across-boot exactly-once claim.

Idempotency key=(authenticated RemoteDiag instance, operation_id), content fingerprint includes plan/addressing/branches/PDU/selected budgets. Same key/same content returns SAME handle/current outcome with `replayed=true`, no new CAN request. Changed content→ID_CONFLICT. Expired/cancelled operation retains tombstone and never re-executes on retry. Caller must never reuse IDs within instance, even after tombstone retention; absolute expired RPC deadlines prevent stale delayed calls starting new work. API reply loss uses GetTransfer(operation_id) or repeat identical Begin within retained window, never a fresh operationID used as UDS retry.

### ReadChunk

Inputs: handle, `cursor` unsigned64 (initial0), `max_wait_ms`0..1000. During active TX/RX, wait is clamped to transfer expiry. During TERMINAL_RETAINED, retained records remain readable until retention expiry, not rejected merely because TX/RX lifetime is over; no RX resumes. After the terminal record, the next cursor returns END_OF_STREAM immediately (unless requesting a released prefix, which remains CURSOR_EXPIRED). No implicit cursor increment. Return exactly one immutable record or NO_DATA for nonterminal wait expiry. The server tracks producer next_sequence and a separate consumer next_unread_cursor. Read must not skip an unread record even if later records are already buffered: cursor>next_unread_cursor→CURSOR_AHEAD. Read at next_unread_cursor waits boundedly until its record exists and advances that consumer high-water only when returning the record; a lost reply may be retried at the old retained cursor. Older retained cursors are immutable re-reads. Cursor acknowledged/released earlier→CURSOR_EXPIRED. Handle wrong boot/caller/generation rejected.

DATA records are created only after kernel has delivered a **complete ISO-TP PDU**. MCU partitions that PDU into contiguous≤256byte payload chunks; it does not promise partial FF/CF extraction when kernel reassembly fails. Each response/PDU has a new response_id even when responder/SID repeats, e.g. NRC78 then final are opaque separate PDUs. Chunks of one PDU are contiguous before another PDU's chunks. `response_end` ends one PDU, not the functional transaction. Read retries with same live cursor return identical header/data, including original receive time.

### AckRecords

Inputs: handle and `through_sequence` inclusive. Caller ACKs only after successfully accepting record data into its own context. ACK advances a contiguous prefix only through records returned at least once by ReadChunk, never an unread/future sequence even when that record is already buffered; duplicate/lower ACK is harmless. DATA byte storage/PDU credit is freed only when **all chunks belonging to that complete PDU** have been ACKed; earlier partial ACK does not claim freed memory while a backing buffer remains allocated. Unacked record bytes are never overwritten. ACK retry never repeats CAN transmission.

A late retry of an already-ACKed Read returns CURSOR_EXPIRED, not the next chunk. Caller recovery/rollback after losing its own buffer is not guaranteed by MCU; such caller may terminate and report interrupted rather than silently reconstructing missing data from a released cursor.

### GetTransfer

Owner operationID or handle; returns runtime transfer resource state, per-branch send outcomes, counters/next sequence, retained result availability, terminal reason and remaining budgets. This is MCU management API, not a required tester-facing lifecycle/progress interface. Operation metadata/tombstone contains no arbitrary caller's bytes. GetTransfer never resumes or transmits work.

### CloseTransfer / CancelTransfer

Inputs: handle or same-owner operation_id, reason and call deadline. Both idempotent, bounded synchronous control responses. Close says caller finished consuming/collecting: stop TX/RX, invalidate receive generation, discard unconsumed stream at caller's explicit request and invalidate the data handle. Cancel says abandon remaining execution: stop TX/RX, append CANCELLED terminal and retain prior records/data handle for the same5s terminal-drain window unless caller subsequently closes. Both start bounded channel drain/quarantine. First terminal cause/timestamp is immutable: Cancel on an already-terminal transfer returns its existing disposition without appending another terminal, changing cause or restarting retention/guard. Repeated Close/Cancel never extends retention. Neither undoes ECU effects. API ACK does not promise quarantine already finished; new main admission stays BUSY/CHANNEL_QUARANTINED until slot closed and affected guard cleared. Retry after close uses retained tombstone for same-owner idempotent success. Data reads on closed handle return HANDLE_CLOSED.

On transfer expiry/fatal backend error, stop accepting new transport data and append one terminal record after retained prior records. Resources enter terminal-retention state for5000ms; caller may drain copied complete PDU chunks/errors, then Close. Retention does not renew lifetime or hold PN. After retention auto-close and discard remaining data, with counters/tombstone recording loss. One-main-slot remains occupied until close/autoclose; no hidden second data collection begins.

### SendMaintenance

Only trusted ADA, configured PN tokens, exact functional payload `3E80`, fixed configured group, bounded TX deadline≤100ms and≤1send/group/500ms admission rate (ADA's normal schedule is separate). Does not create a main transfer, its own P2 wait, durable queue, session or autonomous periodic timer. Serialize raw CAN transmit access without disturbing ISO-TP control timing; capacity conflict returns BUSY, never blocks or cancels main transfer to force maintenance.

This narrow lane supports the ISO14229-1:2013 §7.5.6 bypass case without opening general concurrent diagnostic callers. It assumes the configured ECU profile supports valid functional suppressed TesterPresent; it does not promise arbitrary physical3E00 bypass. Unexpected PDUs observed in the main receive context remain raw records for ADA validation; no invented on-wire transactionID proves semantic origin. MCU's allowlist is endpoint safety, not UDS session management.

## 5. Record stream and64byte binary header

This is a project **MCU API record layout**, not CAN/ISO-TP frame layout. Multi-byte integers unsigned network-byte-order. Length exactly64+data_len. Under reference JSON binding `record_hex` encodes the complete binary record; a binary-capable binding may carry same bytes directly. C++ natural struct alignment is not a valid serializer; encode offsets explicitly.

| Offset | Bytes | Field | Rule |
|---:|---:|---|---|
|0|2|api_major|1|
|2|1|record_type|1 DATA,2 TRANSPORT_ERROR,3 TERMINAL|
|3|1|flags|bit0 END_PDU forDATA only; other bits0 inmajor1|
|4|16|mcu_boot_id|Raw UUID bytes; same as admitted handle|
|20|8|transfer_id|Opaque perboot identifier|
|28|8|sequence|Append-only stream sequence from0, including events|
|36|4|response_id|Pertransfer PDU number from1;0 for events|
|40|2|bus_id|Configured bus,0 for transfer-global event|
|42|2|responder_id|Configured ECU identity,0 when event has no identifiable source|
|44|4|offset|DATA offset0,256,...;0 for events|
|48|4|total_length|Complete UDS PDU length1..4095 forDATA;0 for events|
|52|2|data_len|DATA1..256;0 for events|
|54|2|result_code|0 forDATA; canonical error/terminal code for events|
|56|8|rx_monotonic_ns|Complete-PDU receive time, same for all its chunks; event occurrence time for events|

ForDATA: offset+data_len≤total; END_PDU iff equality, no other zero-sized final packet. Example complete4095byte PDU→16records: offsets0..3584 each256bytes, finaloffset3840 length255 withEND_PDU. Complete4096byte PDU is unsupported by selected transport profile; never truncate to4095.

RemoteDiag checks header/schema/handle/source/offset/length and assembles API chunks. It does not build/check CAN PCI. If Remote budget expires after copying some API chunks, return **partial API data +timeout** to ADA under its error contract; partial bytes are not a valid complete UDS response. A reassembly failure before kernel complete-PDU delivery normally yields TRANSPORT_ERROR and no extractable partial PDU bytes. A subset of whole functional responses is a separate partial-collection case.

NO_DATA is a method outcome with no sequence/data, not terminal and not ECU silence proof. TERMINAL resultOK means caller/resource end, never 'ECU diagnostic operation positive'. MCU never auto-completes onSID/NRC. ADA selects first-positive/collection policy and Remote closes context accordingly.

## 6. Stream capacity and generation

Reserve entire PDU storage and all its DATA descriptors atomically before publishing firstchunk. If quota would exceed64KiB/32PDUs/512DATA descriptors, do not publish a truncated PDU: stop new RX. If a nonterminal event slot remains, emit TRANSPORT_ERROR/RX_BUFFER_FULL then the one reserved TERMINAL; otherwise encode RX_BUFFER_FULL directly as terminal reason. Never allocate beyond32events+one terminal. Keep earlier retained records. At32event records, stop with reserved terminal rather than generating error floods. Physical kernel buffers and incomplete reassemblies have separate hard limits in MTR-1.

Queued payload is complete PDUs, not unlimited response history. ACK frees fully consumed PDUs; unacked data is retained until explicit close/5s terminal expiry. No user-visible guarantee to preserve all repeated pending responses if client refuses reads/ACKs; overflow is explicit failure.

MCU restart invalidates network tokens/transfer handles/cursors; caller must GetCapabilities and re-resolve. Reply ID reuse across boots is not valid even if numeric transfer_id repeats. Config changes only while inactive; profile revision pinned for transfer lifetime. On detected bridge disconnect grace5s then cancel; underlying30s deadline always applies. UART/physical MCU connection framing/security is future binding work, not simulated as implemented here.

## 7. Error registry and interpretation

Numeric codes are original MCU API codes, **not NRC values**. Code0=OK. Canonical result table applies to replies and records; detailed cause may specify kernel errno but must not leak credentials/addresses outside permitted diagnostics.

| Code | Symbol | Meaning / caller action |
|---:|---|---|
|1|INVALID_ARGUMENT|Bad required field/length/range; fix input, no side effect|
|2|ACCESS_DENIED|Identity/role/token delegation mismatch|
|3|UNSUPPORTED_VERSION|API/profile feature not supported|
|4|NOT_READY|Service/kernel setup not ready|
|5|BUSY|Main slot/transport resource occupied; no implicit queue|
|6|RESOURCE_EXHAUSTED|Lease/cache/buffer admission bound reached|
|7|API_DEADLINE_EXCEEDED|Call budget ended; query same operation before retrying state-changing call|
|8|UNKNOWN_NETWORK|No configured PN|
|9|NETWORK_START_FAILED|Activation failed; retry only explicit retryable noncommit outcome|
|10|NETWORK_NOT_READY|No valid ready lease/path|
|11|ACQUIRE_ID_CONFLICT|Acquisition identity reused with different content|
|12|ACQUISITION_CANCELLED|Previously cancelled acquisition cannot reopen|
|13|TOKEN_EXPIRED|No new admission/renewal from expired grant|
|14|TOKEN_REVOKED|Released/faulted/owner-revoked token|
|15|STALE_GENERATION|Previous MCU/profile/network generation|
|16|PROFILE_MISMATCH|Expected configuration revision differs|
|17|PROFILE_BUSY|Configuration update while resources active|
|18|ID_CONFLICT|Transfer operation identity reused with changed content|
|19|UNKNOWN_OPERATION|Unknown retained operation/handle; do not assume UDS was never sent|
|20|CAN_UNAVAILABLE|Interface/backend transport failed|
|21|TX_TIMEOUT|Request transmission deadline ended; sent state may bepartial/unknown|
|22|ISOTP_TIMEOUT|Incomplete transport PDU/FC wait expired|
|23|ISOTP_SEQUENCE_ERROR|Consecutive-frame sequence invalid|
|24|ISOTP_FLOW_CONTROL_ERROR|Invalid/overflow/unsupported FC behavior|
|25|RX_OVERSIZE|PDU beyond selected profile capacity; no truncation|
|26|RX_BUFFER_FULL|Cannot retain new wholePDU; terminate explicitly|
|27|NO_DATA|Read wait expired with no next record; nonterminal|
|28|CURSOR_EXPIRED|Requested record prefix already ACKed/released|
|29|CURSOR_AHEAD|Cursor skips beyond next sequence|
|30|TRANSFER_EXPIRED|Absolute TX/RX lifetime ended|
|31|CANCELLED|Explicit abandon/disconnect cleanup|
|32|HANDLE_CLOSED|Explicitlyclosed/expiredretention datahandle|
|33|CHANNEL_QUARANTINED|Endpoint not safe for reuse after old transaction|
|34|INTERNAL_ERROR|Unexpected service failure, no fabricatedUDSresponse|
|35|END_OF_STREAM|Cursor is immediately after terminal record; no more records will appear|

NRCs reside only in opaque UDS bytes. MCU should not label7F2278 final failure or start P2* based on payload. Transport partial data/timeout, network fault and ADA/no-response policy remain distinct. API retryability does not authorize reissuing UDS.

## 8. Reference call sequence

```text
ADA: GetCapabilities -> boot/profile
ADA: AcquireNetwork(PN_CAN_1,acquire_id=a1) -> READY/token
ADA -> RemoteDiag: execution config incltoken,PDU,own timerprofile
RemoteDiag: BeginTransfer(operation_id=r1,PHYSICAL A,...) -> handle/TXoutcome
RemoteDiag: ReadChunk(handle,cursor=0,wait<=remainingbudget)
  record DATA(response_id=1,offset0,total20,end=true)
RemoteDiag: copy bytes; AckRecords(through_sequence=0)
RemoteDiag: returns received PDU toADA under its own contract
RemoteDiag: CloseTransfer -> acknowledged; guardedresource release
ADA: validatePDU; retain/release PN according session/requestpolicy
```

Ordering of final local return vs cleanup must preserve RemoteDiag's deadline; Close is bounded, quarantine is background. Session10/TesterPresent policy belongs ADA; no mandatory tester OpenAccess/CloseAccess.

## 9. Additional deterministic boundary rules

- Default responder numeric IDs for64byte records: CAN_1 id1=ECU_A(7E0/7E8),id2=ECU_B(7E1/7E9);CAN_2 id257=ECU_C(7E0/7E8). Bus IDs1/2, per-bus functional group_id1 maps its configured members. IDs0 remain reserved for source-less event. Config can add responders up to8total while inactive.
- At absolute transfer expiry, append TERMINAL before responding to a cursor waiting for the next event whenever reply budget allows; at an earlier RPC deadline return API_DEADLINE_EXCEEDED without manufacturing a record. A later bounded query/read may drain retained terminal. NO_DATA applies only when neither terminal nor data exists at read-wait expiry.
- Channel quarantineFAULT persists until explicit operator MCU restart/reinitialization with capability checks; a mere PN reacquire cannot declare that transport safe. Closed-data tombstone remains inspectable; no UDS resend after restart.
- Error/status examples in MNET/MTR that are descriptive aliases map to this ICD registry. Unsupported method→UNSUPPORTED_VERSION withdetailunknown_operation; unknown transfer operation identity→UNKNOWN_OPERATION. This distinction does not add unbounded operation discovery APIs.

## 10. Canonical field aliases and transport cause mapping

Companion profile `server_generation` equals `mcu_boot_id`; `profile_generation`/route revision is the pinned `profile_revision` for MCU-SIM-1 (integer monotonically increasing on inactive config install). `network_epoch` is per-PN generation, starts0 after cold MCU start, advances on new successful activation from OFF/FAULT and on hard-fault revocation; STOPPING→READY cancellation without reinitialization keeps epoch. A client must compare returned values, not predict increments.

| Descriptive backend label | Canonical API code | Safe detail |
|---|---|---|
| BAD_ARGUMENT / INVALID_ROUTE |1 INVALID_ARGUMENT |invalid field/route, no payload execution|
| UNSUPPORTED_PROFILE |3 UNSUPPORTED_VERSION |unsupported feature/profile|
| STALE_ROUTE |16 PROFILE_MISMATCH |current revision permitted forcaller|
| PN_NOT_READY |10 NETWORK_NOT_READY |network state/reason|
| WRONG_OWNER |2 ACCESS_DENIED |no other owner token data|
| UNKNOWN_HANDLE |19 UNKNOWN_OPERATION |unknown runtime operation, not proofunsent|
| FC_TIMEOUT / CF_TIMEOUT |22 ISOTP_TIMEOUT |phase FC/CF onlywhen kernel/capture evidence supports|
| SEQUENCE_ERROR |23 ISOTP_SEQUENCE_ERROR |source/channel and safeerrno|
| FC_OVERFLOW / FC_WAIT_UNSUPPORTED |24 ISOTP_FLOW_CONTROL_ERROR |verified FC status detail|
| LINK_DOWN |20 CAN_UNAVAILABLE |bus/interface epoch|
| KERNEL_IO_ERROR / unclassified backend fault |34 INTERNAL_ERROR |safe rawerrno, no fabricated ISO phase|

Error metadata is an API reply/query detail, not appended undocumented bytes to the64byte DATA header. Transport-error records carry canonical result_code and source/timestamp; detailed fault context can be retrieved from GetTransfer while retained. On owner disconnect or epoch loss, server may expose only permitted current/tombstone metadata, never restore removed PDU payload.
