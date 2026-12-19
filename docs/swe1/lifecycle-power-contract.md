# LifecycleMgr ↔ PowerMgr — semantic contract LC-POWER-1

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

## Vai trò của tài liệu

Hợp đồng này xác định cách Lifecycle cấp operating gate cho Power và các consumer, cùng cách giữ stop identity/deadline qua lỗi kết nối và restart.

Power quyết định hold/idle từ input chuẩn; Lifecycle công bố gate; supervisor giữ stop latch và thực thi bên ngoài nhóm. Các bên kiểm tra cùng context trước mutation.

**Thuật ngữ cần biết.**

- **RUNNING/STOPPING/UNKNOWN:** được phép nhận việc mới / đã có stop intent / chưa xác nhận được quyền hiện tại.
- **Control epoch:** lần chạy có quyền điều khiển; chỉ mở lần mới theo điều kiện supervisor/operator.
- **Rearm:** cho phép bắt đầu run mới sau khi có bằng chứng run cũ đã dừng.
- **Deadline:** mốc cuối tuyệt đối; reconnect hoặc retry không tự tạo thêm thời gian.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

**Document:** ICD-LCP-001. **Schema/contract:** 1. **Version:** 0.1 Proposed. **Ngày:** 2026-11-24, Asia/Saigon.
Owners: LifecycleMgr phát gate/context, PowerMgr consume; supervisor giữ stop intent. Không phải bound IDL hoặc product test result.
Sources: [Lifecycle SRS](lifecycle-manager-requirements.md), [PowerMgr SRS](power-manager-requirements.md), [system addendum](../sys2/lifecycle-control-addendum.md), [public discussion](../proposals/lifecycle/design-discussion.md).
Gate này refine Power PP-002 ở mức semantics; không đóng PP-003/004 hoặc các LP implementation gates.

## 1. Phân biệt các trục trạng thái

| Trục / owner | Giá trị | Quy tắc |
|---|---|---|
| Operating mode / Lifecycle | INITIALIZING/ACTIVE/PARKED/STANDBY/PREPARING_STOP/STOPPED | PARKED không đồng nghĩa stopped, asleep hoặc idle eligible |
| Gate phase / Lifecycle publication | RUNNING/STOPPING | UNKNOWN là effective consumer-local state khi authority chưa xác định; không phải một giá trị RUNNING mặc định |
| Capability lifecycle / owner + OS evidence | STARTING/RUNNING/STOPPING/STOPPED/FAILED | Process RUNNING không thay readiness/health |
| Readiness / capability owner | READY/NOT_READY + reason | Input chưa có có thể chỉ khiến dữ liệu UNAVAILABLE; không tự làm read API not ready |
| Health / owner + HealthMgr aggregation | UNKNOWN/OK/DEGRADED/FAULT | Health report không xác định manifest stop hoặc chứng minh process đã exit |

Lifecycle có thể self-init xong/gate RUNNING trong STANDBY dù chưa nhận Power snapshot.
Nếu supervisor/control authority chưa đồng bộ thì operating mode INITIALIZING và consumer gate UNKNOWN, read API vẫn báo được lý do.
STOPPED terminal observation thuộc outside supervisor observer khi Lifecycle đã exit; không bắt process chết phát final event.

## 2. Gate snapshot v1

GetStopGate và initial/reconnect ObserveStopGate trả cùng một semantic snapshot nhất quán.
Field time dùng host monotonic domain; milliseconds là đơn vị semantic của profile, integer encoding/range do LP-003 chốt.
`null` nghĩa chưa có/không áp dụng; không dùng số0 làm timestamp chưa biết.

| Field | Nội dung / validation |
|---|---|
| contract_version | 1; major/schema không hỗ trợ bị reject trước diễn giải state |
| boot_id | Identity host boot; khác boot không so monotonic timestamps trực tiếp |
| clock_id | Host monotonic clock domain đã thống nhất với Power; UTC không được dùng tính deadline |
| lc_generation | Identity runtime instance/publisher Lifecycle; restart đổi identity, không đại diện một stop mới |
| revision | Tăng khi meaningful gate state/authority fields đổi trong lc_generation; cho phép coalesced skips, không chấp nhận duplicate/lùi |
| supervisor_generation | Identity authority instance cung cấp intent/status; đổi generation bắt buộc revalidate latch/state, không tự NO_STOP |
| scope_id | Group/manifest scope được cấp quyền, không phải target PID tùy ý |
| control_epoch | Identity run/control instance do supervisor/operator authorize; Lifecycle restart không đổi nó |
| phase | RUNNING nếu self-init + authoritative NO_STOP trong epoch; STOPPING nếu accepted intent đã latched |
| stop_id | null ở RUNNING; stable stop identity ở STOPPING, tồn tại qua lc_generation thay đổi |
| accepted_at | null ở RUNNING; t0 monotonic supervisor linearization ở STOPPING, trước báo ACCEPTED |
| deadline | null ở RUNNING; accepted_at+5000ms bất biến ở STOPPING |

