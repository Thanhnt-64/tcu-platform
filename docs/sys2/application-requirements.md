# SYS.2 — Application requirements v0.1

Status: **Engineering draft for review**. Author: delegated application analyst, 2026-11-18. Reference: [SYS.1](../sys1/stakeholder-requirements.md), [Vehicle Data](vehicle-data.md). No product verification has run; no baseline, ASPICE assessment or independent industry approval is claimed.

**A — agreed need:** user agreement recorded in SYS.1. **D — derived default:** concrete educational choice selected by agents to make implementation/test possible, not represented as user approval. All numbers, topic/schema profile and protocol subsets below are D unless explicitly marked A. They are changeable through impact review.

This is externally observable system behavior. Process allocation, IPC, libraries and thread models belong to SYS.3/SWE design. The educational profile is named **APP-PROFILE-1**. Budgets are proposed acceptance thresholds, not measurements proving BBB capacity.

Current allocation note2026-12-19: user later selected CLI→ADA→RemoteDiag→local Diagnostic or→MCU→external ECU. [SYS-RD](remote-diagnostic-addendum.md), [SYS-LD](local-diagnostic-addendum.md), [SYS-MCU](mcu-communication-addendum.md) and [SYS.3 disposition](../sys3/implementation-allocation.md) refine that implementation slice. Durable cloud command/job/result-ACK/restart requirements below retain IDs but are deferred; current RemoteDiag does not own their durable store. Future workflow owner remains a design/review gate. APP-PROFILE-1 concurrent-job/load assumptions are acceptance candidates, not the implemented ADA FIFO profile or existing test load.

## 1. Common application contract

- Request envelope: `schema_version=1`, `request_id` (UUID text), authenticated `principal`, `operation`, `parameters`; cloud additionally carries `issued_at_utc` and `expires_at_utc`. CLI identity comes from its authenticated local channel, never trusted from caller-supplied text alone.
- Cloud principal provenance: APP-PROFILE-1 trusts only a configured backend publisher identity enforced by broker credentials/topic ACL; TCU maps that ingress channel to configured roles. A `principal` field alone is not proof of identity. Arbitrary multi-publisher end-user claims require a signed/authenticated delegation profile outside this reference profile.
- Command response: same request ID, `accepted|rejected|in_progress|completed|failed|interrupted`, stable error code/reason, optional job ID, result and build/config version. Unknown fields may be ignored only when optional in the schema; unknown major schema version is rejected.
- Every application payload names the TCU and message ID. Signal payloads preserve `value_status`, `last_input_status` and age semantics from Vehicle Data; no application re-labels last-good data as fresh.
- Timing uses monotonic clock. UTC is metadata and command freshness validation input; clock-unsynchronized state is explicit. Budgets apply under the controlled test load in §8.

## 2. Cloud communication, telemetry and durable delivery

Trace: STK-007/008/009/010/019/020.

