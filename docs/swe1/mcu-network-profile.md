# SWE.1 — MCU simulated partial-network profile MNET-1

Date: 2026-11-22. Status: **derived reference profile under user delegation, for review**; not user acceptance of every default, an AUTOSAR implementation, hardware power controller, ISO timing claim, or executed test result. Owner: mcu-communication-service. Scope closes the network-management behavior portion of DP-008/012; only integrator can mark those DP resolved after cross-review. See [diagnostic proposal](../proposals/diagnostic/architecture.md), [open decisions](../proposals/diagnostic/open-points.md) and [ADA requirements](ada-requirements.md).

Numbers are educational engineering choices, not OEM/ISO defaults. No MCU firmware, real transceiver sleep/wake, vehicle power control or secret/key handling is required. Virtual bus usability and readiness are real testable behavior; naming an interface `vcan0` alone does not prove readiness.

## 1. Scope, ownership and actors

- ADA resolves the required logical network from target/route configuration, calls `AcquireNetwork` directly, waits synchronously for READY, then gives the token to RemoteDiag for an external transfer. Local CURRENT_TCU path never acquires a network.
- MCU owns partial-network state, lease records, readiness/fault checking and transfer holds. Its transport side verifies a valid token before beginning an external request. PN state is not UDS session state and does not imply ECU responsiveness.
- RemoteDiag uses ADA's lease token as authorized delegated transfer context; it does not take ownership of or renew/release ADA's lease. MCU pins that lease for the finite lifetime of an accepted transfer. ADA remains responsible for renewal and final release according to its session-retention policy.
- One authenticated ADA process instance and one authenticated RemoteDiag process instance form this profile. Multiple acquisition IDs and network tokens are supported; a second independent diagnostic caller/tester instance is deferred by DP-015. This does not require an implementation threading model.
- Hardware bus state remains independent of lease demand: a valid lease cannot mask a failed interface or forced test fault. Partial networking is a **project diagnostic-resource contract**, not a claim to implement CAN network-management messages or AUTOSAR PN clusters.

## 2. Configuration and selected reference bounds

Configuration is versioned. `network_id` is stable business identity; `can_channel`/interface are profile mapping. `profile_generation` changes only when a new configuration is installed while the profile is inactive. A service restart always produces a fresh unpredictable `server_generation`, even when configuration did not change.

```json
{
  "profile_id": "MNET-1",
  "schema_version": 1,
  "profile_revision": 1,
  "networks": [
    {"network_id": "PN_CAN_1", "can_channel": "CAN_1", "linux_interface": "vcan0"},
    {"network_id": "PN_CAN_2", "can_channel": "CAN_2", "linux_interface": "vcan1"}
  ],
  "lease_capacity_total": 64,
  "lease_duration_ms": 120000,
  "renew_interval_ms": 30000,
  "caller_disconnect_grace_ms": 5000,
  "network_ready_delay_fixture_ms": 50,
  "network_start_deadline_ms": 1500,
  "acquire_api_max_ms": 2000,
  "stop_grace_ms": 100,
  "ada_acquire_attempts": 3,
  "ada_retry_gaps_ms": [200, 400],
  "idempotency_record_capacity": 1024,
  "idempotency_retention_ms": 300000
}
```

The 64 total capacity includes pending reservations and live/revoking leases across both networks; retrying the same acquisition consumes no additional slot. When the 1024 idempotency records cannot be retained within their mandatory window, reject a new acquisition before side effects rather than evict an unexpired record. Acquisition/release records expire only when terminal and their token/transfer holds are gone. Renewal-reply records instead expire300s after their renewal result even while the parent lease remains active; otherwise normal long sessions would accumulate renewal replies forever. IDs are never reused; all entries share the bounded1024 network-operation pool. If a safe new grant/renewal result cannot be retained, reject before modifying expiry/state. Caller must not reuse an `acquire_id` within a caller instance, even after retention expires.

`network_start_deadline_ms` leaves at least500ms inside the 2s API ceiling for validation/result propagation. Fixture readiness may deliberately fail or exceed the deadline. A startup delay of50ms is a deterministic fixture, not evidence of a real CAN transceiver wake-up time. Monotonic deadlines are mandatory; wall-clock jumps do not extend lease, stop grace or retry deadlines.