Stop manifest/config revision và participant process identities thuộc immutable stop record được QueryStop tham chiếu bằng stop_id/scope/control_epoch.
Bound IDL phải cho phép đối chiếu record đó; không suy participant từ HealthMgr heartbeat hoặc PID đơn lẻ.
Power vẫn có source generation/revision riêng, không dùng lc_generation/control_epoch thay thế producer identity của ignition.

## 3. Authority, ordering và resync

1. Xác thực endpoint và scope quyền caller; xác nhận supported schema và boot/clock domain trước dùng timestamp.
2. Authenticated resync chọn active lc_generation, supervisor_generation và current scope/control_epoch. Generation IDs không có thứ tự số/từ điển.
3. Áp dụng coherent current snapshot; trong active generation chỉ nhận revision lớn hơn last-applied. Snapshot delivery trùng không tạo effect mới.
4. Drop retired-generation event hoặc revision trùng/lùi, dù payload là RUNNING hoặc counter lớn. Coalesced revision gaps được phép; stream gap/disconnect cần current-state resync.
5. Disconnect hoặc generation/authority chưa xác minh làm effective gate UNKNOWN. Event thường không được tự chọn publisher/epoch mới để mở admission.
6. Sau Lifecycle restart, resync supervisor authority trước publication. Nếu current epoch chưa accepted stop và supervisor xác nhận NO_STOP, self-init xong được RUNNING lại trong cùng epoch. Nếu stop đã latched, giữ STOPPING/stop_id/t0/deadline dù lc_generation mới; không replay default RUNNING.

Supervisor generation thay đổi không chứng minh intent cũ đã biến mất. Chưa xác minh được recovery record thì UNKNOWN và LP-005 recovery gate.
Chỉ **sau accepted stop** mới yêu cầu authorized control epoch mới và confirmed old scope STOPPED để trở lại RUNNING; ignition ON hoặc coordinator restart không hủy stop.
Normal UNKNOWN→authenticated same-epoch NO_STOP→RUNNING là recovery hợp lệ trước stop, không phải new-run action. Same-epoch RUNNING cũ không mở stop đã latched.
Gate snapshot chỉ là observation tại revision, không phải atomic distributed transaction hoặc quyền thực thi sleep.

## 4. PowerMgr reaction matrix

| Effective gate | Power read/observe | Acquire/Renew hold | Owner ReleaseHold |
|---|---|---|---|
| RUNNING | Hoạt động với source/ignition quality thực | Được xét tiếp các điều kiện Power: source AVAILABLE, adapter connected, OFF/FRESH/last-input VALID và epoch budget | Được xét identity/envelope/cache; không cần idle eligibility |
| STOPPING | Vẫn phản ánh dữ liệu đến khi process được dừng | New mutation bị từ chối sau khi quan sát gate; không đợi hold expiry mới stop | Vẫn được xét release; không kéo dài stop |
| UNKNOWN | Không được bịa source LOST hoặc ignition OFF; report authority thiếu | Chặn acquire/renew và idle eligibility | Vẫn được xét release dù source/gate outage |

Exact retained Power operation retry theo Power SRS có thể trả historical grant cùng current token validity trong STOPPING/UNKNOWN; không phải new mutation/grant.
Power result cache đầy có thể từ chối release trước effect; hold vẫn hết hạn theo deadline gốc, không được gia hạn để chờ release.
Lifecycle stop không đợi Power query/release/hold timeout. Grant xảy ra trước khi Power nhận STOPPING không trì hoãn supervisor deadline hoặc cấp quyền nhận workload mới.
Không hứa mọi consumer nhận STOPPING đồng thời, hoặc guarantee final notification trong abrupt-loss case.

## 5. Ignition và operating context