| ID | Requirement | Basis | Verification |
|---|---|---|---|
| SYS-TEL-001 | Publish vehicle snapshot, available position and system health as distinct typed payloads; unknown/absent values remain null with quality, not fabricated zero | A | Feed zero/unavailable/stale vectors and inspect consumer |
| SYS-TEL-002 | APP-PROFILE-1 uses MQTT 5.0, QoS 1, TCP/TLS with broker certificate verification; plaintext permitted only by explicit local-test profile, never silent TLS fallback | D | Broker TLS success/failure; plaintext profile explicit |
| SYS-TEL-003 | Publish latest snapshot each 1 s in ACTIVE, 10 s in PARKED; interval starts after first eligible cycle, with ±200 ms scheduling tolerance under §8 load. Ignition changes observed by telemetry generate an event in addition to periodic state; latest-state upstream may coalesce intermediate transitions, so no complete ignition history is promised | D | Capture timestamps and ignition transition |
| SYS-TEL-004 | LIVE snapshot represents current last-known state and receive age at snapshot creation; BACKFILL records retain original capture metadata and are marked historical. Consumers must distinguish them | A/D | Disconnect, generate backlog, reconnect and inspect both types |
| SYS-TEL-005 | MQTT PUBACK proves broker delivery responsibility only; it is not consumer/business acknowledgement. Publication may repeat with the same message ID after interruption | A/D | Disconnect around PUBACK; verify stable ID and consumer dedup |
| SYS-TEL-006 | Connection loss does not stop data acquisition. Reconnect attempts use 1, 2, 4, 8, 16, 30 s capped delays with jitter in ±10% of the listed delay, clamped to 30 s maximum and deterministic configurable seed in tests. On network-change notification, invalidate the old failed session and start one immediate attempt; only one connect attempt active; one attempt has a 5 s connect/TLS deadline | D | Network cut/change; bounded attempt count |
| SYS-TEL-007 | When the selected path and broker stay reachable, recover MQTT within 10 s if a network-change event triggers an attempt, or within 35 s after an unnoticed recovery while capped backoff is active | D | Controlled broker/path recovery, DNS/TLS endpoint ready |
| SYS-TEL-008 | While unavailable, store periodic telemetry up to 16 MiB serialized payload bytes, 2,048 records and 24 h retention, whichever limit occurs first. Drop oldest periodic telemetry first and count drops; never block ingest awaiting space | A/D | Fill by byte/count/age; acquisition stays responsive |
| SYS-TEL-009 | Important events use an independent 8 MiB / 1,024 record / 7 day spool. APP-PROFILE-1 important events: observed ignition transitions, lifecycle transition, persistent health fault/recovery and explicit data-loss report. If full, drop oldest event, retain a persistent aggregate loss counter and expose degraded delivery; event delivery is bounded, not lossless | A/D | Saturate events; inspect retained newest events and loss counter |
| SYS-TEL-010 | Diagnostic results use the separate capacity/admission policy SYS-DIAG-007; periodic telemetry eviction must not evict results or important events | A | Saturate only periodic queue; results/events remain |
| SYS-TEL-011 | After recovery, service live publications first, then pending result notifications, important events and periodic backlog. Backlog rate is capped at 10 records/s and 64 KiB/s; scheduling is weighted so one large/failed item does not block all classes | D | Reconnect with full backlog; live deadlines met, all classes progress |
| SYS-TEL-012 | A record reported DURABLE is committed before that status is emitted. Sudden process/power loss may lose not-yet-durable data; on restart, recover intact committed records without inventing success | A/D | Kill during append/commit and reopen, compare acknowledged durable IDs |
| SYS-TEL-013 | Use topics `tcu/v1/<id>/telemetry/live`, `/telemetry/backfill`, `/events`, `/status`, `/commands`, `/command-results`, `/result-acks`. Only `/status` is retained; commands are never retained. Status includes session/boot identity and offline Last Will; consumers interpret stale retained status with timestamp/identity | D | Inspect retained topic and broker client death behavior |
| SYS-TEL-014 | Telemetry payloads <=8 KiB; encoding JSON UTF-8, documented schema version 1. Result/event records larger than their class limit are rejected before admission with explicit reason | D | Max/oversize and malformed payload tests |

A source reconnect does not make cached samples new. Connection failure classification reports network reachability separately from broker DNS/TLS/auth/protocol errors. Credential errors do not trigger Wi-Fi/cellular ping-pong; they expose a configuration/security fault.

## 3. Command admission and idempotency

Trace: STK-009/010/013/014/018.