One main transfer globally may span at most2 configured CAN buses and8 configured responders. Separate authorized functional `3E80` maintenance sends may reference existing live tokens; they share bounded bus-TX serialization and do not create independent tester ownership. No transfer may remain unbounded: its absolute monotonic end deadline is required by the MCU transfer contract and must not exceed30s after transfer acceptance in MNET-1; synchronous response-read wait is at most1s per call. After the≤30s TX/RX lifetime, transport guard may add≤2s; transfer network pin ends by32s from admission.5s result retention does not pin the network. The transport may complete sooner. Renewal timing is a client obligation, not guaranteed by a sleep interval under an overloaded runtime; unrenewed leases expire as specified.

## 3. Network state model

| State | Meaning / permissible action |
|---|---|
| `OFF` | No available diagnostic network; no live lease/pending activation/transfer hold. GetState and Acquire permitted |
| `STARTING` | Activation has demand but readiness checks/fixture delay incomplete; Acquire waits boundedly, no transfer admitted |
| `READY` | Mapping/interface validated, simulated readiness achieved; transfer admitted only with live matching lease |
| `STOPPING` | No outstanding usable demand, stop-grace timer active; no old released token is usable. Fresh Acquire may cancel stopping if readiness remains valid |
| `FAULT` | Readiness failed or runtime interface/fault invalidated availability. Report reason; no transfer admitted. Get/Release remain valid; a fresh explicit Acquire may initiate recovery |

Transition rules:

1. `OFF + Acquire` reserves an acquisition slot and enters STARTING. The readiness procedure checks configured interface exists, is the expected simulated CAN type, is operational for the adapter, and no forced readiness fault is active. Wait the configured50ms fixture delay; on success commit the lease and enter READY.
2. Additional acquisitions during STARTING share the activation; each has its own reservation/deadline. Canceling one does not cancel another. If all demand disappears, abort activation and return OFF; no late startup completion creates a lease.
3. Failed activation or start deadline→FAULT with typed reason. No granted token and no reserved slot survives failed acquisition. Further attempts may retry only through a fresh invocation under the same pending acquisition identity if the previous attempt was conclusively failed; see idempotency rules below.
4. READY with at least one live lease or accepted transfer hold remains READY. Releasing one token cannot stop a network used by another token/transfer.
5. Last demand disappears→STOPPING for100ms→OFF. Acquire in STOPPING cancels shutdown and returns READY only if current readiness checks still hold; otherwise re-enters STARTING.
6. Interface readiness lost or injected hard fault from STARTING/READY/STOPPING→FAULT immediately. Active transfers fail with the transport/network-fault outcome. Lease demand does not override a real fault. Tokens from the faulted network epoch are revoked; explicit new acquisition/recovery is required.
7. FAULT recovery is demand-driven by Acquire; no infinite autonomous retry. A failed recovery consumes one bounded caller attempt, not an unbounded internal loop.

OFF/STOPPING gate **MCU diagnostic admission and associated resources**. They do not mandate Linux `ip link down` on shared `vcan` interfaces used by other business services. A fixture that changes interface state must own that interface in its test namespace and must never disable it while an MCU transfer hold exists except deliberate hard-fault injection. Unsolicited CAN frame presence alone does not turn OFF into READY.

## 4. Token, acquisition identity and shared use

A lease record has: opaque `lease_token`, authenticated `owner_instance`, client-generated `acquire_id`, `network_id`, `server_generation`, `profile_generation`, `network_epoch`, `expires_at_monotonic`, and state `ACTIVE/REVOKING/RELEASED/EXPIRED/FAULTED`. Wire representation may use relative remaining milliseconds plus generation; caller cannot create a valid token by copying fields.

