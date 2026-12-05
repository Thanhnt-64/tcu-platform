# Đặc tả yêu cầu phần mềm — VehicleData

**Document:** SRS-VD-001. **Version:** 0.1 engineering draft. **Ngày:** 2026-12-05, Asia/Saigon.
**Status/profile:** Proposed / `VD-SIM-1`. **Owner/process:** VehicleData / `vehicle-data-service`.
**Môi trường:** Ubuntu trên BBB; laptop chạy nguồn/harness giả lập; mỗi business service một process.
**Evidence:** chưa implementation hoặc user baseline; scoped review/disposition được ghi tại [core data services review](../verification/core-data-services-review.md); toàn bộ product cases **NOT RUN**.

## 1. Mục đích, nguồn và thẩm quyền

VehicleData cung cấp latest state của ba tín hiệu, hỗ trợ đọc và quan sát có giới hạn; không cung cấp event history đầy đủ.
Nguồn chuẩn: [Vehicle Data SYS.2](../sys2/vehicle-data.md), [service catalog](../sys3/service-catalog.md), [SYS.3 synchronization](../sys3/diagrams/vehicle-synchronization.puml).
Hợp đồng liên quan: [PowerMgr](power-manager-requirements.md), [Lifecycle–Power](lifecycle-power-contract.md), [Config owner](configuration-owner-contract.md).
IPC tái sử dụng [SocketDesignService theo ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md); tên API dưới đây chưa là bound IDL.
Chi tiết dữ liệu/vectors: [signal profile](vehicle-data-signal-profile.md). Sơ đồ: [flow](diagrams/vehicle-data-flow.puml), [resync](diagrams/vehicle-data-resync.puml).

| Thẩm quyền | Nội dung |
|---|---|
| User agreement | Ba signal/domain/cadence/stale threshold; hai trục quality, last-valid preservation; latest-state/coalescing/slow-consumer principles trong SYS.2 |
| User direction | Business service/process độc lập, mô phỏng external, CAN và SOME/IP độc lập; chưa triển khai apps hoặc code trong slice này |
| Engineering proposal | CAN fixture nguyên gốc, encoding, cache protocol, tài nguyên và timing VD-SIM-1; không tự trở thành user acceptance |
| Gate trước affected code | VD-DP-001..006 bên dưới; SYS.2 draft/budget và agreement không phải product verification hoặc compliance evidence |

Ngưỡng freshness đã thống nhất không bị thay bằng framework default. CAN IDs/scale là fixture học tập do assistant đề xuất, không phải DBC/OEM specification.
Tài liệu tham chiếu tinh thần ASPICE; không tuyên bố ISO/AUTOSAR compliance hoặc mức capability.

## 2. Phạm vi và ownership

| Thành phần | Trách nhiệm |
|---|---|
| VehicleData | Sole writer speed/fuel, validation, last-valid receive context, quality, counters, snapshot generation/revision và bounded observation |
| CAN adapter trong VehicleData | Nhận hai classic CAN frame mô phỏng, decode/filter; không tự thành business daemon; không ghi ignition |
| PowerMgr | Canonical ignition writer/quality/input generation/revision/origin timestamps; cách tạo ignition input thuộc Power profile/harness |
| VehicleData ignition projection | Chỉ đọc Power context; giữ nguyên owner facts và tách projection authority khỏi canonical quality |
| ConfigMgr | Durable desired configuration và owner reconciliation; VehicleData sở hữu actual activation, không đọc/ghi trực tiếp Config DB |
| Lifecycle / supervisor | Operating mode, stop intent/enforcement; VehicleData chỉ phản ứng với stop đã quan sát |
| Consumer / harness | Read/observe theo quyền / điều khiển nguồn mô phỏng riêng; read API không là signal setter |

Không bao gồm CAN–SOME/IP arbitration/fusion, physical cross-signal rules, DTC store, MQTT/Telemetry app, operating-mode authority hoặc nguồn điện thật.
Không suy ECU disconnect từ CAN im lặng; input endpoint availability, freshness và process health là các trục độc lập.

## 3. Mô hình dữ liệu và thời gian