| ID | Requirement | Basis | Verification |
|---|---|---|---|
| SYS-CMD-001 | Cloud and local CLI invoke the same operation validation, authorization, overload and job-state rules; channel-specific transport errors remain distinguishable | A | Send equivalent authorized/unauthorized operations via both channels |
| SYS-CMD-002 | Reject malformed schema, unknown operation/target, excessive size, unauthorized principal or expired request before any diagnostic action; errors contain request ID if parseable and no secret/raw credential | A/D | Negative input matrix |
| SYS-CMD-003 | Cloud commands require trusted UTC and expiry, lifetime <=300 s; otherwise reject `CLOCK_UNTRUSTED` or `EXPIRED`. Existing admitted jobs continue if UTC sync is lost. Local CLI may issue a monotonic relative deadline <=300 s under local operator authorization | D | UTC unknown/jump, stale request, local commissioning |
| SYS-CMD-004 | Dedup key is `(principal,request_id)` plus canonical operation/parameters hash. Same ID/same content returns existing state/result; same ID/different content returns `REQUEST_ID_CONFLICT`, without executing | A/D | Retry before/after completion, conflict |
| SYS-CMD-005 | Admitted diagnostic request and dedup entry are durable before `accepted`. If persistence fails or capacity unavailable, reject without claiming acceptance. Persistent tombstones retain dedup for 7 days or 4,096 accepted requests; reject further admission if neither safe expiry nor space is available | A/D | Crash after accepted; fill dedup store; assert no duplicate execution |
| SYS-CMD-006 | A rejection is not a UDS negative response; surface API errors such as `OVERLOADED`, `NOT_READY`, `UNAUTHORIZED`, `BAD_REQUEST`, `STORAGE_UNAVAILABLE`. Preserve ECU NRC separately in job results | A | Fill queue and trigger ECU NRC, compare result categories |
| SYS-CMD-007 | Rejected requests are not admitted jobs; a caller may retry unchanged after transient rejection. Admission reevaluates current conditions; durable accepted requests remain deduplicated | D | Retry overload after queue drains |
| SYS-CMD-008 | Result acknowledgement accepts `(job_id,result_id)` only from authorized origin/operator; duplicate acknowledgements are harmless. PUBACK alone does not remove diagnostic result. Expired result retains a small terminal-state tombstone until dedup retention ends | D | Ack duplicate/wrong principal; result retention expiry |

## 4. Diagnostic execution

Trace: STK-011/012/013/014. **Agreed scope A:** UDS 0x22, 0x19, 0x11, 0x10 default/extended, 0x3E, 0x2C, 0x27; response simulation only for ECUReset. No ECU flashing, routine control 0x31 or clear-DTC 0x14.

| ID | Requirement | Basis | Verification |
|---|---|---|---|
| SYS-DIAG-001 | A job selects one configured logical ECU target and transport CAN/ISO-TP or Ethernet/DoIP, and has <=16 ordered steps; each raw UDS request <=256 bytes, total result <=8 KiB. Unsupported target/transport/service is rejected before admission | A/D | Both transport profiles and boundary inputs |
| SYS-DIAG-002 | States are QUEUED, RUNNING, COMPLETED, FAILED, INTERRUPTED. Completed means all requested steps received expected positive responses; NRC, malformed/unmatched response, timeout or transport failure ends FAILED with completed steps preserved; no implicit replay of failed steps | A/D | Positive, negative, response mismatch, disconnect |
| SYS-DIAG-003 | At most one RUNNING job per ECU, at most two ECUs concurrent and 16 QUEUED jobs globally. At limit reject new admission `OVERLOADED`; do not build an unbounded request queue. Scheduling FIFO among jobs eligible for a free ECU | A/D | Burst requests to same/two/three ECU targets |
| SYS-DIAG-004 | Each job has monotonic deadline <=30 s from durable admission, including queue time; default 15 s. A queued job reaching deadline ends FAILED without ECU transmission. No stale cloud requests become new work through backlog | A/D | Busy ECU and queue-time expiry |
| SYS-DIAG-005 | Default P2=100 ms and P2*=1,000 ms; valid session response may provide larger server timers only within job deadline. NRC 0x78 extends response wait by P2* but never job deadline; tester-present is not interleaved during an outstanding request | D | Repeated 0x78 until timeout, delayed response |
| SYS-DIAG-006 | Loss of MQTT does not cancel admitted work. Loss of diagnostic transport fails the job; no automatic resume/reissue of actions. After TCU restart, durable QUEUED/RUNNING jobs become INTERRUPTED and are not automatically executed, including queued jobs | A/D | Cloud cut vs ECU transport cut; reboot queued/running |
| SYS-DIAG-007 | Results have dedicated 8 MiB / max512 job reservations, 7 day retention or explicit application acknowledgement. Before admission reserve 8 KiB plus job metadata; capacity failure rejects request before `accepted`. In-use reservations cannot be evicted to admit newer jobs; expiry/ack permits reuse | A/D | Fill result store while consumer offline; reject then ack/free |
| SYS-DIAG-008 | In ACTIVE or PARKED, permit jobs when configured target/transport and authorization ready. Invalid/stale ignition alone does not kill a running job; expose context. Software stop rejects new jobs and waits at most 2 s for ongoing work, then marks unfinished jobs INTERRUPTED if persistence is available; abrupt power loss provides no cleanup guarantee | A/D | Ignition OFF/stale, controlled stop and kill |
| SYS-DIAG-009 | Authorization distinguishes read, session/control, ECUReset, dynamic DID definition and SecurityAccess operations. Default local developer profile enables these explicitly for configured simulators only; remote profile denies control/unlock until granted | A/D | Per-operation access matrix |
| SYS-DIAG-010 | Report raw request/response bytes, decoded SID/subfunction or DID where supported, NRC and timing metadata; redact seed/key material in normal logs. No automatic session/security/reset side effects are inferred from 0x11 | A/D | Scripted reset response and follow-up observation |
| SYS-DIAG-011 | Supported requests may be sent as explicit job steps. An optional logical UNLOCK_TEST_LEVEL step exchanges 0x27 seed/key using the configured test-only provider; resolved UDS exchanges appear in result with sensitive bytes redacted from ordinary logs. Do not silently enter sessions or unlock for an unrelated request | D | Raw request and logical unlock flow; no implicit side effects |
| SYS-DIAG-012 | Optional job `keep_session_alive=true` allows 0x3E 00 when idle >=1 s in a job that explicitly entered extended session; no keepalive during request wait or after job completion. A later job must not assume previous session/security state and includes its own required setup | D | Long idle scripted step, 0x78 wait, subsequent job |