- Lease owner identity derives from authenticated IPC context, not a trusted request string. A reconnect of the same ADA process instance may present the same owner identity after authentication. A restarted ADA has a new owner instance; it cannot silently resume the old token.
- A fresh acquisition is keyed by `(owner_instance, acquire_id)`. Content identity comprises network ID, profile revision and requested lease duration. MCU's required internal deadline may be narrowed on retries; transport call IDs/remaining wait are not different acquisition content.
- Same key/content while pending joins the same pending outcome; after success returns the same live token and original expiry, without incrementing demand or extending the lease. Use RenewNetwork explicitly to extend it. Each Renew carries owner-scoped `renew_id`; same token/renew_id/content retry returns the original renewal outcome/expiry, not a new extension. Changed renewal content under the same ID is rejected. A new deliberate renewal uses a new renewal ID. Same key but different content→`ACQUIRE_ID_CONFLICT` with no new activation.
- A conclusively failed attempt may be retried with the **same logical acquisition** and a new `attempt_no` only when the returned error explicitly says `retryable=true` and `activation_committed=false`. MNET-1 represents `(acquire_id, attempt_no)` attempt outcome plus one acquisition record, and grants at most one lease for the acquisition. An ambiguous API timeout must not be treated as a conclusive failed attempt or create another logical acquisition before rollback.
- Successful acquisitions, even from one owner/network, produce distinct tokens when acquisition IDs differ. Shared use is demand accounting: repeated Acquire of one ID is not an additional reference; releasing tokenA leaves tokenB intact.
- Tokens are not UDS transport contexts. A transfer separately identifies its MCU context/request and pins the token; matching CAN response source remains transport business. The token does not alter UDS payload or add correlation bytes to the wire.

## 5. Canonical network API semantic contracts

Binding/serialization remains SWE.2. These are synchronous result semantics, not callback/progress requirements.

| API | Required inputs | Result / invariants |
|---|---|---|
| `GetNetworkState` | network ID; optional same-owner acquire ID | network state, server/profile generation, network epoch, readiness/fault reason; if authorized acquisition queried, its pending/active/terminal outcome and token/remaining lease when active. No other caller's token/secret exposure |
| `AcquireNetwork` | network ID, acquire ID, attempt number, expected profile revision, absolute call deadline; authenticated owner | Return READY+token only when readiness actually attained and lease committed. Otherwise typed error before call deadline, ≤2s; no accepted-only success |
| `RenewNetwork` | token, renew ID, expected server/profile/network generations; owner | Extend from MCU processing time by120s only on first valid renew ID when active/unexpired and owner authenticated; duplicate returns original expiry without extending again. No resurrect or implicit network recovery |
| `ReleaseNetwork` | **either** token **or** acquisition locator `(owner_instance, acquire_id)` when token is unknown | Idempotently revoke new-use permission, cancel pending activation and create cancellation tombstone. Return RELEASED/ALREADY_RELEASED with whether bounded transfer holds remain; no new acquire under canceled acquisition ID |

Owner in the acquisition locator is rederived/checked against authentication, not arbitrary impersonation. Allowing release-by-acquisition is necessary to roll back an ambiguous synchronous Acquire timeout where the caller does not know whether a lease was committed. A token-only release contract would leave an avoidable orphan-demand window.

### Uncertain acquisition completion and rollback

- ADA uses one logical acquire ID across its finite preparation sequence. Before each attempt it knows either no previous attempt committed or that previous uncertainty was reconciled.
- On API response loss/timeout, ADA must not blindly issue a fresh acquisition ID. It resolves with same-owner GetNetworkState/acquire-id query, or directly ReleaseNetwork by acquire ID; this cleanup has its own bounded API deadline and cannot send the main UDS request.
- A release cancellation tombstone wins against a delayed Acquire completion: pending operation observes canceled state before committing a token; already committed token is revoked; subsequent same-ID Acquire returns `ACQUISITION_CANCELLED`, not a new network hold. Release reply reports the post-operation state.
- If cleanup API cannot be delivered because MCU is unavailable, return preparation failure with cleanup-uncertain cause, do not send the main request. Eventual service reconnect retries idempotent cleanup; caller-disconnect grace/lease expiry supplies independent bounded recovery. No protocol can promise immediate remote cleanup under permanent service loss; do not claim no orphan at every instant. The contract guarantees no unbounded orphan and no retry-created duplicate lease.
- After confirmed retryable activation failure, ADA attempts up to3 times: attempt1 immediately, then200ms, then400ms gaps. Each call≤2s. Worst-case nominal preparation bound6600ms excluding rollback API, within ADA's separately configured overall request budget. Exhaustion maps to ADA `NETWORK_PREPARATION_FAILED`, preserves MCU cause, and emits no main UDS request. These retry gaps are selected project values, not ISO14229 timers.

