# Power / VehicleData / Connectivity — units và function contracts

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

Working design bổ sung [SWE.2 architecture](../swe2/core-services-architecture.md). Stable business requirements vẫn ở từng SWE.1; technical APIs được refine để triển khai và kiểm thử. Không gắn nhãn accepted/baseline cho engineering defaults.

Basis published `9d6f645`. [Native interface contract](core-services-interface-contract.md) là entry cho signatures/operation IDs/DTO/caller-session/errors; [SYS.3 allocation](../sys3/implementation-allocation.md) giữ parent scope. Header/source là exact C++ declaration/codec layout; tài liệu này giải thích unit algorithms, invariants và những test tương ứng, không tạo implementation song song.

| Unit | Ownership / function contract |
|---|---|
| I...Mgr.h/.cpp +Types.h | Public business/fixture/listener interfaces, typed Proxy/Stub/Api, schema2 explicit codecs/native context, no alternate RPC runtime |
| ...Mgr | Composition root, synchronous API dispatch trên native workers, publication/state lock, bounded observer slots, stop/drain, dependency I/O outside lock |
| ...InputMgr | Native peer-loss callback → bounded/coalesced Handler/MainLooper → owner authority/subscription update; overflow conservatively invalidates, no sync RPC converted to event |
| PowerState | Pure deadline-driven domain state; Snapshot reevaluates quality/expiry, Input/GateInput fenced revisions, Acquire/Renew/Release history-before-admission; no I/O or own thread |
| VehicleDataState | Pure CAN attribution/decoder/last-valid state, ingress bucket/counters, coherent Snapshot, validated Power projection/current confidence; no private Power manager link |
| ConnectivityState | Pure path evidence/stability/policy/gate/override state; NextRoute/DecisionCurrent immutable fence; RouteCompleted records actual effect/timing without clock reset |
| INetworkAdapter / ScopedLinux | Scope/capability/protected-state checks, bounded netlink inspection, source-bound UDP rounds, owned default write, unbound canary, read-only reconciliation |
| PolicyFixture | Explicit simulation result only; never sets verified route/availability or parent timing proof |
| Service data | Linux boot ID and monotonic clock identify the time domain. Fields.h bounds each data field and validates finite F64 values. Binder::callingPeer() supplies session ownership. |

## Function invariants

All public calls have bounded request identity/schema/absolute RPC deadline. Mutation not_after is separate and immutable across logical retry. Native session xác định resource owner; không role gate cho fixture. Raw API errors are platform enums, not UDS NRC; dependent RPC timeout is not business rejection/no-effect proof.

Power snapshots read source even without gate/input. Source/producer replacement invalidates prior epoch/tokens; same-generation current resync may restore connectivity without changing origin. Cache receipt slot is reserved before mutation, expires120s from original outcome, and exact lookup precedes new eligibility checks. Effective token expiry is evaluated from now on every path. No token appears in aggregate holds/observer snapshots.

Vehicle speed/fuel metadata remains coupled to last-valid adapter generation/origin. Sequence in fixture is local admission ordering, not CAN wire source identity. Snapshot uses one evaluated_at for numeric ages. Power current refresh never holds state lock across dependency calls; a failed or expired assessment preserves historical owner facts and clears current confidence.

Network has one writer. NextRoute captures candidate evidence/override/gate revisions, deadline and expected scoped fingerprint; DecisionCurrent checks the same facts before mutation. Unknown kernel outcome blocks new writes; reconciliation can read/verify after expiry but retains original decision/effect timing. Static preference cannot be changed through test override or direct setter.

## State and execution ownership

Native business workers share one state mutex per owner. MainLooper owns only coalesced external events. Notifier periodically evaluates time transitions and copies at most8latest callbacks under lock, then sends outside lock. Vehicle has one bounded Power-refresh worker; Connectivity has one adapter I/O worker. Stop closes admission, signals workers, cancels bounded I/O and joins before native Process shutdown. No singleton, detached thread, unbounded queue or service-owned arbitrary shell command.

Observer record: caller native endpoint/instance, listener name, subscription ID, initial/delivered revisions, activation/lease timestamps, optional latest snapshot. Initial capture and slot installation are atomic; Activate after initial receipt prevents reverse callback preceding R. CheckObservation/valid_until makes logical closure observable even when a gap callback cannot be delivered.8observer slots,64coalesced peer IDs, payload/enum bounds in codecs; Driver transport allocations remain separate measured gates.

## Verification allocation

Pure state tests use explicit now values for exact500ms/3000ms/15s/60s/120s/30s boundaries. Separate native process tests must exercise actual typed Proxy→Driver→Stub→manager, reverse callbacks/initial race, credential-free fixture access/foreign-owner rejection, owner hold replay, dependency loss and graceful stop. Linux namespace route/packet proof uses a capability-gated host harness; blocked privilege is recorded BLOCKED, not substituted with policy fixture PASS. Memory/CPU and Ubuntu/BBB targets stay open until measured on the stated deployment.

