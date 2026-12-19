# Power, Connectivity và VehicleData — kiến trúc implementation

Working engineering design cho user request tiếp tục ba service sau a6c1095. Đây là allocation để implement/review, không là user baseline hay xác nhận toàn bộ SWE.1 đã Verified. Input gốc: [Power](../swe1/power-manager-requirements.md), [LC–Power](../swe1/lifecycle-power-contract.md), [Connectivity](../swe1/connectivity-manager-requirements.md), [network profile](../swe1/connectivity-network-profile.md), [VehicleData](../swe1/vehicle-data-requirements.md), [CAN profile](../swe1/vehicle-data-signal-profile.md).

## 1. Deployment và ownership

Ba business owner là ba process: `power-service`, `connectivity-service`, `vehicle-data-service`. Cùng dùng native binderSocket Driver hiện có; application/driver simulation tách khỏi business. Mỗi owner có public read/business API và một privileged fixture interface trong cùng process. Fixture endpoint không là business service/process mới.

| Owner | Canonical facts / business | Dependencies |
|---|---|---|
| PowerMgr | Source/ignition split quality, epochs, finite holds, idempotent outcomes, advisory idle eligibility | Authenticated input/gate fixture; không đợi Vehicle, Health hoặc Config để API đọc hoạt động |
| VehicleDataMgr | Speed/fuel decode/quality, coherent snapshots, read-only ignition projection | Bounded typed current read từ Power; Power down không chặn speed/fuel/status |
| ConnectivityMgr | Per-path knowledge, policy/override, serialized scoped route effect và status | Trusted network manifest/adapter, Lifecycle fixture gate; Config convenience API chưa có live provider |

[PlantUML components](diagrams/core-services-components.puml) thể hiện process/API/dependency boundaries. ConfigMgr vẫn declaration skeleton theo user; không fill business hoặc dựng Config database riêng. `SetPreference` báo DEPENDENCY_UNAVAILABLE, giữ static WIFI_FIRST; `SetTestOverride` là test API có TTL, không thay durable preference. Lifecycle fixture chỉ cấp gate, không giả đã có Lifecycle/supervisor hoặc thực thi sleep/kill.

## 2. Contracts và native binding

Flat layout `sourceCode/services/<owner>/{interface,service/include,service/src}`. Types.h định nghĩa typed DTO; I...Mgr.h/.cpp chứa main/fixture/listener Interface, Proxy, Stub, Api và concrete codecs. Native endpoints/routing/correlation/executors thuộc binderSocket; không generic Invoke, operation string, JSON DOM hoặc library mới. support chỉ primitive codec, host identity, clock và auth helpers.

| Namespace / API family | Native names / IDs |
|---|---|
| tcu::power | tcu.power/0x1401; tcu.power.fixture/0x1402; tcu.power.listener/0x1403 |
| tcu::connectivity | tcu.connectivity/0x1501; fixture/0x1502; listener/0x1503 |
| tcu::vehicle | tcu.vehicle/0x1601; fixture/0x1602; listener/0x1603 |

Operation IDs theo thứ tự business methods trong concrete binding .cpp; schema1 bounded binary, explicit enum/string/blob/count validation và trailing-byte rejection. Numeric quantities dùng finite IEEE754 binary64; CAN decode vẫn validate integer raw domain trước conversion. Old diagnostic encoding giữ nguyên; primitive F64 được thêm mới, không thay U16/U32/I64/Blob behavior.

Main/fixture request wire ceiling4KiB; reverse callback16KiB. Những cap này không tự chứng minh native Driver aggregate pending bytes/allocations hoặc process RSS targets, vẫn cần measurements tại deployment gate.

Auth reuse existing BinderAuth: proof bind caller/callee/service/native operation/deadline/body; role/instance lấy từ verified scope. Read roles gồm TESTER/CORE_CONSUMER và known service roles. Hold owner dùng POWER_CLIENT hoặc authorized service role; owner instance không lấy từ payload. Chỉ TEST_ADMIN được input/gate/CAN/path/round/override fixture. Callback provider roles và generation phải được consumer kiểm; listener native endpoint phải trùng subscribing caller, name `<listener-api-name>.<authenticated-instance>`.

