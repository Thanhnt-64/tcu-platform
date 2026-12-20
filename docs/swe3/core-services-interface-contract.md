# Power / Connectivity / VehicleData — native interface contract

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

Engineering binding cập nhật từ published `9d6f645` theo user internal-profile change, ngày2026-12-19. Author/direct reviewer: main agent; chưa user baseline. [SWE.2](../swe2/core-services-architecture.md), [units/algorithms](core-services-detailed-design.md), [SWE.1 index](../swe1/README.md), [executed trace](../verification/core-services-verification.md). Đây là contract cho consumer/implementer, không generic RPC framework hoặc một IDL thứ hai.

## 1. Binding, clocks và encoding

| Family | Native name / ID | Header + concrete binding |
|---|---|---|
| Power business / fixture / listener | tcu.power 0x1401; tcu.power.fixture 0x1402; tcu.power.listener 0x1403 | [IPowerMgr.h](../../sourceCode/services/power/interface/IPowerMgr.h), [cpp](../../sourceCode/services/power/interface/IPowerMgr.cpp), [Types](../../sourceCode/services/power/interface/Types.h) |
| Connectivity business / fixture / listener | tcu.connectivity 0x1501; tcu.connectivity.fixture 0x1502; tcu.connectivity.listener 0x1503 | [IConnectivityMgr.h](../../sourceCode/services/connectivity/interface/IConnectivityMgr.h), [cpp](../../sourceCode/services/connectivity/interface/IConnectivityMgr.cpp), [Types](../../sourceCode/services/connectivity/interface/Types.h) |
| Vehicle business / fixture / listener | tcu.vehicle 0x1601; tcu.vehicle.fixture 0x1602; tcu.vehicle.listener 0x1603 | [IVehicleDataMgr.h](../../sourceCode/services/vehicle-data/interface/IVehicleDataMgr.h), [cpp](../../sourceCode/services/vehicle-data/interface/IVehicleDataMgr.cpp), [Types](../../sourceCode/services/vehicle-data/interface/Types.h) |

Proxy/Stub dùng native ServiceProxy/ServiceStub; native Driver sở hữu framing/routing/correlation. Payload bắt đầu bằng một service schema marker U16=2; field order theo concrete Write/Read functions trong binding `.cpp`, không memcpy layout/pointer C++. Integer encoding big-endian theo [Fields.h](../../sourceCode/services/Fields.h) và native IntegerCodec, F64 là finite IEEE754 bits; enum/boolean/count/blob/trailing bytes được validate. Cấu trúc DTO không tự là stable raw wire ABI; đổi field/order/meaning cần version/compatibility review cả hai đầu.

`CallContext={request_id,call_deadline,schema}`: request ID printable nonempty≤64bytes; call_deadline là absolute monotonic nanoseconds, còn hiệu lực và≤1000ms khi admission; schema=1. `Status={error,detail,request_id}`: detail≤256bytes, reply ID phải khớp request. Main/fixture wire cap4KiB, listener16KiB; per-field/count nhỏ hơn vẫn áp dụng. Native aggregate queued bytes/kernel allocation không được chứng minh chỉ bằng caps này.

Host boot lấy Linux boot_id; clock_id=`linux-monotonic`; generation là identity của process hoặc input/gate session, không so lexicographic. Consumer khác boot/clock không được so timestamp trực tiếp. `ctx.call_deadline` giới hạn một RPC; immutable mutation `not_after` giới hạn logical operation, không gia hạn qua retry. Callback RPC50ms; Power refresh RPC50ms riêng, không biến thành TTL/freshness timer.

## 2. Native caller-session và fixture access

Manager lấy endpoint từ `Binder::callingPeer()` trong lúc Stub xử lý RPC. Tên listener và chuỗi owner hiển thị dùng `endpoint-N` suy ra từ endpoint đó. Không có HMAC, key registry, role ACL hoặc cấu hình credential. Mọi internal caller gọi được supported read/mutation/fixture methods; domain validation giữ nguyên. Hold mutation/release, override outcomes, subscription và producer/gate continuity vẫn kiểm session sở hữu cùng generation/CAS/deadline; session mới không nhận ownership của session cũ.

Listener endpoint phải trùng subscribing caller endpoint, tên `<listener API name>.<native-session-instance>`. Consumer kiểm provider endpoint/current generation cho callback, không kiểm provider role. Đây là session association, không security identity assurance.