Speed/fuel canonical record gồm `signal_id`, typed `value|null`, unit, `value_status`, `last_input_status`, `last_valid_received_at|null` và `receive_age_ms|null`.
`value_status = UNAVAILABLE/FRESH/STALE`; `last_input_status = NONE/VALID/INVALID`. Không dùng quality enum gộp.
Startup chưa có valid input: value/time/age null, UNAVAILABLE/NONE; invalid-only đổi last-input thành INVALID, vẫn UNAVAILABLE và age null.
Input valid, kể cả cùng value, thay last-valid value/time và last-input VALID. Input invalid attributable chỉ đổi last-input INVALID; không gia hạn tuổi.
Age là `floor((snapshot_monotonic - last_valid_received_at)/1ms)`, không âm; so stale dùng độ chính xác clock nội bộ với `age >= threshold`.
Receive time là thời điểm adapter nhận đầy đủ frame tại ingress, không phải thời điểm decoder dequeue hoặc phép đo vật lý; unknown timestamp không thay bằng 0.
Live fixture phát sample hiện tại; v1 không có source measurement timestamp, sequence hoặc khả năng phát hiện mọi historical replay trên CAN.
UTC/time-quality chỉ là metadata; đổi UTC ±1 giờ không đổi freshness. Timestamp khác boot/clock không được trừ trực tiếp.

Snapshot có `contract_version=1`, `boot_id`, `clock_id`, `vd_generation`, `snapshot_revision`, `evaluated_at`, profile/config actual reference và cả ba signal views.
`vd_generation` là identity mới mỗi process instance, không là PID hoặc thứ tự số/từ điển. Revision tăng trong generation khi retained state/metadata đổi; không tăng chỉ vì age trôi.
Một snapshot capture serialized state tại một observation point; các age cùng dùng evaluated_at. Đây không là phép đo vật lý đồng thời của ba signal.
Revision có thể nhảy do quiet valid inputs/coalescing; revision skip đơn thuần không chứng minh mất continuity. Mọi event mang full latest snapshot cùng generation/revision.
Meaningful change gồm value, hai status, source/projection availability/authority hoặc config actual; không buộc event cho mỗi valid sample hoặc mỗi tick age.

### 3.1 Ignition projection và cache confidence

Mỗi ignition view có `last_known_owner_record|null`, `current|null`, `current_authority`, reason, `owner_observed_at` và `source_observation_age_ms|null`.
Owner record giữ nguyên Power/input generation, Power revision, input revision, source snapshot evaluation time, origin last-valid time, input availability, value và hai status.
`last_known_owner_record` là last observed fact với owner `as_of`; disconnect/cache expiry không xóa last-good hoặc viết lại quality đó thành UNAVAILABLE/STALE.
`current` chỉ có khi context được xác nhận; age hiện tại được tính từ origin cùng boot/clock, không từ lúc IPC nhận. Nguồn age và tuổi quan sát dependency được đặt tên riêng.
CONFIRMED xác nhận current owner assessment, không cấp quyền business/idle/operating mode; owner input availability vẫn độc lập freshness.
Trước Power sync, `current=null`, authority UNCONFIRMED/reason DEPENDENCY_UNAVAILABLE; known signal vẫn đọc được và owner history nếu có vẫn truy cập được.
Power có thể không phát event khi nhận valid ignition cùng giá trị. VehicleData revalidate bằng bounded current read; không dựa vào event silence để tự suy owner STALE.
Cache ceiling khi owner báo FRESH là `min(owner_evaluated_at+500ms, last_valid_original_at+3000ms)`; khi owner báo STALE/UNAVAILABLE là owner_evaluated_at+500ms.
Tại/qua ceiling, phải revalidate trước khi trả `current`; chưa thành công thì current=null, authority UNCONFIRMED/reason CACHE_UNCONFIRMED; giữ last-known record/as_of.
Canonical STALE chỉ lấy từ current Power assessment. IPC receipt/duplicate old evaluation không gia hạn cache; evaluation mới có thể xác nhận cache nhưng không thay last-valid freshness boundary.
Valid equal-value input với input revision mới có thể cập nhật origin trong current read dù không có event; Power/input ordering phải được bind tại VD-DP-003.
Power disconnect làm current authority unconfirmed ngay khi được quan sát. Same-generation reconnect giữ last-known, không tự fresh; authenticated resync quyết định current.
Authenticated Power/input generation replacement retire old current state; old records chỉ historical. New generation chưa có valid input thể hiện owner UNAVAILABLE/null, không khôi phục cache fresh.
Power clock khác domain, future/negative age context hoặc revision/origin tự mâu thuẫn làm projection unavailable với reason; speed/fuel và read API vẫn hoạt động.