## 6. Lease expiry, disconnect and active transfer pin

- Renew every30s while ADA intentionally retains ownership. Expiry is120s since last successful grant/renew. Expiry occurs regardless whether the caller still has a connection; connection presence alone does not renew a lease.
- A positively detected owner disconnect starts a5s grace timer. Reauthentication by the same process instance within grace cancels disconnect cleanup but does not extend lease expiry. After grace revoke all that owner's leases; no new transfer may use them. If disconnect detection is unavailable, normal lease expiry remains the bound. This is not immediate revocation of all tokens merely because one synchronous call timed out.
- At expiry/release/disconnect cleanup, lease enters REVOKING when active transfers exist. No new transfer is admitted; existing accepted transfer holds keep the network resources available until completion or their absolute transfer deadline, max30s of TX/RX plus≤2s guard (pin≤32s). They do not allow token renewal after expiry or new work. Once the transport has closed/drained the accepted context and removed its hold, finalize the token and evaluate last-demand stop grace. PN management does not add another channel-quarantine timer: its100ms stop grace is distinct from the transport late-frame drain/guard (configured by the transfer profile), and cannot start before that guard/pin release makes the PN stop-eligible.
- Transfer acceptance atomically checks ACTIVE token, all generations, READY network, caller permission/delegation and remaining lease; if the lease has expired at that instant, reject without wire transmission. A race between Release and new transfer has a definite admission order: accepted-before-release may finish under its hold; after-release is rejected.
- A forced interface fault overrides a hold and fails the transfer; a stop request cannot silently take down a healthy interface under it. MCU restart invalidates all tokens and transport contexts rather than waiting for lease expiry.

The maximum residual demand after an undetected lost caller is remaining lease≤120s plus already accepted transfer/guard pin≤32s plus100ms stop grace. Positively detected disconnect instead bounds admission revocation at5s; already accepted transfer still has its own finite deadline. These are upper bounds under a functioning MCU scheduler, not power-loss survival promises.

## 7. Normative requirements and traceability

Parent intent: SWE-ADA-006/013, stakeholder STK-005/006/011/020 and diagnostic DP-008/009/012. Exact main MCU parent IDs are supplied by the integrator; this profile must not invent nonexistent approved SYS.2 parents.