Fixture APIs publish trên cùng service endpoint/process để mô phỏng. Path/round injection vẫn bị từ chối khi Connectivity dùng Linux backend vì không trộn fake proof với actual route. Gate fixture chưa là Lifecycle implementation. Codec/schema/version invalid có thể bị reject ở native layer trước typed Status; caller phải xử lý cả RPC exception và business error. Unknown old auth enums được giữ số để tránh đổi published enum ABI, không còn là role policy.

## 3. Power methods

| Operation ID / method | DTO input → output | Meaning và lỗi chính |
|---|---|---|
| 1 GetPowerContext | ReadRequest → ContextResult | Coherent PowerSnapshot gồm source/ignition/origin/gate/epoch/hold-count/blockers; source read không đòi gate/source READY |
| 2 ListHolds | ReadRequest → HoldsResult | Effective holds≤32, public hold_id/owner/work/epoch/deadline, không mutation token |
| 3 AcquireHold | HoldRequest → HoldResult | Một hold/owner/work; TTL1..15000ms, cấp trong valid60s epoch. Existing work trả identity/expiry cũ, không implicit renew |
| 4 RenewHold | HoldRequest → HoldResult | Token còn hiệu lực, đúng owner/generation/epoch; expiry=min(now+TTL, original epoch end) |
| 5 ReleaseHold | HoldRequest → HoldResult | TTL=0; không đòi source/gate còn eligible; owner/generation/history admission vẫn bắt buộc |
| 6 ObservePowerContext | ObserveRequest → Observation | Initial coherent snapshot+subscription+confidence lease |
| 7 ActivateObservation | ObservationControl → Ack | Consumer đã nhận initial revision rồi mới bật successor delivery |
| 8 Unobserve | ObservationControl → Ack | Release slot của đúng caller endpoint/instance |
| 9 CheckObservation | ObservationControl → ObservationHealth | Renew active continuity lease hoặc RESYNC_REQUIRED; latest_revision là delivered revision |

HoldRequest thêm `operation_id,power_generation,boot_id,clock_id,epoch_id,work_key,token,ttl_ms,not_after`. Acquire dùng work_key, token rỗng; renew/release dùng token. Empty epoch ở startup không tạo budget; request mới trả HOLD_BUDGET_UNAVAILABLE. Immutable fingerprint gồm method và toàn logical body, loại ctx RPC identity/deadline. Cache key `(verified owner instance,operation_id)`; altered retry bị từ chối.

Current generation/clock/content validation → exact retained outcome lookup → new not_after≤1s/admission → reserve outcome slot → hold effect. HoldResult tách `replayed`, historical `status/granted_until` và **current** `token_effective`. Replayed OK không khẳng định token còn hiệu lực. Expired/unknown/foreign token, gate unavailable, input not authoritative, budget/history full có lỗi riêng. Token chỉ trả cho owner, không log/aggregate/observer.

Power fixture IDs1..6: `ResyncInput(InputUpdate)`, `PushInput(InputUpdate)`, `InputDisconnected(ReadRequest)`, `ResyncGate(GateUpdate)`, `PushGate(GateUpdate)`, `GateDisconnected(ReadRequest)` → Ack. Resync dùng expected current generation, new/current snapshot giữ origin/revision; retired hoặc obsolete/inconsistent snapshot không phục hồi authority. Same-generation current resync được restore sau disconnect. STOPPING latch không mở bằng RUNNING trong cùng gate generation.

## 4. VehicleData methods

| Operation ID / method | DTO input → output | Meaning và lỗi chính |
|---|---|---|
| 1 ReadSnapshot | ReadRequest → SnapshotResult | Coherent speed/fuel/ignition projection/endpoint/reasons/counters |
| 2 ReadSignal | SignalRequest → SignalResult | Validate SignalId Speed/Fuel/Ignition; current output vẫn whole VehicleSnapshot, caller chọn field tương ứng; Unknown→UNKNOWN_SIGNAL |
| 3 GetStatus | ReadRequest → SnapshotResult | Current operational snapshot, không HealthMgr aggregate |
| 4 ObserveState | ObserveRequest → Observation | Initial snapshot +bounded successor slot |
| 5 ActivateObservation | ObservationControl → Ack | Same initial fence contract |
| 6 Unobserve | ObservationControl → Ack | Caller-owned release |
| 7 CheckObservation | ObservationControl → ObservationHealth | Same continuity contract |

SignalView giữ optional numeric value/unit/value_status/last_input_status/origin/source-generation/age/reason. Ignition dùng `PowerProjection`, không ép enum thành numeric: exact `last_known`, optional `current`, authority/reason/cache deadline và source observation age. `current_receive_age_ms` tính từ original valid time tại projector evaluation; không sửa owner evaluated_at/quality record.