## 4. API, lỗi và observation protocol

| API | Contract |
|---|---|
| `ReadSignal(signal_id)` | Một view kèm cùng snapshot header; UNKNOWN_SIGNAL khác known UNAVAILABLE, dependency-unconfirmed hoặc invalid-last-input |
| `ReadSnapshot()` | Ba signal views coherent như mục 3; không gọi nhiều ReadSignal rồi gọi đó là atomic multi-signal snapshot |
| `ObserveState()` | Initial/reconnect full latest snapshot và successor stream được establish nguyên tử về ngữ nghĩa; tối đa 8 consumer |
| `GetStatus()` | Lifecycle/readiness/health/reason độc lập source state, applied config ref, bounded counters/quota/continuity state |

Business read/observe là read-only; simulator control dùng đường test-admin riêng của adapter/Power, không thêm public injection setter ở API này.
Các lỗi ổn định: AUTH_DENIED, INVALID_REQUEST, UNKNOWN_SIGNAL, UNSUPPORTED_VERSION, RESOURCE_LIMIT, NOT_READY, STOPPING và RESYNC_REQUIRED.
Clock/dependency lỗi là reason trong known signal view; transport timeout/disconnect khác business rejection và không được giả thành value=0/OFF.
Không trả exception text/payload thô hoặc credential; error detail hữu hạn. Canonical error-to-wire/schema nằm trong VD-DP-002.

1. Authenticate provider/caller, schema, boot/clock và channel/session trước bind active vd_generation hoặc active Power generation.
2. Binding phải thực hiện atomic get-and-observe, hoặc subscribe trước rồi snapshot+buffer/catch-up có fence tương đương; không dùng read-rồi-subscribe trần.
3. Consumer nhận snapshot R rồi chỉ áp dụng revision >R trong generation đã bind; duplicates/lùi/retired generation bị drop, không refresh tuổi.
4. Unexpected generation event làm authority/continuity unconfirmed và yêu cầu authenticated resync; không tự chọn generation mới bằng counter lớn.
5. Latest-state coalescing được phép nếu vẫn giữ successor/latest semantics; không quảng bá intermediate history lossless.
6. Overflow, interruption hoặc không chứng minh successor continuity phải phát explicit gap/RESYNC_REQUIRED hoặc đóng stream quan sát được; client resync current snapshot.

Slow consumer không block ingest hoặc consumer khác. Không phát xong gap được thì đóng channel; không chờ consumer ACK vô hạn khi stop.
Resync không phát backlog cũ như current. Provider restart tạo generation mới và current speed/fuel UNAVAILABLE; ignition chờ current Power sync.

## 5. Software requirements — proposed contract