## 3. Execution và observation

RPC trực tiếp trên native concurrent workers; một private state mutex bảo vệ coherent snapshots/mutations. InputMgr nhận native peer-disconnect callback qua MainLooper, coalesce tối đa64peer IDs; overflow invalidate relevant authority conservatively. Không giữ state mutex qua Power RPC, OS/probe I/O hoặc reverse callback. Không dùng singleton toàn hệ thống.

Notifier giữ tối đa8observers, một latest-successor slot/observer. Observe capture initial snapshot R và reserve slot dưới cùng state/publication lock. Client chỉ `ActivateObservation(subscription,R)` sau khi nhận initial reply; update R+1 đến trước activation vẫn nằm trong latest slot và được giao dù không có update tiếp theo. Registration/activation có bound1s.

[PlantUML observation fence](diagrams/core-services-observe.puml) mô tả handshake. Callback là typed native reverse RPC, deadline50ms. Slow/broken callback đóng logical subscription; không chặn ingest hoặc peer khác. `Observation.valid_until`/`Change.valid_until` là stream-confidence lease1s, không phải business apply confirmation. Consumer `CheckObservation` trong500ms hoặc nhận successful callback để xác nhận continuity; quá lease/channel failure phải local UNCONFIRMED rồi resync. Missing subscription trả RESYNC_REQUIRED, không im lặng coi stream vẫn active. Unsubscribe/peer loss/stop release finite slots.

Signal freshness và hold/override expiry luôn được tính lại trên read/mutation từ origin monotonic, độc lập callback/tick delay. Notification tick10ms không thay clock-domain semantics hoặc hard real-time guarantee.

## 4. Power business allocation

PWR-SIM-1 giữ3000ms ignition stale,60000ms epoch, TTL1..15000ms,32global/8owner effective holds,256receipts120s. Token history tối đa256records, generation-retirement history tối đa64 mỗi input/gate; full history từ chối trước effect, không early-evict receipts.

Unknown source khác LOST. Valid equal input có revision mới làm mới origin; invalid attributable giữ last-valid. Resync chọn active generation có expected-current fence; retired/obsolete snapshots không phục hồi authority. Same-generation reconnect cần current source/gate snapshot và giữ nguyên last-valid origin; không tạo epoch mới. Gate STOPPING latch trong generation, RUNNING cũ không mở lại.

Epoch mở từ observed valid active→OFF cùng producer generation. Startup/restart/producer replacement OFF không có budget. Acquire existing owner/work không gia hạn. Effective expiry=min(grant/renew+TTL, original epoch end); source/gate outage không kéo thời gian và không ngăn intentional owner release. Token khác public debug hold_id; ListHolds/observers không trả mutation token.

Immutable mutation content gồm method kind, operation ID, Power/boot/clock/epoch/work/token/TTL và not_after. RPC request ID/deadline có thể mới cho logical retry; immutable not_after không đổi. Validate current Power/clock/content → exact retained lookup → unknown admission not_after≤1s/current conditions → reserve receipt → effect. Historical outcome và current token validity tách nhau. Không physical sleep hoặc kéo Lifecycle stop deadline.

## 5. VehicleData business allocation

VD-SIM-1 speed0x321 LE/raw0..25000, fuel0x322 BE/raw0..10000; DLC/actual length8, padding0, status0, sentinelFFFF invalid. Validation order và no-attribution flags theo original CAN profile. Fixture wire chứa frame bytes/flags và local adapter generation/sequence; sequence không được claim là CAN ECU replay protection.

Ingress được pin trước state-lock wait; decoder delay không làm trẻ sample. Invalid known chỉ đổi last-input; valid same value refresh origin, chỉ meaningful changes mới cần event. Source adapter resync giữ last-valid source generation riêng, không gắn sample cũ với session mới. Token bucket1000frames/s/burst256, counters saturating; không per-unknown-ID dictionaries hoặc raw-payload logs.