Vehicle fixture IDs1 `SetSource(SourceUpdate)` và2 `InjectFrame(FrameRequest)` → Ack. SourceUpdate có expected_generation/generation/connected; FrameRequest có current generation, increasing local sequence,can_id,flags,dlc,data≤64bytes. Valid classic profile length8 và standard11-bit flags được kiểm trong business decoder; transport có thể encode malformed input để test. Sequence là native producer-session admission ordering, không ECU wire freshness proof.

Manager pin ingress trước state mutex. Decoder kiểm envelope→length→padding→status→sentinel→domain→conversion. Invalid attributable giữ last-valid; unknown/unsupported frame chỉ counter. Drop do ingress bucket không giả đã validate signal. Power missing/cache-expired bỏ current confidence, giữ last-known và local speed/fuel API; không fake OFF hoặc tự đổi canonical quality.

## 5. Connectivity methods

| Operation ID / method | DTO input → output | Meaning và lỗi chính |
|---|---|---|
| 1 GetNetworkStatus | ReadRequest → StatusResult | Snapshot readiness/health/evidence/selection/effect/route markers/gate/override |
| 2 SetPreference | PreferenceRequest → Ack | Current implementation trả DEPENDENCY_UNAVAILABLE, chưa Config runtime adoption; không direct bypass durable config |
| 3 SetTestOverride | OverrideRequest → OverrideResult | TEST_ADMIN; current generation/clock, CAS expected_revision, usable target, absolute expiry≤60s |
| 4 ClearTestOverride | OverrideRequest → OverrideResult | target=None, expires_at=0; immutable op/fence/CAS vẫn cần, normal policy reevaluate |
| 5 GetOverrideResult | OverrideQuery → OverrideResult | Same owner operation result; current active khác historical outcome, expired/unknown history không tạo override mới |
| 6 ObservePathChange | ObserveRequest → Observation | Same initial/current contract |
| 7 ActivateObservation | ObservationControl → Ack | Same fence |
| 8 Unobserve | ObservationControl → Ack | Caller-owned release |
| 9 CheckObservation | ObservationControl → ObservationHealth | Same continuity contract |

OverrideRequest gồm `operation_id,owner_generation,boot_id,clock_id,expected_revision,target,expires_at,not_after`. Logical retry giữ nguyên body/expiry/not_after, RPC ctx có thể mới.16receipts120s; history đầy reject trước effect. Current gate phải RUNNING cho mutation; retry/query không giả current active từ historical OK.

Fixture IDs1..5: `SetPath(FixturePath)`, `CompleteRound(FixtureRound)`, `ResyncGate(GateUpdate)`, `PushGate(GateUpdate)`, `GateDisconnected(ReadRequest)` → Ack. Round chứa owner_generation/path/round_id/candidate_revision/scheduled_at/completed_at và2target outcomes; stale/late context không làm evidence mới. Linux worker tạo OS observations/rounds nội bộ, không cho fixture path/round bịa verified health.

NetworkSnapshot tách selected, simulated_effective, verified_effective, last_known_effective, route_state và network_available. Only current verified Linux route +usable path mới available. Decision/effect-lower-bound/observed/verified/published markers và timing_profile_missed/parent_timing_proven có nghĩa riêng; verification completion không là exact kernel effect time. App broker/caster auth không được gửi thành path failure.

## 6. Reverse listener và resync

Cả3listener APIs dùng operation1 `OnChanged(Change) → Ack`; Change có ctx/subscription_id/valid_until/snapshot/gap/reason. Current notifier dùng closure+lease khi delivery không đảm bảo; không hứa luôn gửi được gap event. Xem [sequence](../swe2/diagrams/core-services-observe.puml).

Consumer publish listener trước Observe, nhận initialR rồi Activate(subscription,R). Initial+slot giữ cùng publication mutex nên finalR+1 tới trước activation vẫn được giao.≤8slots, một latest snapshot/slot; coalescing không là lossless history. Callback failure/50ms timeout, inactive registration1s hoặc no-progress1s đóng logical subscription. Consumer dùng returned valid_until1s, CheckObservation trong≤500ms hoặc successful callback để giữ confidence; quá lease/channel fault phải local UNCONFIRMED rồi Observe lại.

Unobserve/Check của endpoint/instance khác bị từ chối. Provider restart thay process generation; consumer không ghép stream cũ với snapshot mới. Full Driver outage/automatic reconnect/aggregate bytes/storm acceptance còn mở trong [verification](../verification/core-services-verification.md), không suy đã closed từ handshake code.