| ID | Yêu cầu phần mềm | Parent | Planned case |
|---|---|---|---|
| SWE-VD-001 | Chỉ nhận speed/fuel qua mapping VD-SIM-1; ignition chỉ project Power; không fusion/arbitration SOME/IP | SYS-VD-001/025 | VVD-01/16/24 |
| SWE-VD-002 | Validate type, domain, DLC/status/padding/sentinel theo profile trước cập nhật canonical value; valid zero phải được giữ là dữ liệu | SYS-VD-001/025 | VVD-02/03/04 |
| SWE-VD-003 | Startup speed/fuel và new provider generation phải null/UNAVAILABLE/NONE; không load historical cache như fresh | SYS-VD-004/016 | VVD-01/18 |
| SWE-VD-004 | Invalid known signal chỉ đặt last-input INVALID; giữ nguyên last-valid value/time và không đổi signal khác | SYS-VD-002/006 | VVD-05/06 |
| SWE-VD-005 | Invalid-only startup phải UNAVAILABLE/null-age/INVALID; không tạo implicit zero hoặc OFF | SYS-VD-003/008 | VVD-06 |
| SWE-VD-006 | Valid input cùng/khác value phải cập nhật origin receive time, last-input VALID và chất lượng FRESH khi age dưới threshold | SYS-VD-005/012 | VVD-07 |
| SWE-VD-007 | Self-owned value STALE khi age >=500ms speed hoặc >=3000ms fuel; đọc không trả FRESH quá boundary dù timer trễ | SYS-VD-007/022 | VVD-08/09 |
| SWE-VD-008 | Age dùng monotonic ingress last-valid time, floor ms, null khi chưa có valid; UTC jump/dequeue delay không gia hạn tuổi | SYS-VD-009/022, SYS-OPS-004/005 | VVD-09 |
| SWE-VD-009 | Unknown/unattributable frame chỉ drop/counter; không invalidate tùy ý speed/fuel/ignition | SYS-VD-018 | VVD-04/10 |
| SWE-VD-010 | Endpoint availability độc lập freshness; CAN silence không xác nhận ECU disconnect; same-generation reconnect không tự refresh | SYS-VD-017 | VVD-11 |
| SWE-VD-011 | Preserve exact ignition owner identities/revisions/timestamps/value/status; IPC reception không là valid ignition input | SYS-VD-002/009/017 | VVD-16/17 |
| SWE-VD-012 | Revalidate ignition theo cache ceiling; unconfirmed dependency tách current authority khỏi last-known owner quality, không fake canonical STALE | SYS-VD-007/012/019 | VVD-16/17 |
| SWE-VD-013 | Power/input generation mới chỉ được chọn qua authenticated resync; retire old context và không phục hồi historical current | SYS-VD-010/016 | VVD-18/19 |
| SWE-VD-014 | ReadSignal phân biệt unknown với known unavailable; trả last-good value/unit, hai status/age và explicit as_of/authority khi projection unconfirmed | SYS-VD-019 | VVD-01/06/17 |
| SWE-VD-015 | Snapshot capture một coherent state/revision/evaluated_at; age riêng từng signal; source instances/times không được ngụ ý simultaneous measurement | SYS-VD-020 | VVD-12 |
| SWE-VD-016 | Observe initial/reconnect phải fence snapshot với successor stream; consumer không bị bỏ sót update ở ranh giới sync vô hạn | SYS-VD-010/013 | VVD-13 |
| SWE-VD-017 | Chỉ apply revision tiến trong active generation; drop duplicates/retired events và resync unexpected generation | SYS-VD-010/016 | VVD-14/19 |
| SWE-VD-018 | Meaningful changes phải quan sát được dưới latest-state semantics; age tick/equal sample không buộc event, nhưng valid sample vẫn refresh origin | SYS-VD-011/012 | VVD-07/14 |
| SWE-VD-019 | Consumer chậm không block ingest/peers; allowance/progress hết phải gap hoặc close và yêu cầu resync, không silently promise history | SYS-VD-014/015/024 | VVD-15/20 |
| SWE-VD-020 | Tải chuẩn phải đạt ingress→state <=100ms, read <=100ms, meaningful change→normal consumer <=200ms | SYS-VD-021 | VVD-21 |
| SWE-VD-021 | Stale notification <=100ms sau boundary; ignition cần current owner assessment và dependency timing evidence, không stale bằng cache | SYS-VD-022 | VVD-08/16/21 |
| SWE-VD-022 | Config hợp lệ/resources sẵn sàng: API ready <=10s không đợi source; resync <=1s khi channel/dependency ổn định | SYS-VD-023, SYS-OPS-001 | VVD-01/18/21 |
| SWE-VD-023 | Enforce tối đa8 observer và64KiB/observer; observer thứ9 RESOURCE_LIMIT; sau1s no-send-progress không tăng backlog | SYS-VD-023/024, SYS-OPS-010 | VVD-15/20 |
| SWE-VD-024 | Enforce finite raw/request/log/payload quotas tại mục6; flood drop trước unbounded allocation, counters không tạo map theo arbitrary CAN ID/caller | SYS-VD-014/024, SYS-OPS-003/010/011 | VVD-10/20/22 |
| SWE-VD-025 | Bounded status/counters phải phân biệt source quality, projection confidence, queue drops và process readiness/health; logs rate-limit không lộ secret | SYS-VD-017, SYS-OPS-001/003/006 | VVD-11/22/23 |
| SWE-VD-026 | Validate/pin full owner config; FIXED-V1 không hot đổi threshold/mapping; adopt actual keys chỉ qua CP-006 và owner contract | SYS-CFG-002/004/005/007 | VVD-24/25 |
| SWE-VD-027 | Serialized activation phải fence owner/session/target, report actual full snapshot sau switch; Config outage không đổi confirmed runtime hoặc fake APPLIED | SYS-CFG-001/004/005 | VVD-25 |
| SWE-VD-028 | Read/observe/test control phải có quyền riêng và authenticated provider/session; unsupported schema/clock không được diễn giải như valid signal | SYS-VD-025, SYS-OPS-006/011 | VVD-19/23 |
| SWE-VD-029 | Sau observed stop, ngừng input admission, từ chối new business calls/observations bằng STOPPING; drain/cancel hữu hạn không kéo dài stop | SYS-OPS-001/013, SYS-LC-007 | VVD-26 |
| SWE-VD-030 | Abrupt loss không bảo đảm flush/final event; restart reset current state, không đòi Power/Lifecycle/consumer sống để hoàn tất cleanup | SYS-VD-016, SYS-OPS-013, SYS-LC-008 | VVD-18/26 |
| SWE-VD-031 | Read/injection separation và decoded numeric tolerance1e-6 đơn vị phải kiểm chứng bằng original vectors; không claim actual DBC/physical-age compliance | SYS-VD-025, SYS-OPS-013 | VVD-02/03/24 |
| SWE-VD-032 | Tài nguyên/process/IPC phải đo cùng platform; không cấp toàn SYS-OPS-009 envelope cho VehicleData hoặc gọi fixture budget là Pass | SYS-OPS-009/010/013 | VVD-20/21/22 |