| ID | Requirement | Verification |
|---|---|---|
| SWE-MNET-001 | Implement exactly the configured logical-network/channel/interface mapping and reject unknown network before resource reservation | MN-01 |
| SWE-MNET-002 | Report finite OFF/STARTING/READY/STOPPING/FAULT with server/profile/network generations and reason | MN-02 |
| SWE-MNET-003 | Return Acquire success only after READY and commit, within absolute API deadline≤2s | MN-02/03 |
| SWE-MNET-004 | Limit pending+active+revoking lease records across networks to64; reject capacity overflow without activation | MN-04 |
| SWE-MNET-005 | Enforce authenticated owner/acquisition identity and same-content idempotency; do not add references on retry | MN-05 |
| SWE-MNET-006 | Reject changed content under same acquisition identity and preserve original outcome | MN-05 |
| SWE-MNET-007 | Support idempotent cancellation/release by token or same-owner acquisition locator, including delayed-completion races | MN-06 |
| SWE-MNET-008 | Every failed/canceled activation rolls back pending demand; successful but uncertain grant has bounded release/expiry cleanup | MN-03/06 |
| SWE-MNET-009 | Separate acquisition attempts from logical acquisition identity; maximum one granted token per acquisition | MN-05/06 |
| SWE-MNET-010 | ADA-facing network preparation permits3 bounded attempts with200/400ms gaps only after conclusive retryable noncommit; no main UDS transmission after exhaustion/uncertainty | MN-07 |
| SWE-MNET-011 | Lease expires120s after grant/renew and requires explicit authenticated renewal; duplicate Acquire or same renew ID does not extend it again | MN-08 |
| SWE-MNET-012 | Detectable owner disconnect revokes admission after5s grace; same-instance reconnect cancels grace without extending expiry | MN-09 |
| SWE-MNET-013 | One token release/expiry must not stop a network demanded by another live token or accepted transfer | MN-10 |
| SWE-MNET-014 | Accepted transfers pin network through finite RX/TX≤30s plus guard≤2s, total≤32s; revoked/expired lease admits no new transfer | MN-10/11 |
| SWE-MNET-015 | Last demand disappearance starts100ms stop grace; new valid acquire can cancel stop, without resurrecting released token | MN-12 |
| SWE-MNET-016 | Interface readiness loss/hard fault revokes epoch and fails active transport; existing holds cannot hide fault | MN-13 |
| SWE-MNET-017 | Bind each token to generations; MCU restart returns new generation and rejects stale tokens without wire transmission | MN-14 |
| SWE-MNET-018 | Profile change is rejected while any network STARTING/READY/STOPPING or any pending acquisition/lease/transfer hold remains. Inactive coherent update increments profile generation | MN-15 |
| SWE-MNET-019 | Do not expose another caller's tokens, permit arbitrary supplied owner identity, or accept RemoteDiag transfer without an ADA-derived token/delegation | MN-16 |
| SWE-MNET-020 | GetState reflects current internal/OS readiness evidence, not persisted token state; current records initialize empty after restart | MN-14 |
| SWE-MNET-021 | Never require real MCU firmware, vehicle power action, ECUReset side effects or AUTOSAR PN signaling in MNET-1 | MN-17 |
| SWE-MNET-022 | API errors remain platform typed errors, not invented ECU NRC; ADA preserves network cause beneath NETWORK_PREPARATION_FAILED | MN-03/04/16 |
| SWE-MNET-023 | Bound idempotency records to1024, retain terminal records at least300s after final demand ends, reject new acquisition on safe-capacity exhaustion | MN-18 |
| SWE-MNET-024 | Runtime deadlines use monotonic time; UTC adjustments cannot extend readiness, lease, retry or stop windows | MN-19 |

## 8. Error examples — not ISO NRC

| MCU API error | Example / behavior | Retry rule |
|---|---|---|
| `UNKNOWN_NETWORK` | PN_CAN_9 not configured, no resource state change | Nonretryable until configuration fixed |
| `PROFILE_MISMATCH` | Expected revision1, current2 | Resolve new route/profile first |
| `NETWORK_START_FAILED` | Injected startup failure; rollback complete, committed=false | Retryable if explicitly flagged |
| `NETWORK_NOT_READY` | Interface absent/down or stop/forced fault context | Retryability returned with cause; no UDS send |
| `RESOURCE_EXHAUSTED` |64 leases or1024 retained acquisition records occupied | No busy loop; admission fail |
| `API_DEADLINE_EXCEEDED` | Acquire caller budget expired; commit status may be UNKNOWN | Reconcile/cancel acquisition before another logical acquire |
| `ACQUIRE_ID_CONFLICT` | Same owner/id requested PN_CAN_1 then PN_CAN_2 | Nonretryable misuse |
| `ACQUISITION_CANCELLED` | Acquire completion arrives after release tombstone | Fresh logical operation needs new acquisition ID |
| `TOKEN_EXPIRED` / `TOKEN_REVOKED` | Renew/send using expired/released/faulted token | No resurrection; fresh Acquire if business still eligible |
| `STALE_GENERATION` | Token from previous MCU instance/old profile epoch | Re-resolve and acquire; never replay UDS automatically |
| `ACCESS_DENIED` | Wrong owner release/renew or untrusted RemoteDiag | Reject without exposing token details |
| `PROFILE_BUSY` | Reconfigure while token/context active | Drain/release explicitly, retry after inactive |

Example successful Acquire: `{network_id:PN_CAN_1, acquire_id:a17, attempt_no:1}` → `{READY, lease_token:<opaque>, server_generation:g7, network_epoch:3, remaining_lease_ms:120000}`. Calling the same Acquire again returns the same token and decreased remaining lease, not a new120s lease. Renew sets a new120s deadline. Release may report `{RELEASED, transfer_holds_remaining:1}`: token cannot admit work, network remains available solely for that already accepted bounded transfer.

## 9. Verification matrix and restart/fault scenarios