PowerMgr tiếp tục là canonical quality owner. ObservePowerContext là latest-state/coalesced; Power nhận equal-value sample mỗi 1 s không bắt buộc phát notification mỗi lần.
Lifecycle dùng owner context được xác thực gồm source generation/revision, `source_snapshot_evaluated_at`, `last_valid_original_at`, value_status và last_input_status.
`revalidate_by = last_valid_original_at+3000ms` là conservative ceiling cho việc dùng cached context, không phải một source quality transition do Lifecycle sở hữu.
Tại `now >= revalidate_by`, chưa có context mới hợp lệ thì authority=false/CACHE_UNCONFIRMED; mốc boundary không được áp dụng thành canonical source STALE.
Trước khi dựa vào context qua ceiling, Lifecycle refresh/revalidate current Power context có giới hạn. Current owner response FRESH/VALID với valid reception mới có thể giữ authority; response chỉ lặp old metadata không gia hạn ceiling.
Nếu refresh timeout/authority chưa xác định thì `ignition_authoritative=false`, reason CACHE_UNCONFIRMED/STALE_CONTEXT, giữ known operating mode; không tự gán canonical STALE từ cache cũ.
Quality cuối owner đã báo chỉ được hiển thị kèm evaluation time và dấu context chưa xác nhận, không trình bày như current truth.
Canonical STALE tại age>=3000 ms lấy từ current Power assessment; owner-reported INVALID khi nhận làm mất authority, giữ last-valid value/time. IPC receipt không reset tuổi gốc.
Power snapshot sau reconnect/retired-generation/duplicate không làm historical signal fresh. Exact refresh cadence, timeout/load/queue bound thuộc LP-003/004 trước implementation; không unbounded blocking hoặc every-sample event mandate.
Sau own init và NO_STOP hiện hành: no known ignition→STANDBY; valid OFF→PARKED; valid ACC/ON/START→ACTIVE.
Known mode gặp stale/invalid/disconnect thì giữ mode, authoritative=false và reason; capability áp dụng policy của chính nó.
Source UNKNOWN độc lập ignition quality; không tự đổi operating mode thành OFF/STOPPED. Source LOST không chứng minh process termination.
Accepted stop luôn giữ PREPARING_STOP/STOPPING bất kể ignition thay đổi; không auto cancel vì ON.

## 6. Immutable stop và outside observations

RequestSoftwareStop pin boot/clock, authorized scope/control_epoch, manifest/config, operation ID/content và immutable not_after.
Unknown admission phải commit trước not_after, trong <=1 s từ valid ingress; acceptance t0 bắt đầu stop deadline5 s riêng.
Profile này có thể tới6 s ingress→deadline; start-marker clarification phải review LP-001, không claim5 s từ tester/CLI request.
CLI/evidence phân biệt request_received_at, admission outcome/observation time, accepted_at=t0 và deadline. Unknown time là null/reason; reply trễ không thay t0 và timeout có thể là outcome chưa xác định.
Lifecycle instance identity không phải stop identity. Supervisor record tồn tại qua coordinator restart trong cùng boot với supported supervisor-survival assumption.
Exact accepted retry trong epoch trả cùng stop record và current observations, kể cả sau deadline; không thêm budget hoặc re-execute.
Payload/deadline đổi cùng ID bị conflict. Operation khác trong scope đang stopping chỉ nhận cùng stop reference; old-epoch mutation không tác động run mới.
Absent local history hoặc reply timeout có thể là outcome unknown; query supervisor, không suy no effect hoặc blind replay với identity/deadline mới.
Tại t0+4 s hết cleanup profile; t0+5 s đóng băng deadline outcome. Enforcement/observer hoạt động ngoài stopped TCU group.
GRACEFUL/FORCED cần confirmed exit của toàn manifest tại deadline; thiếu confirmation là INCOMPLETE/STOP_INCOMPLETE, không chỉ dựa kill đã gửi.
Stop/flush ACK không tự chứng minh process exit hoặc durable record. Current exit observations đến muộn giữ timestamp riêng, không sửa deadline verdict thành Pass.
Outside CLI chỉ báo current STOPPED khi confirmed toàn scope kể cả Lifecycle đã thoát; không yêu cầu final event từ Lifecycle.

## 7. Recovery và implementation gates

Latch survival chỉ được chọn cho Lifecycle crash/restart khi supervisor/adapter vẫn sống, trong cùng boot. Không ngầm bảo đảm disk durability qua reboot hoặc supervisor crash.
Supervisor unknown/mất state: fail closed cho new admission/rearm; giữ explicit reason và query path nếu còn. Fail closed không chứng minh enforcement còn hoạt động.
Chỉ operator authorized new-run sau confirmed old STOPPED mới tạo control_epoch/process instances mới; INCOMPLETE không đủ rearm. Quy tắc này không cấm normal same-epoch authority resync trước accepted stop.
Active manifest/deadline không hot-reset bởi config; exact apply/restart semantics thuộc pinned profile và LP-002/003.
PP-002 đã có proposed semantic contract; LP-002 actual latch/unit/cgroup/timer/manifest/DAG, LP-003 binding/auth/replay, LP-004 finite budgets/timing measurements và LP-006 participant adoption còn mở.
Power PP-003 có working native binding/clock/fence và fixture implementation, [core ICD](../swe3/core-services-interface-contract.md)/[tests](../verification/core-services-verification.md) giữ current evidence. PP-004 và real Lifecycle participant/supervisor/stop timing/resource gates chưa closed. Full shared Lifecycle–Power campaign NOT RUN; fixture STOPPING/hold tests không thay real contract integration hoặc target acceptance.