## 6. VD-SIM-1 timing, tài nguyên và configuration

Tất cả số mới dưới đây là engineering defaults Proposed. SYS.2 targets được kế thừa chưa có số đo; không là bảo đảm real CAN lossless.

| Hạng mục | Profile / overflow |
|---|---|
| Tải chuẩn | 3 signal theo catalog; speed10Hz, fuel1Hz; Power ignition change+1Hz;8 consumer đọc1Hz và Observe; một pause consumer là fault case |
| Ingress | Classic8-byte frames; decoder admission token bucket1000frames/s, burst256; queue <=256frames và<=16KiB payload, chạm trước thì drop newest/counter |
| Kernel/transport | Proposed CAN receive-buffer request64KiB; kiểm chứng effective bound/drop accounting tại VD-DP-004; raw kernel loss chỉ báo known/unknown, không bịa exact delivery |
| Reads | <=16 in-flight requests; request<=1KiB, encoded response/event<=8KiB; reject RESOURCE_LIMIT trước giữ payload vượt quota |
| Observers | <=8, <=64KiB retained unsent bytes mỗi consumer gồm binding buffers; coalesce latest;1s no-send-progress hoặc allowance hết =>gap/close |
| Payload/log state | Application-managed transient payload tổng<=1MiB; log queue<=16KiB, entry<=512B,5entry/s burst10; counters uint64 saturating có saturation flag |
| Timing | State/read100ms, meaningful event200ms, stale event100ms, ready10s, stable-channel resync1s; normal load như trên |
| Power revalidation | Cache ceiling500ms hoặc earlier fresh boundary; một refresh in-flight, timeout50ms, retry tối đa2/s ngoài boundary refresh; failure báo UNCONFIRMED |
| Stop | Ngừng admission khi observed stop; release queues/sockets và cancel pending local work <=500ms sau observation; không thêm grace vào Lifecycle deadline |
| Resource evidence | RSS/CPU/kernel/Driver queues và total platform allocation thuộc VD-DP-004/IPC-003/006;1MiB payload không đại diện total RSS |