### 4.1 Educational ECU response profile ECU-PROFILE-1 — derived, not OEM spec

The simulator is a bounded response oracle for client tests. Minimal session/security/DID state below supports protocol exercises; **0x11 only returns a selected response and does not reset process, socket, session, security, dynamic DID or counters**. Reset side effects are outside scope. Fault scripts can override responses/delays for individual test cases. This profile is not a claim of full ISO 14229 compliance; detailed edition-specific conformance is not in scope. DID fixture bytes, seed/key and profile credentials are test data only. Seed/key XOR is intentionally trivial and must never protect a real ECU. For client parsing tests, scripts can emit NRC0x11 unsupported service, 0x12 unsupported subfunction, 0x13 bad length, 0x22 conditions-not-correct, 0x24 sequence error, 0x31 unsupported DID/range, 0x33 locked, 0x35/0x36/0x37 security failures and 0x78 response-pending; client preserves NRC bytes and bounds every case by job deadline. Unsupported client operation is still rejected locally before transport.

| SID / request subset | Default simulated behavior |
|---|---|
| `10 01`, `10 03` | Positive `50 <session> 00 64 00 64` (P2 100 ms, P2* 1,000 ms). Default/extended session is tracked for response selection; session inactivity S3=5 s, refreshed by accepted diagnostic traffic. Enter default clears test unlock, but is not ECUReset |
| `3E 00` | `7E 00`; suppress-positive-response form not in APP-PROFILE-1 |
| `22 F1 90` | `62 F1 90` + ASCII `TCUDEMO0000000001` (17 bytes VIN fixture) |
| `22 F1 87` | `62 F1 87` + ASCII `ECU-SIM-01`; fixed 10-byte fixture |
| `22 F2 00` | Dynamic DID bytes only after definition; otherwise NRC 0x31. Multi-DID 0x22 limited to four configured DIDs; response concatenates DID/data blocks |
| `19 01 FF` | Positive count response `59 01 FF 01 00 02`: status availability FF, format identifier 01, two fixture DTCs matching FF |
| `19 02 <mask>` | `59 02 FF` plus matching records from `01 23 45 09` and `0A BC DE 08`; include record iff status & mask != 0. No DTC clearing |
| `11 01`, `11 03` | `51 01` or `51 03`, response only, no modeled ECU reset. Other reset types unsupported |
| `2C 01 F2 00 F1 90 01 04` | In extended session and test-unlocked, define F200 from F190, 1-based position1/length4 → ASCII `TCUD`; positive `6C 01 F2 00`. Exactly one source range, max16 bytes, only F200 target and F190 source |
| `2C 03 F2 00` | Same authorization/session conditions; clear F200 definition, positive `6C 03 F2 00`. Clear-all and define-by-memory not supported |
| `27 01`, `27 02 <key4>` | Extended session only. When locked and not cooling down, request-seed gives `67 01 12 34 56 78` and records pending seed; already unlocked gives `67 01 00 00 00 00`. A pending seed permits bytewise XOR A5 key `B7 91 F3 DD`: success `67 02`, unlock and clear pending seed/failures. Key without pending seed gives NRC24; wrong key gives NRC35, clears pending seed (new seed needed); third wrong key gives NRC36 and starts 10s monotonic cooldown. Seed/key during cooldown gives NRC37; expiry resets failure count. Enter default session clears unlock/pending seed; 0x11 does not. This deliberately insecure fixture is test-only |