All cases below are **specified, NOT RUN**. Test evidence must include exact build/config, monotonic trace, tokens redacted or fixture-only, virtual interface state and observed diagnostic sends. Timings are checked with10ms fixture scheduling tolerance except API outer2s/transfer absolute bounds, which are hard configured ceilings including tolerance allocation.

| Test | Procedure / pass criteria |
|---|---|
| MN-01 | Acquire CAN_1/PN_CAN_1 and CAN_2/PN_CAN_2; verify correct interface mapping. Unknown ID never emits CAN or changes another network |
| MN-02 | OFF→STARTING→READY after50ms fixture; Acquire never returns accepted-only token. Inject readiness delay beyond1500ms→FAULT, call returns before2s |
| MN-03 | Readiness failure, caller deadline at49/50/51ms and delayed API delivery; inspect rollback/uncertainty and no main request on failure |
| MN-04 | Hold64 leases/reservations across both networks;65th gets RESOURCE_EXHAUSTED, releasing one permits next new acquisition |
| MN-05 | Repeat same owner/id/content concurrently and after success: single token/demand; change content yields conflict; retry increments attempt only after conclusive failed noncommit |
| MN-06 | Drop successful Acquire response; Release by acquire-id before/after server commit; replay delayed request. No late token becomes usable, no duplicate/unbounded hold |
| MN-07 | Start failure then success on attempt2; trace200ms gap. Permanent failure yields at most3 attempts and200/400ms gaps, final ADA network failure and zero main UDS sends |
| MN-08 | Renewal each30s keeps one token. Stop renewals→expiry at120s since last renewal. Duplicate Acquire and same renew-ID retry do not postpone expiry; fresh renew ID deliberately extends from processing time; expired token cannot be renewed |
| MN-09 | Disconnect owner then reconnect same instance at4s: lease still original expiry. No reconnect at5s: token revoked. New ADA instance cannot reuse old token |
| MN-10 | Acquire two tokens same PN; releaseA does not stopB. ReleaseB while accepted RemoteDiag transfer exists: no new send admitted, existing transfer can finish within its deadline |
| MN-11 | Transfer remains stalled when owner lost/lease expired: RX/TX ends by30s and its guardedpin ends by32s, then100ms stop grace; no immortal pin |
| MN-12 | Release final token→STOPPING. New acquisition at50ms cancels stop if ready; no new demand→OFF after100ms. Old token remains invalid |
| MN-13 | Interface hard fault during transfer→FAULT/transport error, new epoch; restoring interface alone does not resurrect old token |
| MN-14 | MCU abrupt restart with active token/transfer: fresh server generation, old token rejected; GetState OFF after safe init. Power-loss injection does not expect cleanup |
| MN-15 | Change profile while pending/active/stopping/pinned→PROFILE_BUSY, unchanged mapping. Update only inactive→new generation, new Acquire uses new mapping |
| MN-16 | Wrong owner renew/release/query; bypass direct sender; malformed token: access error, zero CAN send, no token leakage |
| MN-17 | Run profile entirely on virtual interfaces and response simulators; ECUReset response does not power-cycle TCU/MCU or silently manipulate PN state |
| MN-18 | Fill retained idempotency records; new acquire rejected instead of evicting live tombstone. After terminal retention expiry capacity frees without active token reuse |
| MN-19 | Jump UTC forward/backward one hour during STARTING, lease retention and STOPPING; monotonic deadlines unchanged |

## 10. Integration notes and exclusions

GetNetworkState is current resource state, not a public diagnostic transaction/progress API. Lease internals do not add tester OpenAccess/CloseAccess requirements. The ADA owns user-facing request admission/session policy; MCU network lease cleanup never automatically retransmits UDS or claims ECU operation undone.

Transfer deadline/chunk completion/late-frame guards remain the main MCU transport/API contract, not defined by PN readiness. Physical vs functional target mapping must name CAN_1/2 and PN_CAN_1/2 consistently. Multi-caller fairness, CAN FD, DoIP partial networking, real power/transceiver control and AUTOSAR NM messages are explicitly outside MNET-1. Those extensions require new profile/review, not silent interpretation of these tokens as production automotive compliance.