Ready nghĩa config/schema và local required API resources hợp lệ; thiếu sample hoặc Power chỉ làm signal unavailable/unconfirmed, không giữ toàn API im lặng.
Normal latency targets cho ignition đòi Power current-read/timer/transport budget đã review; dependency quá deadline phải trả unavailable reason trong read budget, không fake quality.
Config policy `FIXED-V1`: catalog/domain/cadence/threshold/mapping pin theo versioned trusted profile; chưa khai báo key runtime VehicleData trong CFG-SIM-1 fixture catalog.
Nếu sau này nhận ConfigMgr keys: full-owner snapshot, schema/default source/apply policy phải được adopt tại CP-006; mapping/threshold đổi RESTART_REQUIRED cho profile này.
Không triển khai HOT threshold ngầm. Đề xuất HOT tương lai phải review ngay cách re-evaluate last-valid state, boundary/event và pin semantics trước enable.
ConfigMgr unavailable không reset last confirmed actual; existing runtime tiếp tục snapshot đã pin. Startup config invalid báo NOT_READY/reason, không âm thầm dùng mapping khác.

## 7. Planned verification — tất cả NOT RUN

Giữ exact revision/build/profile, Ubuntu/kernel, clock seed, input vectors và actual traces khi chạy; Markdown/vector arithmetic không là product test.

| Case | Setup / hành động | Expected evidence |
|---|---|---|
| VVD-01 | Startup không CAN/Power; read cả catalog và ID lạ | Speed/fuel null/UNAVAILABLE/NONE; ignition known/current unavailable có reason; UNKNOWN_SIGNAL riêng; ready không đợi nguồn |
| VVD-02 | Speed min/max/interior/endian vectors trong profile | 0/250/60km/h đúng tolerance; sentinel/out-of-range không thành valid zero |
| VVD-03 | Fuel min/max/interior/endian vectors | 0/100/50% đúng BE arithmetic; sentinel/100.01% bị loại |
| VVD-04 | Status nonzero, reserved status/padding, wrong DLC/length, RTR/EFF/ERR/FD, unknown ID | Attribution theo profile; chỉ known attributable thay last-input; các signal khác nguyên vẹn |
| VVD-05 | Valid60 rồi raw25001 và status invalid lặp | Value/origin giữ60; last-input INVALID; invalid không kéo dài FRESH |
| VVD-06 | Invalid-only startup từng known signal, sau đó valid zero | UNAVAILABLE/null age/INVALID tới valid; zero được chấp nhận và phục hồi VALID |
| VVD-07 | Repeated valid unchanged, quan sát age rồi dừng input | Origin refresh dù không cần per-sample event; sau silence chuyển STALE đúng boundary |
| VVD-08 | Controlled clock threshold-1ns/threshold/threshold+1ns; delay stale callback | Read không FRESH tại >=threshold; stale event target đo riêng |
| VVD-09 | Delay decoder queue; UTC±1h; fractional-ms age | Age theo ingress monotonic, floor ms; precision stale không theo rounded display |
| VVD-10 | Unmapped/malformed flood vượt token/queue | Bounded state/counters, explicit drops; không arbitrary invalid hoặc exact delivery claim |
| VVD-11 | Adapter observed disconnect; CAN silence; same-session reconnect | Availability tách quality; reconnect không refresh; không suy ECU disconnected từ silence |
| VVD-12 | Update speed/fuel liên tục khi ReadSnapshot/ReadSignal | Một captured revision/evaluation point; age riêng; không torn multi-signal snapshot |
| VVD-13 | Update giữa subscribe và snapshot, trong cả connect/reconnect | Initial R và successor/latest update được fence; không mất update vô hạn |
| VVD-14 | Coalesced skips, duplicate/lower revision, quiet valid inputs | Latest semantics đúng; metadata refresh không cần tick event; obsolete event không refresh |
| VVD-15 | Pause1consumer30s,7peer tiếp tục; block gap send |64KiB/1s policy kích hoạt gap/close; ingest/peers đạt budget; resync current thay backlog |
| VVD-16 | Power nhận same-value valid1Hz nhưng không event; stop input | Bounded revalidation giữ true origin/authority; owner báo STALE ở threshold, cache không tự fake STALE |
| VVD-17 | Power disconnect/refresh timeout trước/sau cache ceiling | Last-good/owner statuses/as_of còn đọc; current unavailable/UNCONFIRMED với reason, IPC receipt không reset age |
| VVD-18 | Restart VD; restart Power/input producer; abrupt kill | New generation/current reset; only authenticated current sync restores; historical cache không thành fresh |
| VVD-19 | Forged/unexpected generation, retired events high revision, mismatched clock/schema | Reject/unconfirmed/resync; không override current authority bằng event tự nhận source mới |
| VVD-20 |8+1observers;16+1reads; fill byte quotas/coalescing queues | Explicit RESOURCE_LIMIT/drop/gap, no unbounded allocation; measured transport/kernel shares ghi riêng |
| VVD-21 | Tải chuẩn với source/Power/channel khỏe; timestamp biên API/state/event | Measure100/100/200/100ms, ready10s và resync1s; lưu failures, không infer Pass từ spec |
| VVD-22 | Saturate counters/log sink; raw flood và payload oversize | Saturating counters/flag, rate limit và byte caps; RSS/CPU tổng phải đo, không chỉ payload estimate |
| VVD-23 | Unauthorized read/control, malformed request và leak scan | Auth roles tách; bounded typed errors; không raw secrets hoặc setter từ read |
| VVD-24 | Inspect isolation, CAN original vectors và attempted threshold HOT | SOME/IP/Power writer độc lập; no DBC claim; FIXED-V1 chặn runtime threshold change |
| VVD-25 | Config session/target race, restart-required whole snapshot, manager outage | Fence/full actual report theo owner contract; no fake APPLIED hoặc silent reset; adoption chưa gate-closed |
| VVD-26 | Stop trong ingest/read/Observe rồi abrupt loss trước cleanup | New admission STOPPING; local release<=500ms target; không guarantee final event/flush hoặc tăng stop deadline |

