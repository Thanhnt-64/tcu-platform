# Đặc tả yêu cầu phần mềm — Positioning

**Document:** SRS-POS-001. **Version:** 0.1 engineering draft. **Ngày:** 2026-12-05, Asia/Saigon.
**Profile:** POS-SIM-1. **Owner/process:** Positioning / `positioning-service`, một business process riêng.
**Status:** Proposed; assistant BA/Software Architect soạn; scoped peer-agent document review xác nhận CDR-001/002 CLARIFIED; chưa user baseline.
**Evidence:** chưa implementation; toàn bộ product/integration/BBB scenarios **NOT RUN**.

## 1. Mục đích, nguồn và thẩm quyền

Positioning cung cấp current GNSS fix, last-valid history và CorrectionSink cho receiver giả lập.
Môi trường là Ubuntu BBB + laptop/external simulator; không giả định có GNSS radio, RTK receiver hoặc phần cứng mới.
Nguồn: [SYS-POS-001..010](../sys2/application-requirements.md#5-positioning-and-ntrip), [SYS.2 platform](../sys2/platform-requirements.md), [SYS.3](../sys3/system-architecture.md), [catalog](../sys3/service-catalog.md).
Contract: [POS-DATA-1](positioning-data-contract.md). PlantUML: [fix](diagrams/positioning-fix.puml), [correction](diagrams/positioning-correction.puml).
Dependencies: [Config owner contract](configuration-owner-contract.md), [Lifecycle SRS](lifecycle-manager-requirements.md), [Power SRS](power-manager-requirements.md).
IPC reuse: [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md); business semantics không bị thay bằng framework defaults.

| Nguồn quyết định | Thẩm quyền / giới hạn |
|---|---|
| User constraints | Simulation trước; một business service/process; applications tách khỏi platform; không tác động phần cứng thật |
| SYS.2/SYS.3 hiện có | GNSS 1 Hz, stale 3 s; RTCM payload 1023 bytes, staging aggregate 64 KiB/2 s, forwarding 200 ms và correction stale 5 s là engineering targets chưa đo |
| User decision ADR-002 | Reuse SocketDesignService cho IPC đã được chọn; binding/authentication/resource integration còn mở |
| Đề xuất POS-SIM-1 | Bounds altitude, split staging, finite capacities, sink generation/handshake và timing allocation trong tài liệu này chờ review |
| Chưa được xác nhận | Runtime feasibility, protocol binding, authentication, receiver write/cancel capability và full NTRIP requirement coverage |

Fix label RTK_FLOAT/RTK_FIXED chỉ là báo cáo của simulator; không chứng minh Positioning giải RTK hoặc nhận correction có ích.
Spec review/static checks không phải product Pass, automotive compliance hoặc baseline acceptance.

## 2. Phạm vi, owner và điểm tích hợp

| Thành phần | Owned state / trách nhiệm |
|---|---|
| Positioning | Sole GNSS input adapter và sole receiver sink adapter; canonical accepted fix/age/history; current sink context, pending sink staging và counters |
| External GNSS simulator | Sinh source report có sequence/quality; source UTC không đặt system clock; quyền test control riêng |
| External receiver simulator | Nhận complete frame; discard incomplete transmission khi connection reset; không phải business process TCU |
| NTRIP App tương lai | Caster HTTP/TLS/auth/TCP, mountpoint/backoff/network recovery, RTCM framing/CRC24Q, GGA construction/send cadence, PARKED policy và sender staging |
| ConfigMgr | Durable desired snapshot; Positioning tự activate full-owner snapshot và report actual runtime |
| Lifecycle/Power/Health | Operating mode/stop, source/ignition, aggregate health; không sửa GNSS fix hoặc mở receiver adapter thay Positioning |

Không implement NTRIP/MQTT application trong slice này; future interface không được gọi là đã triển khai.
Positioning không mở caster session, không kiểm tra credential, không điều khiển route, không tính terrestrial RTK.
CorrectionSink nhận **một complete validated RTCM3 frame**, không nhận HTTP chunks hoặc luồng RTCM chưa phân khung.
Chỉ future NTRIP owner parse/resync stream và xác nhận CRC24Q; sink được defensive-check integrity nhưng không thành NTRIP engine thứ hai.
PARKED không mặc định dừng Positioning; policy pause caster/drop sender staging thuộc future NTRIP App.
Source/sink unavailable là business quality của capability, không tự làm toàn bộ local read/status API NOT_READY.

## 3. State model và semantic APIs

Các trạng thái độc lập: source connection, latest input validity, reported fix type, position freshness/usability, UTC quality, sink health và correction delivery freshness.
Current position chỉ có coordinates khi current source context hợp lệ, latest accepted report usable và position age <3000 ms.
NO_FIX là accepted report hợp lệ: current position null ngay, dù last-valid history mới 1 ms; report time không thay last-valid-position time.
Malformed report không thành NO_FIX: báo INVALID với typed cause, giữ accepted report/history/time; usability cũ chỉ còn tới mốc freshness vốn có.
Sau >=3000 ms không có usable update, position freshness STALE; trước usable fix đầu tiên hoặc sau authority reset là UNAVAILABLE.
NO_FIX có thể đi cùng freshness FRESH của last-valid history chưa hết 3 s nhưng luôn `position_usable=false`.
History có thể còn sau producer restart/disconnect nhưng chỉ đọc qua historical API, không được dùng làm current/GGA.

| API / event | Contract |
|---|---|
| IngestSimulatedFix | Trusted TCU adapter pin immutable complete-report ingress trước queue/auth/schema validation; accept chỉ sau validation, giữ nguyên origin và admission deadline |
| GetCurrentFix | Atomic latest snapshot; current position nullable, source report/quality/age/reasons, Positioning/source generation, revision/evaluated_at |
| GetLastValidFix | Historical snapshot hoặc HISTORY_UNAVAILABLE; giữ origin reception context, generation và `historical=true`; không cấp current eligibility |
| GetGGAInputs | Trả typed inputs khi current usable, age <3 s và source UTC valid; nếu không trả POSITION_UNUSABLE/UTC_UNAVAILABLE, không lấy history |
| ObserveFix | Atomic Get-and-Observe: snapshot tại revisionR và successor fence cùng state-order boundary; full successor/gap semantics theo POS-DATA-1, bounded coalescing |
| GetSinkStatus / ObserveSinkHealth | Current receiver/sink generation, health, staging/counters, last delivery/freshness; Observe dùng cùng atomic snapshot-to-successor fence; caster UNMANAGED |
| OpenCorrectionStream | Future NTRIP caller đã xác thực handshake current instance/profile/clock/sink; sink cấp stream admission context, không tin client nonce đơn lẻ |
| SubmitCorrectionFrame | Submit complete validated frame + immutable original ingress context; ACK là admission, chưa phải complete delivery |
| CloseCorrectionStream | Revoke current stream context, drop its pending frames; explicit outcome, không replay khi caller quay lại |

APIs là semantic names, không định nghĩa class/thread/wire IDL; binding vào SocketDesignService ở SWE.2.
Read timeout/disconnection khác business error; RPC request ID không thay source/frame identity hoặc stream/sink generation.
`GetSinkStatus.caster_session_state=UNMANAGED`; future consumer report phải ghi owner/time/confidence riêng, không giả current caster truth.
Admission không retry tự động sau timeout; resync current stream/sink context và counters, không replay frame có outcome không rõ.

| Error/result | Điều kiện / recovery |
|---|---|
| AUTH_DENIED / INVALID_REQUEST | Sai quyền hoặc type/range/version/length; không mutation, không allocation vượt cap |
| SOURCE_CONTEXT_STALE / DUPLICATE_OR_OBSOLETE | Source generation/session/sequence không hiện hành; không refresh reception age |
| POSITION_UNUSABLE / UTC_UNAVAILABLE / HISTORY_UNAVAILABLE | Business data chưa đủ; read API vẫn phục vụ được status |
| CLOCK_DOMAIN_MISMATCH / PROFILE_MISMATCH | Boot/monotonic domain hoặc active config không được xác nhận; không tự đổi timestamp/profile |
| STREAM_CONTEXT_STALE / SINK_CONTEXT_STALE | Retired/unknown current session, stream hoặc sink generation; handshake lại, bỏ backlog |
| FRAME_INVALID / FRAME_EXPIRED | Sai complete-frame envelope/integrity hoặc now >= ingress+2000 ms; drop/count, không write |
| SINK_UNAVAILABLE / STOPPING | Receiver chưa sẵn sàng hoặc owner đã thấy stop; không giữ frame chờ reconnect |
| RESOURCE_EXHAUSTED / DEADLINE_EXCEEDED | Không còn finite capacity hoặc không handoff được trong deadline; admission/delivery outcome được phân biệt |

## 4. Software requirements

Mỗi dòng dưới là một requirement definition duy nhất; “phải” chỉ proposed engineering contract.

| ID | Yêu cầu quan sát được | Parent | Planned verification |
|---|---|---|---|
| SWE-POS-001 | Positioning phải chạy một process riêng, sở hữu duy nhất GNSS input và receiver sink adapter; fix/read/status phải hoạt động khi NTRIP/Cloud app vắng mặt | SYS-POS-001/003; SYS-OPS-001 | VPOS-01/21 |
| SWE-POS-002 | Input phải nhận report simulator ở 1 Hz, giữ source_simulated=true và source fix label; không suy RTK quality từ RTCM arrival | SYS-POS-001/003/005 | VPOS-02/18 |
| SWE-POS-003 | Usable report phải có finite latitude [-90,90], longitude [-180,180], altitude [-1000,20000] m và finite ground speed >=0; invalid/unknown enum phải trả typed cause trước thay accepted position/time | SYS-POS-001/002 | VPOS-03/04 |
| SWE-POS-004 | NO_FIX phải được accept như valid source report, cho phép null position; nó phải làm current position unusable ngay và không refresh last-valid-position time | SYS-POS-002/005 | VPOS-05 |
| SWE-POS-005 | Malformed input phải cập nhật last-input INVALID/counter riêng, giữ last accepted report và last-valid time; không bịa NO_FIX hoặc refresh usable age | SYS-POS-002/003 | VPOS-04/06 |
| SWE-POS-006 | Current freshness phải thành STALE khi now-last-valid original complete-report TCU ingress >=3000 ms; trusted adapter phải pin mốc trước queue/auth/validation và giữ nguyên khi accept; UTC/IPC/processing/read/resync không được reset age | SYS-POS-002; SYS-OPS-004/005 | VPOS-06/07/28 |
| SWE-POS-007 | Startup/Positioning restart phải current UNAVAILABLE tới input mới; source restart/disconnect phải invalidate current authority, giữ history tách biệt và không phục hồi historical fix như fresh | SYS-POS-002; SYS-OPS-005 | VPOS-01/08 |
| SWE-POS-008 | Source selection phải bind authenticated producer instance/session và increasing sequence; retired generation, duplicate hoặc obsolete input không được thay state hoặc age | SYS-POS-001/002; SYS-OPS-006 | VPOS-08/09 |
| SWE-POS-009 | Accepted equal-value sample có sequence mới phải dùng origin ingress đã pin của sample đó; report tới admission tại/quá ingress+1000ms phải reject/no accepted-state effect; UTC validity/synchronization riêng khỏi coordinate usability/freshness clock | SYS-POS-001/002; SYS-OPS-004/005 | VPOS-07/09/28 |
| SWE-POS-010 | Read phải trả atomic generation/revision/evaluation snapshot cùng current nullable position, quality/age/reasons; historical read phải đánh dấu history và origin context rõ | SYS-POS-002/003; SYS-OPS-001 | VPOS-10 |
| SWE-POS-011 | ObserveFix/SinkHealth phải atomic Get-and-Observe snapshotR + successor fence, initial/reconnect authenticated current generation; full successor nêu base_revision để chứng minh continuity, drop duplicate<=applied revision; khi không chứng minh được phải explicit GAP/RESYNC_REQUIRED hoặc close, không silently miss update; coalescing hữu hạn không chặn owner | SYS-POS-002/003; SYS-OPS-010 | VPOS-10/11/29 |
| SWE-POS-012 | GetGGAInputs chỉ trả current usable source data với valid UTC và position age <3000 ms; NO_FIX, stale, source authority loss phải suppress ngay dù history còn mới | SYS-POS-005 | VPOS-05/06/12 |
| SWE-POS-013 | POS-SIM-1 phải trả typed GGA inputs thay vì sentence; GGA builder/checksum/send 5 s thuộc future NTRIP slice, không được báo đã satisfy toàn SYS-POS-005 | SYS-POS-005 | VPOS-12/27 |
| SWE-POS-014 | CorrectionSink phải chỉ admit complete RTCM3 frame có payload <=1023, frame <=1029 bytes và upstream validation assertion từ authorized current NTRIP context; không lấy IPC/read boundary làm frame boundary | SYS-POS-006; SYS-OPS-011 | VPOS-13/14 |
| SWE-POS-015 | Sink phải validate envelope length/preamble/reserved bits và current context trước admission; defensive CRC failure nếu được kiểm tra phải reject/count, không mở HTTP/parser engine hoặc tin payload identity như authentication | SYS-POS-006; SYS-OPS-006 | VPOS-13/22 |
| SWE-POS-016 | Stream admission phải được sink cấp sau authenticated handshake current sender/sink instance, active profile và shared boot/clock; arbitrary nonce/generation từ caller không được tự authorize | SYS-POS-007; SYS-OPS-005/006 | VPOS-15/22 |
| SWE-POS-017 | Mọi accepted frame phải giữ immutable first-complete-frame ingress monotonic, host boot/clock, caster stream generation, sink generation và profile ref; IPC transit không được reset hoặc thay origin age | SYS-POS-007; SYS-OPS-004/005 | VPOS-14/15 |
| SWE-POS-018 | Unknown clock/boot/generation/profile, future ingress hoặc frame age >=2000 ms phải reject trước write; generation/profile mismatch không được sửa envelope rồi replay | SYS-POS-007; SYS-OPS-004/005 | VPOS-14/15/23 |
| SWE-POS-019 | Sink staging phải cap 32 frames và 32768 RTCM bytes, tính cả queued/in-flight/partial-write copies; overflow phải drop oldest queued complete frames/count trước admission, không evict active partial transmission | SYS-POS-007; SYS-OPS-010/011 | VPOS-16 |
| SWE-POS-020 | Shared contract phải reserve tối đa 32768 bytes phía future NTRIP/IPC và 32768 bytes phía sink, aggregate <=65536 bytes và <=64 frame slots; mọi userspace correction copy/fragment phải được charge đúng bucket, không cấp 64 KiB cho mỗi owner | SYS-POS-007; SYS-OPS-009/010 | VPOS-16/27 |
| SWE-POS-021 | Sink phải expiry-check tại admission, dequeue và mỗi write progress; complete handoff phải kết thúc trước original ingress+2000 ms, không được start/continue write tại hoặc quá expiry | SYS-POS-007 | VPOS-14/17 |
| SWE-POS-022 | Handoff phải nonblocking hoặc cancellable với finite deadline; timeout/partial interruption phải close/reset receiver context, count interruption, drop pending và không báo complete delivery; unbounded blocking write bị cấm | SYS-POS-007/008; SYS-OPS-010 | VPOS-17 |
| SWE-POS-023 | Receiver disconnect/reset phải revoke sink và bound stream generations, drop pending tại sink và báo invalidation để future sender discard; reconnect phải handshake mới và chỉ nhận stream data ingress sau handshake | SYS-POS-007 | VPOS-18/19 |
| SWE-POS-024 | Sender restart/disconnect phải revoke its stream/drop pending nhưng không tự đổi healthy physical sink identity; Positioning restart hoặc receiver reconnect phải cấp sink identity mới; mọi old frame/context phải bị reject | SYS-POS-007; SYS-OPS-005 | VPOS-19 |
| SWE-POS-025 | Với ready sink và controlled load, sink admission-to-complete delivery phải <=100 ms khi original ingress age lúc admission <=100 ms; integration phải đo original ingress-to-complete <=200 ms, không thay mốc bằng IPC receipt | SYS-POS-008 | VPOS-20/27 |
| SWE-POS-026 | Sink phải báo delivery freshness UNAVAILABLE trước delivery đầu, FRESH sau complete delivery và STALE tại >=5000 ms từ complete delivery cuối; report original ingress age riêng, không coi đó là RTCM observation age | SYS-POS-003/008; SYS-OPS-004 | VPOS-20 |
| SWE-POS-027 | Fix validity/age, UTC quality, sink health, sink delivery freshness và caster-session state phải độc lập; caster thuộc future NTRIP nên Positioning phải trả UNMANAGED, không fabricate NO_FIX khi caster lỗi | SYS-POS-003 | VPOS-18/21 |
| SWE-POS-028 | Không được persist/recover offline RTCM; frame ACK phải phân biệt ADMITTED với DELIVERED/DROPPED, timeout không được gây blind automatic replay | SYS-POS-007; SYS-OPS-010 | VPOS-19/24 |
| SWE-POS-029 | Positioning phải adopt full-owner CONFIG-OWNER-1: GNSS profile/input endpoint/receiver endpoint khác actual phải WAIT_RESTART, pin active context, activate chỉ current authorized new instance rồi report actual ref; desired mới không giả APPLIED | SYS-CFG-001/002/004/005/007 | VPOS-23 |
| SWE-POS-030 | Config failure/missing endpoint phải báo per-capability reason và actual/desired riêng; không dùng endpoint/profile thay thế hoặc replay old correction dưới config mới; source unavailable không chặn independent status/read | SYS-CFG-004/006/007; SYS-POS-003 | VPOS-01/23 |
| SWE-POS-031 | Sau observed STOPPING phải đóng source-control/stream/frame admission, cancel bounded writes/drop staging và release chính xác adapter/subscription/timer resources trong cleanup <=1000 ms, không kéo dài Lifecycle deadline 5 s hoặc điều khiển điện thật | SYS-OPS-001/010; SYS-POS-007 | VPOS-24 |
| SWE-POS-032 | Local read/status phải trả <=1 s, report progress/health <=2 s ở tải chuẩn; missing GNSS/caster không tự thành process failure hoặc global NOT_READY | SYS-OPS-001/002; SYS-POS-003 | VPOS-01/20/21 |
| SWE-POS-033 | Read-only, source injection/profile control và correction submission phải có authenticated roles riêng; schema/source labels hoặc Driver endpoint ID không tự chứng minh quyền | SYS-OPS-006/008; SYS-POS-001/007 | VPOS-22 |
| SWE-POS-034 | Payloads/observers/in-flight calls/log state phải theo finite count+byte/time caps §5; overflow phải reject/coalesce/drop có counter và không chặn owner hoặc dùng tài nguyên owner khác | SYS-OPS-003/009/010/011 | VPOS-11/16/25 |
| SWE-POS-035 | Logs/status phải có owner generation/revision/reason/time/counters, rate-limit invalid flood; không ghi raw correction payload, caster credential hoặc secret và không dùng UTC jump để thay deadline | SYS-OPS-003/004/005/008 | VPOS-07/25 |
| SWE-POS-036 | Verification phải lưu revision/profile/seed/environment/load/expected-actual và measured timing; document checks không được gọi product Pass; NTRIP deferred coverage phải được công bố PARTIAL | SYS-OPS-013; SYS-POS-004..010 | VPOS-26/27 |

## 5. POS-SIM-1 profile và finite budgets

Các con số mới là đề xuất, chưa đo BBB; count và byte cap áp dụng đồng thời, limit nào tới trước có hiệu lực.
Budget RTCM tính **application-controlled userspace staged bytes**, gồm transport/codec copies; socket/kernel buffering và metadata phải được inventory riêng tại POS-DP-003/004.

| Resource / policy | Proposed bound / overflow |
|---|---|
| Usable fix / report | Nominal 1 Hz; input encoded <=1024 bytes; một current accepted report + một last-valid history, tổng decoded state <=4096 bytes |
| Input adapter buffers | <=2 encoded reports /2048 bytes; immutable complete-report ingress trước queue/validation; admission chỉ khi now<ingress+1000ms, overflow/expiry reject/drop không refresh accepted time |
| Fix numeric/time | Altitude MSL [-1000,20000] m; finite speed >=0; stale >=3000 ms; UTC valid/sync tách riêng |
| Receiver topology | Một configured GNSS input, một receiver sink, một authorized active correction sender/stream; không multi-caster merge |
| Correction payload/envelope | RTCM <=1029 bytes; semantic envelope encoded <=1536 bytes; reject length trước allocate; metadata budget riêng <=16 KiB tại sink |
| Sink correction staging | <=32 frames và <=32768 RTCM bytes, age <2000 ms từ original ingress; executing frame có cùng quota |
| Future sender + IPC staging | <=32 frame slots và <=32768 correction bytes kể cả fragments/copies; integration gate trước future app code |
| Aggregate correction | <=64 frame slots và <=65536 correction bytes; fixed split không cho mượn quota, no offline disk backlog |
| In-flight IPC work | <=8 read/status/Observe-initial calls, mỗi response<=4096 bytes + <=4 correction submissions; request<=1536 bytes, residence<=1000ms; reject khi full |
| Observers | <=8 tổng; mỗi observer một coalesced snapshot <=4096 bytes, tổng <=32768 bytes; blocked delivery >=1000 ms disconnect+resync |
| Stream/source identities | Chỉ một current source session/stream; không unbounded retired-ID history: current-context equality + authenticated handshake reject IDs khác |
| Counters/logging | 24 named uint64 saturating counters; 32 KiB RAM log buffer; <=5 records/s burst10, record <=512 bytes; overflow aggregate counter |
| Snapshot/API status | <=4096 bytes; reads <=1000 ms, progress <=2000 ms; missing dependencies phải có typed reason |
| Handoff / correction freshness | Local sink <=100 ms; shared integration <=200 ms; original ingress expiry 2000 ms; delivery STALE >=5000 ms |
| Stop / persistence | Cleanup <=1000 ms trong existing system5s; zero durable correction records; abrupt kill không có flush/final-event guarantee |

Snapshot revision tăng khi accepted sample/context/status thay meaningful state; time-based freshness luôn evaluate tại read/decision dù timer callback chậm.
Counter saturation không wrap và không làm admission fail; metadata/Driver RSS/CPU không bị ẩn trong payload quota.
Roles semantic là `position-read`, `gnss-test-admin`, `correction-submit`; cấp nhiều role phải explicit trong deployment policy.
`gnss-test-admin` chỉ điều khiển fixture/profile qua authorized test path, không bypass validation hoặc ConfigMgr desired/actual policy.
Current source handshake không đợi NTRIP hoặc receiver READY; current sink handshake không tạo GNSS usable fix.
Heartbeat/progress của process không thay valid report reception hoặc complete correction delivery time.
Tối đa hai internal management subscriptions (Config/Lifecycle), mỗi subscription một latest snapshot <=4096 bytes; reconnect không tạo subscription trùng.
Stop cleanup release đúng một input adapter, một receiver adapter, tối đa một correction stream, hai management subscriptions và các timer/observer hiện hữu.
Không đóng resource của service/process khác; late callback sau generation/stop fence không được mở lại adapter hoặc admission.
Local read có thể trả final STOPPING snapshot trong cleanup; không hứa read tiếp sau process đã exit.
Under load là [SYS.2 application §8](../sys2/application-requirements.md#8-proposed-acceptance-load-and-cross-business-scenarios): GNSS1Hz, <=8 latest-state consumers, controlled peers <=50ms RTT và các business workload đã nêu.
Sink performance fixture thêm RTCM <=10 complete frames/s, mỗi frame <=1029 bytes; profile này cần integration review, không cam kết Internet caster timing.
Không suy từ split quota hoặc 100 ms allocation rằng shared NTRIP pipeline đã được xác minh.

## 6. Planned verification

Tất cả case dưới đây **NOT RUN**; component test dùng clock/adapter kiểm soát, integration dùng process riêng và real selected IPC.

| Case | Setup / action | Expected evidence |
|---|---|---|
| VPOS-01 | Startup không source/NTRIP, invalid source endpoint, query current/history/status | Current UNAVAILABLE, history unavailable; independent APIs trả reason <=1s, không fake READY cho adapter lỗi |
| VPOS-02 | Feed 1Hz từng usable fix type | Fields/source_simulated/quality giữ nguyên; không claim RTK calculation |
| VPOS-03 | Lat/lon endpoints, altitude endpoints, zero speed; vượt biên và nonfinite từng field | Boundary accepted; invalid rejected có field cause trước state/time change |
| VPOS-04 | Unknown enum, broken schema, NaN, oversized report sau good fix | INVALID/counter; last accepted position/time giữ nguyên; không NO_FIX giả |
| VPOS-05 | Good fix rồi NO_FIX ở age1ms và2999ms | Current position/GGA null ngay; last-valid time/history không refresh |
| VPOS-06 | Ngừng usable input; invalid/NO_FIX xen kẽ tại2999/3000/3001ms | Position freshness STALE tại3000; không dùng report time thay position time |
| VPOS-07 | UTC absent/invalid/unsync/sync và jump ±1h; delayed IPC/read/resync | Coordinate quality tách UTC; age/deadlines không đổi theo UTC/IPC |
| VPOS-08 | Restart Positioning, generator restart, same-generation disconnect | Current authority mất; history không fresh; new authenticated source session cần input mới |
| VPOS-09 | Equal valid values/new sequence; duplicate/lower sequence/retired session | Chỉ new accepted sample refresh; no unbounded retired-ID cache |
| VPOS-10 | Concurrent reads/events qua update/restart, resubscribe | Snapshot coherent; generation/revision/evaluated_at/origin history đúng |
| VPOS-11 | Tám observer chậm, observer thứ9, blocked1s và event flood | Coalesce finite; slow observer disconnect/resync; ingest còn tiến triển |
| VPOS-12 | GGAInputs with usable/NO_FIX/stale, UTC absent và optional GGA auxiliary absent | Typed candidate/reasons; không sentence/checksum/send implementation claim |
| VPOS-13 | Complete frame0/1023-byte payload, wrong length/preamble/reserved bits, corrupt defensive CRC | Correct boundary admit; invalid reject/count; no HTTP/framing engine |
| VPOS-14 | Transit delay; ingress age1999/2000ms, future timestamp và boot mismatch | Original age preserved; expired/unknown-clock no write; payload <=1029 |
| VPOS-15 | Forged stream nonce, retired sink/stream/profile, new authorized handshake | Only current sink-issued context accepted; no silent timestamp/gen reset |
| VPOS-16 | Fill count/byte caps with varied sizes, concurrent IPC copies và active partial write | Sink<=32/32768; aggregate<=64/65536; oldest queued complete drop counters; executing frame không evict |
| VPOS-17 | Sink backpressure/partial write sát2s và cancel timeout | No write tại/quá expiry; interruption/reset/drop count; incomplete receiver frame discarded, no DELIVERED |
| VPOS-18 | Disconnect receiver nhưng GNSS tiếp tục; caster loss consumer scenario | Sink/correction state đổi riêng; fix không thành NO_FIX; reconnect không backlog |
| VPOS-19 | Sender restart, sink restart, receiver reconnect; replay admitted/ambiguous old frame | Correct identities revoked; old frames rejected, only post-handshake ingress allowed |
| VPOS-20 | Controlled ready sink10fps + full reference load; stop valid frames5s | Local<=100ms with ingress<=100ms; delivery stale at5000ms, receive/observation age distinct |
| VPOS-21 | NTRIP/Cloud/Health absent; source unavailable; PARKED mode | Fix/status isolated; caster UNMANAGED; PARKED không tự stop Positioning |
| VPOS-22 | Read-only caller injection/submit; forged payload principal; unauthorized handshake/control | Typed AUTH_DENIED before effect; no implicit trust Driver/source label |
| VPOS-23 | Desired GNSS/sink profile change during queue, delayed old config reports | WAIT_RESTART/actual pinned; no old-frame replay into new profile; report current instance/target only |
| VPOS-24 | STOPPING while queued/partial write; abrupt kill and restart | Admission closed, cleanup<=1s trong5s; resources released; no RTCM persistence/replay/final-event promise |
| VPOS-25 | Oversized calls, in-flight caps, metadata/log flood, counters near max | Reject before allocation; byte/count/time caps; counters saturate; no secrets/raw RTCM log |
| VPOS-26 | Review reproducibility evidence manifest and proposed profile gates | Revision/environment/seed/load recorded; absent runtime evidence remains NOT RUN |
| VPOS-27 | Trace review + future NTRIP integration plan (chưa implement) | SYS-POS shared coverage PARTIAL; receive-age, framing/CRC, GGA cadence and end-to-end timing still require future app tests |
| VPOS-28 | Complete usable report ingress1000ms, queue/process1900ms, read4000ms; separately process at2000ms | Origin1000 giữ nguyên, age3000/STALE tại4000 (không age2100/FRESH); admission tại2000 rejected DEADLINE_EXCEEDED/no accepted-state/time effect |
| VPOS-29 | Inject NO_FIX và receiver invalidation đúng atomic snapshot/observe boundary; duplicate<=R, coalescing và mất continuity | Change nằm trong initial snapshot hoặc fenced successor; current unusable/sink revoked không silently miss; duplicate ignored; GAP/close buộc resync |

## 7. Traceability và cổng trước code

| System parent | Positioning allocation / coverage |
|---|---|
| SYS-POS-001/002 | SWE-POS-001..012: simulation input/current/history/quality; Positioning portion specified, implementation NOT RUN |
| SYS-POS-003 | SWE-POS-010/026/027/032: fix/sink status; **PARTIAL**, authoritative caster/receive status thuộc deferred NTRIP |
| SYS-POS-004 | **DEFERRED**, không Positioning allocation; NTRIP HTTP/TLS/auth/session chưa implement |
| SYS-POS-005 | SWE-POS-004/012/013: current GGA inputs; **PARTIAL**, builder/checksum/required send5s thuộc deferred NTRIP |
| SYS-POS-006 | SWE-POS-014/015: validated-frame boundary; **PARTIAL**, stream framing/CRC24Q thuộc deferred NTRIP |
| SYS-POS-007 | SWE-POS-016..024/028: sink constraints + future aggregate contract; **PARTIAL**, sender/IPC aggregate evidence chưa có |
| SYS-POS-008 | SWE-POS-025/026: sink allocation/delivery age; **PARTIAL**, original-ingress200ms và NTRIP last-valid-receive5s cần app integration |
| SYS-POS-009/010 | **DEFERRED**, PARKED/caster backoff/network recovery thuộc future NTRIP; Positioning không claim coverage |
| SYS-CFG-001/002/004..007 | SWE-POS-029/030: whole-owner desired/actual/restart adoption; Config persistence không thuộc Positioning |
| SYS-OPS-001..006/008..011/013 | SWE-POS-006..011/015..020/025/029..036: bounded local control/time/security/resources/evidence |

| Gate | Owner / bắt buộc trước affected code |
|---|---|
| POS-DP-001 | User + BA/Architect: review POS-SIM-1 altitude/fields, caps, 100ms allocation và partial parent coverage; draft không tự thành accepted profile |
| POS-DP-002 | Architect + IPC Developer: ADR-002 IPC-001/002/004 principal/roles, canonical schema, deadline mapping, session/source/sink fencing và authenticated resync |
| POS-DP-003 | Positioning + future NTRIP owner + IPC Integrator: xác nhận fixed32+32KiB counting mọi userspace copy/fragments, caller-loss invalidation và no replay; chốt future NTRIP SRS trước app code |
| POS-DP-004 | Developer + Verification: select receiver adapter hỗ trợ bounded nonblocking/cancel write, deadline guard/final-byte evidence và incomplete-frame discard; inventory kernel/IPC buffers, metadata/RSS/CPU trên Ubuntu/BBB |
| POS-DP-005 | Positioning + Config/Lifecycle owners: trusted deployed schema, actual/desired/restart fencing, stop subscription/admission và manifest/resource-release evidence; không tự restart hoặc kéo dài stop |
| POS-DP-006 | Verification + reviewer độc lập: run component/integration/load/fault cases với revision/environment; receive-age/GGA/NTRIP end-to-end tests còn deferred, không đánh Pass từ static checks |

[Peer-agent document review](../verification/core-data-services-review.md) xác nhận CDR-001/002 CLARIFIED sau khi đọc lại ingress/fence semantics, diagrams và vectors đã sửa; original findings và resolution được giữ trong review record.
Document peer review không phải runtime verification; product/integration scenarios vẫn NOT RUN.
Không gate nào được đóng chỉ vì đã có một draft hoặc cùng ý kiến giữa các agent.