## PowerState — data và algorithms

[Declaration](../../sourceCode/services/power/service/include/PowerState.h), [implementation](../../sourceCode/services/power/service/src/PowerState.cpp), [unit vectors](../../sourceCode/services/power/tests/power_state_test.cpp).

| Unit/function | Precondition và algorithm | State/result invariant |
|---|---|---|
| Snapshot / Evaluate | Explicit monotonic now; reevaluate freshness, holds/history expiry, epoch-open, eligibility/blockers và next reevaluate hint | Một evaluated_at; stale tại age≥3000ms, expired quyền không effective dù callback/tick trễ |
| Input(resync=false) | Current native producer endpoint/instance/generation, increasing revision; valid source/ignition assessment | Invalid ignition giữ origin/value; source availability độc lập; active→OFF trong cùng live generation mở epoch60s, repeatedOFF không reset |
| Input(resync=true) | Expected-current generation fence; reject retired/older/inconsistent snapshot; current equal-revision resync giữ origin | New producer reset ignition/epoch/tokens, startupOFF budget0; same current snapshot chỉ restore connectivity |
| GateInput / disconnect | Same generation/revision/owner fencing; STOPPING latch; source/read không đòi gate online | UNKNOWN blocks hold/idle; same-generation RUNNING không mở STOPPING; resync không biến stale snapshot thành live authority |
| Acquire / Renew / Release → Mutation | Validate caller/current provider/boot/clock/body; exact receipt trước new admission; reserve slot trước effect, execute domain branch, commit outcome | One owner/work,32effective global/8owner; TTL≤15s, original epoch end; release không đòi source/gate eligibility |
| Retained receipt / token history |256receipts120s, token history256 bounded; no early eviction; copy-complete result trước move vào reserved uncertain receipt | Lostreply retry không nhân effect, expiry không reset; historical OK/current token_effective tách nhau; allocation-failure campaign chưa chạy |
| PeerDisconnected / Stop | Invalidate authority of matching source/gate, Stop closes new grants | Holds tự hết hạn gốc, owner disconnect không gia hạn hoặc physical power guarantee; read vẫn giải thích blockers |

Eligibility là conjunction sourceAVAILABLE/input connected/OFF/FRESH/lastinputVALID/gateRUNNING/noeffectivehold/notstopping. Nó không là operating mode hoặc permission thực thi sleep. Acquire existing work trả token/expiry đã có; renew mới gia hạn trong epoch. Errors/immutable field set ở ICD, không suy token validity từ request completion status.

## VehicleDataState — signal và Power projection

[Declaration](../../sourceCode/services/vehicle-data/service/include/VehicleDataState.h), [implementation](../../sourceCode/services/vehicle-data/service/src/VehicleDataState.cpp), [manager worker](../../sourceCode/services/vehicle-data/service/src/VehicleDataMgr.cpp), [tests](../../sourceCode/services/vehicle-data/tests/vehicle_data_state_test.cpp).

| Unit/function | Algorithm | Result/failure invariant |
|---|---|---|
| Source | Expected active generation/owner; retire old generation với finite history; endpoint state independent signal origin | Reconnect không freshen old sample; last_valid_source_generation không bị đổi tên theo current source header |
| FixtureInjectFrame → Frame | Manager pins ingress trước mutex; checks call/producer/local sequence; tokenbucket1000/s burst256. Refill clock=max(previous,ingress) để reorder không mint tokens | Rate drop chỉ counter/metadata, không giả input invalid/valid. Không kéo sample age từ processing time |
| Decoder branch | Envelope→length8→padding0→status0→FFFFsentinel→rawdomain→physical conversion;0x321LE/100 speed,0x322BE/100 fuel | Unknown/EFF/RTR/ERR/FD không alias standard signal; attributable invalid giữ lastvalid/origin; numeric0 là valid |
| Snapshot / Evaluate / Signal | Update ages tại one evaluated_at; stale speed≥500ms/fuel≥3000ms; UnknownSignal khác known unavailable | ReadSignal nhận ID nhưng current result vẫn whole snapshot; no fake zero. Same-value valid refresh origin nhưng event chỉ khi meaningful |
| RefreshPower | Root lock kiểm singleinflight/cache/nextretry; nhả lock để resolve+read typed Power≤50ms; reacquire vàaccept/unconfirm | Không giữ business mutex qua dependency call. Normal retry cadence500ms, finite cache-boundary attempt; local reads vẫn phục vụ |
| AcceptPower | Validate boot/clock/generation/revision/evaluation/origin/quality consistency; reject rollback/inconsistent same revision | Preserve exact owner record; cache≤owner evaluated+500ms vàfresh origin+3000ms; reception không freshen sample |
| PowerUnavailable / cache expiry / peer loss | Clear current/authority, giữ last_known vàobservation age | UNCONFIRMED không là canonical STALE/UNAVAILABLE/OFF; future current read từ owner mới có quyền xác nhận |