## 8. Traceability, gates và review status

Requirement table là forward allocation; toàn bộ SYS-VD-001..025 có ít nhất một SWE-VD parent link; CFG/OPS bổ sung ownership/quality constraints.
Các case VVD-01..26 là kế hoạch, chưa chạy; không dùng self-check để ghi user acceptance hoặc independent review.

| Gate | Owner / phải hoàn tất trước affected code |
|---|---|
| VD-DP-001 | User + BA/Architect: review VD-SIM-1 mapping/profile/default budgets; xác nhận các lựa chọn mới, không mở lại quality agreement đã chốt |
| VD-DP-002 | Architect/Developer: SocketDesignService binding/IDL/auth roles, byte ownership, snapshot+Observe fence, gap/deadline/session/boot encoding; IPC-001..005 còn mở |
| VD-DP-003 | Power/VehicleData owners: bind exact current-read/revision/input-generation semantics, equal-input origin refresh, cache ceiling và owner stale timing; review PP-003/004, LC-POWER-1 không là runtime proof |
| VD-DP-004 | Developer/integrator/verification: Ubuntu/BBB inventory, CAN endpoint/filter/drop limits, effective kernel/Driver quotas, latency và total RSS/CPU allocation; chạy VVD/evidence trước acceptance |
| VD-DP-005 | Config/VehicleData owners: CP-006 adoption của real schema/full snapshot/RESTART_REQUIRED/fencing; fixture catalog không tự cấp key cho VehicleData |
| VD-DP-006 | Lifecycle/VehicleData owners: participant stop binding/order/identity, local500ms timing và supervisor independence theo LP-002/003/004/006; không hứa flush khi abrupt loss |

Trạng thái bàn giao: **Proposed draft đã có scoped peer-agent document review**; chưa user baseline, affected code hoặc product verification. Review scope, original findings và disposition theo hồ sơ liên kết ở đầu tài liệu.