NRC profile: unsupported SID 0x11; unsupported subfunction 0x12; wrong length 0x13; conditions/session 0x22 or 0x7E as specified per fixture; unsupported DID/range 0x31; locked privileged request 0x33; key sent without pending seed 0x24; wrong key 0x35; third wrong key 0x36 and 10 s lockout; seed/key during lockout 0x37. After lockout the failure counter resets. Fault scripts separately inject NRC 0x78, silence, malformed response, wrong echoed DID/SID and transport disconnect. No need to reset the real board or emulate real ECU boot to pass these tests.

## 5. Positioning and NTRIP

Trace: STK-015/016/007/020. GNSS/receiver are simulated; NTRIP uses the configured external test caster. No particular free public endpoint or its uptime is assumed. Caster credentials/mountpoint are environment configuration, not committed secrets. Local caster/recorded streams may be used as test fixtures but are not mandatory product components.

| ID | Requirement | Basis | Verification |
|---|---|---|---|
| SYS-POS-001 | Accept simulated GNSS fixes each 1 s containing nullable latitude/longitude, altitude, ground speed, UTC if valid and fix type NO_FIX/STANDALONE/DGNSS/RTK_FLOAT/RTK_FIXED; simulated fix labels are not evidence of an RTK solution | A/D | Feed coordinate/fix vectors; verify explicit simulated-source marker |
| SYS-POS-002 | Reject nonfinite/out-of-range coordinates (lat ±90, lon ±180), negative speed and unknown fix enums. NO_FIX is a valid source report with null position allowed; it immediately makes current position unusable and does not refresh last-valid-position age. Keep last valid fix separately for historical display; mark unavailable before first usable fix and stale after 3 s without usable update using monotonic age | A/D | Boundary/NaN/no-fix/stale; no-fix is valid source report but no usable position |
| SYS-POS-003 | Publish GNSS data availability, fix validity/quality, caster session health, correction receive age and receiver-sink health independently. Caster failure never fabricates NO_FIX; a source may retain its own fix state | A | Stop caster only vs GNSS only |
| SYS-POS-004 | Support NTRIP v2 client over HTTP/1.1, Basic authentication when required, selected mountpoint and streaming/chunked HTTP response. Optional explicit v1 compatibility profile; TLS verified if endpoint uses HTTPS. Public/external credentials require encrypted transport; plain HTTP supports anonymous mountpoints only. Credential-bearing HTTP allowed only in explicitly isolated local fixture profile. Never silently downgrade secure endpoint | A/D | Configured external caster smoke test and local response fixture variations |
| SYS-POS-005 | If mountpoint requires GGA, send a fresh valid GGA after connection and each 5 s; never invent coordinates or advertise RTK fix merely because RTCM arrives. Send GGA only when latest reported fix is usable and last-valid-position age is below 3 s. NO_FIX immediately enters WAITING_FOR_POSITION and stops required GGA even if last-good fix is younger than 3 s; age expiry does likewise. Never reuse historical fix as current | A/D | Valid fix/no-fix while GGA-required mountpoint active |
| SYS-POS-006 | Forward only complete RTCM3 frames with valid framing/length and CRC24Q to receiver simulator; max RTCM payload 1,023 bytes. Transport read boundaries do not define RTCM frame boundaries | D | Split/coalesced/corrupt frames and recovery |
| SYS-POS-007 | Correction staging is capped at 64 KiB and 2 s local receive age. Drop oldest complete frames on limit, report drops; no durable offline correction backlog. Receiver disconnection drops pending correction and reconnect requires new stream data | A/D | Slow/disconnected sink; no old frames delivered after reconnect |
| SYS-POS-008 | With valid stream and ready sink, forward complete validated frame within 200 ms under §8 load. Mark correction STALE after 5 s without valid frame; receive age does not prove GNSS observation age within RTCM | D | Timestamp CRC-valid frames, stop data, inject old semantic epoch if available |
| SYS-POS-009 | Default PARKED pauses caster stream and drops staging, configurable `ntrip_in_parked=true` enables continuation. Invalid/stale ignition preserves last applied NTRIP mode and reports reason; does not force entire TCU to STANDBY. Startup without known mode waits for valid lifecycle decision | A/D | OFF/config override/ignition stale |
| SYS-POS-010 | Network change causes caster reconnect with capped backoff as SYS-TEL-006; with usable position, reachable caster and ready sink recover valid-frame reception within 15 s of an immediate network-change attempt, or 40 s during capped silent recovery. Auth/mountpoint errors expose configuration fault and retry at <=1/min, not route failover loops | A/D | Route change, auth rejection, 404 mountpoint, stream restored |