Ignition chỉ lấy authenticated Power current read: một refresh in-flight, deadline50ms, retry≤2/s ngoài một fresh-boundary refresh. Preserve exact last-known owner record/as_of; `current_receive_age_ms` tính từ original valid time, khác owner evaluation age. Cache ceiling=min(owner evaluation+500ms, origin+3000ms nếu owner FRESH). Expiry/timeout/disconnect → current null/UNCONFIRMED, history quality giữ nguyên. Canonical STALE chỉ đến từ Power assessment. Missing Power không fake OFF/zero và không block local speed/fuel.

## 6. Connectivity adapter và policy

Policy giữ2targets/path, slots1s,500ms round deadline,3all-fail rounds, evidence ceiling scheduled+1500ms và preferred recovery30s liên tục từ reachable completion. Missing slot reset continuity/stability, late/retired candidate results không kéo evidence. Per-path link/address/source-route readiness tách health; selected khác verified effect. `network_available` chỉ khi current verified Linux route và path usable.

Hai backend có nhãn riêng. `fixture` chạy state/policy tests và chỉ công bố simulated_effective; verified_effective UNKNOWN, NETWORK_AVAILABLE=false, không ghi thành NET-SIM-1 Linux PASS. `linux` thực hiện netlink/UDP thật nhưng chỉ trong process namespace trùng pinned `/run/netns/tcu-core`, khác PID1 namespace. Harness provision topology; adapter không setns, tạo link/address/rule, flush route hoặc sửa host default.

Trusted manifest fixed wifi-sim0/172.22.10.2→.1/table101 và cell-sim0/172.22.20.2→.1/table102. Probes source/device-bound đến controlled172.22.99.10/.11:37001, nonce/path/round correlation≤256bytes; new unbound canary đến.12:37002 xác minh selected egress/source. Numeric endpoints không qua DNS/TLS/broker/caster. Caller API không nhận arbitrary interface/namespace/shell text.

Verified effect đòi owned route dump khớp, unbound kernel RTM_GETROUTE FIB lookup trả expected device/source và canary echo thành công. Fingerprint giữ canonical unknown/nested route attributes và source rules; cache-age/expiry attributes được loại vì là observations thay vì configuration.

Before workers start, Connectivity drops capabilities: chỉ NET_ADMIN/NET_RAW khi already in pinned isolated namespace; scope invalid/fixture giữ zero capabilities, NO_NEW_PRIVS. Route writer chỉ own main default protocol186/metric4242. Foreign defaults, replaced devices hoặc protected route/rule drift freeze mutation. Auto connected WAN routes được quan sát như readiness; không được xóa để đạt policy.

Decision pins candidate/config-override/gate revisions, evidence/not_after và scoped fingerprint. Adapter kiểm scope/current plan trước potential kernel write; in-flight effect không có globally atomic cancellation. One route operation, no blind retry after uncertain ACK: reconcile actual OS/canary mà không phát RTM_NEWROUTE lần nữa. Original effect lower bound giữ qua reconciliation; late proof update actual state nhưng không reset500ms/2s hoặc ghi timing PASS. Stop leaves data plane installed, cancels bounded work, không rollback/flush host.

## 7. Gate disposition và evidence boundary

PP-003, VD-DP-002/003 và NET-DP-004 có working binding/clock/identity/fence decisions ở trên. PP-004/VD-DP-004/NET-DP-005 cần measurements, native Driver/kernel allocations và Ubuntu/BBB evidence; không closed từ code existence. NET-DP-002 có scoped Linux implementation, actual namespace/route test vẫn cần privilege. Config owner adoption/real Lifecycle participants chưa được triển khai trong increment này, không tự baseline CP/LP gates.

[Checkpoint](../project/core-services-progress.md) giữ commands/findings/pending. Unit controlled-clock tests không thay real time/OS/Ubuntu acceptance. Main là author và direct/self-reviewer, không có independent reviewer trong task này; user chưa yêu cầu sub-agents. Current verification và trace được ghi khi executable/test harness hoàn tất.