Source ingress sequence không nằm trên CAN wire, không giải được stale replay của ECU. Current frame ingress là native-session fixture; SocketCAN adapter là future work. Vectors/state tests proof decoder/clock behavior; actual kernel/load/latency campaigns chưa có.

## ConnectivityState và INetworkAdapter

[State declaration](../../sourceCode/services/connectivity/service/include/ConnectivityState.h), [state implementation](../../sourceCode/services/connectivity/service/src/ConnectivityState.cpp), [adapter contract](../../sourceCode/services/connectivity/service/include/NetworkAdapter.h), [adapter implementation](../../sourceCode/services/connectivity/service/src/NetworkAdapter.cpp), [state tests](../../sourceCode/services/connectivity/tests/connectivity_state_test.cpp).

| Unit/function | Algorithm / inputs | Result/failure invariant |
|---|---|---|
| ObservePath / CompleteRound | Readiness change increments candidate_revision; accept currentowner/candidate, ontime scheduled slot/round only | Link/address/route loss immediate unusable; one target success healthy;3allfail unhealthy; missing evidence at scheduled+1500ms UNKNOWN/reset continuity |
| Evaluate / selection | Active valid override first, else fixed WIFI_FIRST; fallback immediately if current path unusable; preferred preemption needs continuous30s evidence | Initial usable path không đợi30s; allfail/missing slot reset stability; stale cached healthy không giữavailable |
| Override/Query | VerifiedTEST_ADMIN, currentgeneration/clock, immutableop, expectedrevision, usabletarget; reserve≤16receipts120s, expiry≤60s | Retry giữ original expiry/outcome; currently_active reevaluated, no restore volatile override after restart; Config preference remains unavailable |
| NextRoute / DecisionCurrent | Capture decisionid/fingerprint/candidate/gate/override revisions vàabsolute deadline; recheck immediately before effect | Một writer; changed gate/expiry/evidence rejects stale plan. Kernel write đã xảy ra không có global atomic rollback |
| RouteCompleted | Distinguish simulated/verified/uncertain/conflict/failure; pin original effect_not_before, observed/verified/published timestamps | Simulated không setverified/available. Late proof không reset decision2s/effectpublish500ms; parent timing vẫn unproven nếu thiếu exact evidence |
| ScopedLinux::Inspect/Probe | Revalidate pinnednamespace/rights/devices; bounded netlink snapshots; source/device-bound four UDP probes, nonce/target/path/round correlation | Foreigndefault/protected drift blocks write; no shell, no arbitrary scope from API, no hostdefault mutation |
| Apply / Verify | Current fingerprint+permit+candidate readiness; owned route only; dump+unbound FIB+new unbound UDPcanary beforeverified | Earliest marker trước firstpotentialeffect; nativeACK không là trafficproof. Scoped Linux privileged path chưa chạy được trên Cloud |
| Reconcile / Stop | After uncertainACK chỉ read/verify pendingdecision, no replay RTM_NEWROUTE; stop cancels bounded I/O | No blind retry/flush/destructive rollback; installed data plane retained, actualunknown reported |

NET-SIM-1 full fault/retry/audit/resource acceptance rộng hơn current state/adapter coverage. OS canonical snapshot cap16KiB/route-rule counts finite; native Driver aggregate byte quota và real effect/publish latency vẫn cần test, không suy từ counts hoặc code paths.

## Root/observer lifetime và verification links

`create` constructs shared root trước Start; fixture bridge/peer handler dùng weak reference. Impl owns state/mutex/CV/notifier/optional I/O worker; root owns MainLooper/InputMgr/thread. External callback work copies observer dưới lock rồi sends ngoài lock; result chỉ update matching live slot. Initial+slot atomic, activation after initial; expired/slow/broken subscription release resource và consumer biết bằng lease/CheckObservation. No retained event journal.

Stop order ở [SWE.2](../swe2/core-services-architecture.md); transport Process dừng sau domain workers/looper. Notifier cadence10ms là scheduling choice, không hard realtime guarantee. Unit clock tests, native callbacks/ownership/expiry/dependency loss và sanitizer scope có [executed evidence](../verification/core-services-verification.md); broad classification SWE.4/5/6 và SYS.4/5 theo [strategy](../verification/strategy.md), không gán completion level chỉ từ số test.