Endpoint configuration contains host, port, protocol version, mountpoint and secret reference; no free-caster address/account/password is hardcoded or checked into Git. An external smoke test records an anonymized endpoint profile and actual availability; inability to reach a free caster is reported separately from local parser/session test results. Source GGA fixture and receiver sink make client behavior reproducible; local caster/recorded HTTP stream is optional test tooling, not mandatory product functionality.

## 6. SOME/IP vehicle services — independent from CAN

Trace: STK-017/001/004/020. SOME/IP exchanges use their own fixture data. No CAN-to-SOME/IP translation, shared signal arbitration or requirement to normalize both into one store is introduced.

| ID | Requirement | Basis | Verification |
|---|---|---|---|
| SYS-SIP-001 | As client, discover configured simulated ECU service, invoke read method and subscribe eventgroup. As server, offer a separate configured fixture-state service with read method/eventgroup to simulated consumer | A | Separate client/server peer scenarios |
| SYS-SIP-002 | Profile uses SOME/IP protocol v1, service/interface major1/minor0, UDP unicast for method/event data, SOME/IP-SD for offer/find/subscribe. Addresses and ports are test configuration; no public broadcast traffic or cloud transport | D | Capture protocol header/SD exchanges in isolated test network |
| SYS-SIP-003 | ECU fixture: service 0x1234/instance1, method 0x0001 ReadCabinState, event 0x8001, eventgroup1. TCU fixture: service 0x1235/instance1, method 0x0001 ReadDemoState, event 0x8001, eventgroup1. Separate namespace from CAN signal catalog | D | Discover and invoke both services; check no CAN dependency |
| SYS-SIP-004 | CabinState payload is network-byte-order `int16 temperature_centi_celsius` (-4000..8500), `uint8 door_open` (0/1), `uint32 sequence`. TCU DemoState payload is `uint8 availability` (0 unavailable,1 valid), same cabin fields and `uint32 sequence`; unavailable payload numeric fields zero but must be ignored by consumer | D | Golden bytes, signed temperature, invalid length/domain |
| SYS-SIP-005 | Fixture ECU offers every 1 s with TTL3 s; subscription TTL3 s refreshed at 1 s, event each 1 s; loss/stop-offer marks peer unavailable within 3.2 s. On offer recovery client rediscovers and resubscribes within 3 s under controlled LAN conditions | D | Kill/restart peer, stop offer, expire subscription |
| SYS-SIP-006 | Each method request has matching request/response ID and 500 ms deadline; late/unmatched/invalid response is discarded and counted, never applied as current fixture state. At most8 outstanding method requests; further requests return local OVERLOADED | D | Delayed/duplicate/wrong IDs and saturation |
| SYS-SIP-007 | Invalid/unknown service, method/version or malformed length does not crash service; use appropriate SOME/IP error return when request can be safely parsed, otherwise drop and count. Per-peer overload must not block other functions | A/D | Header mutation and flood under §8 limits |
| SYS-SIP-008 | Client peer failure affects its fixture availability, not CAN Vehicle Data or cloud operation. TCU server may expose last-known fixture value with explicit availability; stale policy is 3 s from last valid fixture sample | A/D | Stop SOME/IP ECU while CAN source/MQTT continue |

This profile deliberately does not implement every SOME/IP transport or SD option. Golden packet fixtures and library-supported behavior must be checked against the chosen SOME/IP specification/library version before implementation; fixture subset is the proposed interoperable contract, not an automotive compliance claim.

## 7. Configuration-change behavior per business

These are **D** policies, not a universal event/transaction mechanism:

- Apply-policy registry: telemetry period/quota `HOT`; MQTT endpoint/auth `HOT_RECONNECT`; diagnostic target/transport/security profile `NEW_JOBS_ONLY` with busy-removal rejection; NTRIP endpoint/mountpoint/credentials `HOT_RECONNECT`; SOME/IP identity/address `RESTART_REQUIRED` for its capability. These owner-specific policies override generic endpoint RESTART_REQUIRED default; CLI must expose the owner action (HOT_RECONNECT/NEW_JOBS_ONLY count as HOT with explicit apply detail).
- Telemetry period/quota: next publication cycle uses validated new policy; quota shrink evicts periodic backlog by its class policy and reports count. No silent event/result eviction from a telemetry-only change.
- MQTT endpoint/auth: after validation, stop new sends to old endpoint, preserve durable IDs/spools, reconnect to new endpoint. Broker change does not mean old receiver acknowledged unacknowledged results.
- Diagnostic target/transport/security profile: changes apply only to newly admitted jobs; queued/running jobs retain their admitted resolved target/profile version. Removing a busy target waits for jobs to terminate or returns `BUSY`, not silent retargeting.
- NTRIP endpoint/mountpoint/credentials: drop transient correction staging and reconnect; GNSS remains running. GGA period update applies next eligible send.
- SOME/IP service identity/address: after an explicit capability restart, withdraw/release old identity/subscription, then reoffer/rediscover under new configuration; peers see a new availability interval, no continuity guarantee across reconfiguration.

## 8. Proposed acceptance load and cross-business scenarios

Load envelope: three CAN-derived Vehicle Data signals at the agreed catalog rates; simulated GNSS 1 Hz; up to eight latest-state consumers; one MQTT broker and one caster session; at most two running diagnostic jobs; two SOME/IP fixture event streams at 1 Hz; one configured path fault at a time. Timing tests use peers in the controlled Linux lab with <=50 ms RTT, ready DNS and endpoints, no intentionally stalled disk. External free-caster smoke tests report observations, not deterministic timing pass/fail against Internet uptime.

| Scenario | Requirements exercised | Expected evidence |
|---|---|---|
| V-APP-01 healthy operation + zero/invalid/stale inputs | TEL-001/003/004, POS-001/002/003, SIP-004 | Decoded payloads, monotonic event/publication timestamps |
| V-APP-02 Linux route switch with MQTT and caster active | TEL-006/007/011, POS-007/010 | Actual route/interface trace, socket interruption, distinct session recovery and no old RTCM backlog |
| V-APP-03 prolonged cloud outage and class saturation | TEL-008/009/010, DIAG-007, CMD-006 | Queue sizes/loss counters, explicit rejection and committed result integrity |
| V-APP-04 duplicate command and crash around acceptance/result | CMD-004/005/008, DIAG-006, TEL-012 | Unique execution count, durable IDs, interrupted recovery, no false exactly-once claim |
| V-APP-05 UDS response matrix on both transports | DIAG-001..012 and ECU-PROFILE-1 | Request/response vectors, NRC and timeout results, zero real board reset |
| V-APP-06 no-fix, required GGA, corrupt RTCM, slow receiver | POS-002..008 | GNSS vs correction quality separation, CRC/drop metrics, bounded staging |
| V-APP-07 SOME/IP peer/service/subscription restart | SIP-001..008 | SD capture, timeout/recovery timestamps, unrelated CAN/cloud progress |
| V-APP-08 configuration change during activity | §7, CMD-004, DIAG-004 | Admitted profile version, no silent target/identity mutation |

Before marking any scenario Passed, record build/config revisions, Ubuntu/kernel, hardware/test topology, measured load, expected/actual and log/packet evidence. These procedures are specifications only; no test has been executed for this draft.

Cross-review regressions: OFF→ON→OFF coalesced upstream does not require telemetry to invent missing ignition events; NO_FIX immediately suppresses valid-position GGA; SecurityAccess oracle has one authoritative definition for locked/unlocked/pending-seed/cooldown cases.
