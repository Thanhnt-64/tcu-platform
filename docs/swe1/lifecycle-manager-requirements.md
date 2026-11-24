# Đặc tả yêu cầu phần mềm — LifecycleMgr

**Document:** SRS-LCM-001. **Version:** 0.1 engineering draft. **Ngày:** 2026-11-24, Asia/Saigon.
**Profile:** LCM-SIM-1. **Owner/process:** LifecycleMgr / `lifecycle-service`.
**Status:** Proposed; ba agent Customer/Architect/Developer review theo vai, chưa user baseline.
**Implementation/evidence:** chưa implementation; toàn bộ product, fault-injection và hardware tests **NOT RUN**.

## 1. Mục đích, nguồn và thẩm quyền

LifecycleMgr cung cấp operating context và điều phối software stop của TCU workloads giả lập trên Ubuntu.
Một business service là một process; app/adaptation tách lớp; không suspend, reboot hoặc cắt điện BBB.
Nguồn: [SYS.2 platform](../sys2/platform-requirements.md), [system addendum](../sys2/lifecycle-control-addendum.md), [SYS.3](../sys3/system-architecture.md), [PowerMgr SRS](power-manager-requirements.md).
Bằng chứng thiết kế: [toàn bộ phát biểu ba vai](../proposals/lifecycle/design-discussion.md).
Contract liên service: [LC-POWER-1](lifecycle-power-contract.md). Diagrams: [boundary](diagrams/lifecycle-boundary.puml), [stop/recovery](diagrams/lifecycle-stop-recovery.puml).

| Loại nguồn | Nội dung / thẩm quyền |
|---|---|
| Ràng buộc user | Simulation only; nguồn/ignition độc lập; power loss không cleanup guarantee; mỗi business service một process; từng business xử lý event của nó |
| Engineering targets đã có | Startup local status <=10s; status query <=1s ở tải chuẩn; software stop tổng5s; stale/invalid ignition giữ last-known mode, authoritative=false |
| Proposal của phiên này | Stop không hủy; supervisor latch sống qua Lifecycle restart; admission <=1s riêng; cleanup4s+enforcement reserve1s; manifest và scope; completion dựa exit evidence |
| Chưa chứng minh | Supervisor implementation, timing/resource feasibility, byte limits, exact binding/authentication và integration với participant |

Tất cả defaults mới là learning profile chờ user review, không phải yêu cầu ISO/AUTOSAR.
Không tự coi spec hoặc diagram đã tồn tại là implementation-ready, baseline hoặc sản phẩm đã Pass.

## 2. Trách nhiệm và phạm vi

| Owner | Trách nhiệm |
|---|---|
| LifecycleMgr | Operating context; phát stop gate; admission/điều phối stop theo supervisor authority; giữ nguyên stop intent khi phục hồi |
| PowerMgr | Canonical source/ignition quality, origin receive context, hold và advisory idle eligibility; không quyết định operating mode |
| Systemd/OS supervision + adapter/fixture | Ghi nhận/query stop intent; process/cgroup observation; timer/enforcement và chặn normal restart trong scope; contract phải được triển khai thực tế |
| App/service owner | Đóng admission khi quan sát stop; cleanup hữu hạn theo nghiệp vụ; báo đúng quiescence/persistence; không nhận hold như quyền làm việc sau stop |
| HealthMgr | Tổng hợp report health/readiness; không phải nguồn manifest process hoặc điều kiện bắt buộc để stop |
| CLI/observer ngoài scope | Query stop status từ supervisor sau Lifecycle thoát; phân biệt lịch sử deadline outcome và current process observations |

Scope v1 là toàn bộ configured TCU workload group, gồm LifecycleMgr. Exclude BBB OS, SSH, supervisor và CLI observer.
Manifest pin config revision, participant identity/process instance và cgroup identity; PID đơn lẻ không đủ chống tái sử dụng.
Supervisor adapter là trách nhiệm implementation; gọi tên systemd không tự tạo durable stop latch hoặc deadline enforcement.
Exact target/unit membership, privilege boundary và dependency stop DAG là LP-002 trước integration; không tự thêm business daemon.

## 3. Các trạng thái độc lập

| Thuộc tính | Giá trị / ý nghĩa |
|---|---|
| Operating mode | INITIALIZING, ACTIVE, PARKED, STANDBY, PREPARING_STOP, STOPPED; owner là Lifecycle hoặc outside observer cho terminal observation |
| Stop gate phase | RUNNING hoặc STOPPING trong LC-POWER-1; UNKNOWN là consumer-local khi authority chưa xác định |
| Capability lifecycle | STARTING/RUNNING/STOPPING/STOPPED/FAILED; process state không chứng minh capability đã sẵn sàng |
| Capability readiness | READY/NOT_READY + reason, theo tài nguyên/dependency thực của owner |
| Capability health | UNKNOWN/OK/DEGRADED/FAULT theo owner/HealthMgr; heartbeat không chứng minh nghiệp vụ đúng |
| Stop deadline outcome | GRACEFUL/FORCED/INCOMPLETE; ghi nhận riêng khỏi current process state và durability |

RUNNING gate có nghĩa self-init xong và supervisor xác nhận chưa có stop latched trong current control epoch.
Nó không đợi PowerMgr hoặc mọi app READY, tránh vòng phụ thuộc Power↔Lifecycle.
INITIALIZING áp dụng khi chính control initialization/authority của Lifecycle chưa đồng bộ; read API vẫn báo được reason.
Sau self-init với supervisor NO_STOP xác thực: chưa từng biết ignition thì STANDBY, valid OFF thì PARKED, valid ACC/ON/START thì ACTIVE.
Ignition invalid/stale hoặc Power link mất: giữ last-known ACTIVE/PARKED nếu đã biết, `ignition_authoritative=false`; chưa biết thì STANDBY.
PowerMgr là canonical owner của ignition quality; Lifecycle chỉ diễn giải quality được Power đánh giá và mức tin cậy của context đang giữ.
Authoritative ignition yêu cầu current authenticated Power context, connected link, Power-reported FRESH và last-input VALID; INVALID nhận từ owner không xóa last-valid value/time.
Snapshot phải giữ source generation/revision, `source_snapshot_evaluated_at` và `last_valid_original_at`. Origin age không reset khi IPC/resync nhận lại metadata.
Cache được dùng tối đa tới `revalidate_by = last_valid_original_at+3000ms`; trước khi dựa tiếp vào dữ liệu qua mốc đó phải refresh/revalidate current Power context có giới hạn.
Khi `now >= revalidate_by` mà chưa có current owner context hợp lệ thay thế, cached context mất authority; đây là expiry của khả năng tin cache, không phải tự xác lập source STALE.
Power có thể coalesce notification khi nhận nhiều valid sample cùng giá trị. Lifecycle không được từ timestamp cache cũ mà tự công bố source STALE hoặc buộc Power phát mọi sample.
Refresh không xong/mất authority thì giữ known mode, `ignition_authoritative=false` với `CACHE_UNCONFIRMED`/`STALE_CONTEXT`; Power-reported quality lịch sử phải kèm evaluation time và không được trình bày như current truth.
Canonical STALE chỉ được áp dụng từ Power current snapshot; tại owner, ngưỡng vẫn age>=3000ms. Power snapshot giữ nguyên last-valid time không được gia hạn cache ceiling chỉ vì evaluation/IPC time mới hơn.
Refresh/read không chờ vô hạn hoặc tạo queue không giới hạn; exact refresh cadence, timeout và finite load budget là LP-003/004 trước affected code.
Nguồn UNKNOWN không tự đổi ignition thành OFF hoặc operating mode; nguồn LOST không phải exit evidence.
Sau Lifecycle restart, không phục hồi historical ignition thành fresh: resync Power, nếu chưa có current authority thì state/reason phản ánh thiếu dữ liệu.
Normal restart trước mọi accepted stop có thể trở lại RUNNING trong cùng control epoch sau self-init và supervisor authenticated NO_STOP; đây là phục hồi authority, không phải rearm/new run.
Một stop đã latched ưu tiên PREPARING_STOP dù ignition ON trở lại hoặc Lifecycle generation thay đổi; không hủy stop bằng event nguồn.

## 4. Semantic APIs

Tên method mô tả hành vi; class/thread/IDL/binary encoding và IPC binding để SWE.2.

| Operation | Ngữ nghĩa |
|---|---|
| GetOperatingContext / ObserveOperatingContext | Snapshot nhất quán, current generation/revision, mode, owner-reported ignition/quality + evaluation time, revalidate_by/context authority/reason và stop reference; initial/reconnect resync |
| GetStopGate / ObserveStopGate | LC-POWER-1 snapshot; không cần app/Power READY để đọc; UNKNOWN không giả thành RUNNING |
| RequestSoftwareStop | Operator được cấp quyền, immutable operation envelope, expected scope/control epoch/config; nhận outcome từ supervisor trước ACCEPTED |
| QueryStop ngoài scope | Query supervisor bằng stop/operation identity; trả acceptance facts, deadline outcome và current process observations có timestamps |
| AuthorizeNewRun ngoài scope | Chỉ operator xác thực sau confirmed old scope STOPPED; tạo control epoch và process instances mới, không phải auto-rearm từ Lifecycle restart |

Request envelope ràng buộc authenticated principal, boot/clock domain, scope, control epoch, manifest/config revision, operation ID, content và immutable `not_after`.
Lifecycle process generation không phải identity của stop intent: intent phải tiếp tục tồn tại khi coordinator instance thay đổi.
Canonical content binding, bounded result/history representation và error wire codes là LP-003.
Unknown admission chỉ được commit trước `not_after` và trong admission window <=1000ms từ valid request ingress; không gia hạn window khi retry.
Exact accepted retry của current scope/control epoch trả historical acceptance + current stop observations, kể cả deadline đã qua; không tạo side effect mới.
Payload/deadline đổi dưới cùng operation ID là conflict; request khác trong scope đang stopping chỉ tham chiếu stop hiện hữu, không tạo deadline mới.
Old control epoch không được mutation run mới; có thể query lịch sử đã giữ qua API riêng. Unknown/expired operation không được commit muộn.
Không tìm thấy record ở Lifecycle không chứng minh chưa accepted; supervisor là authority. Timeout/reply loss có thể có outcome chưa xác định, phải query/resync cùng identity.
Nếu supervisor không xác định được thì không được báo ACCEPTED, RUNNING hoặc kết luận chắc chắn không có stop.

### 4.1 Stable semantic errors và kết quả

| Kết quả / lỗi | Ý nghĩa |
|---|---|
| ACCEPTED | Supervisor đã chốt immutable intent, stop ID và deadline; không chứng minh cleanup/exit/durability |
| ALREADY_STOPPING | Scope đã có intent, trả cùng stop reference/deadline, không chấp nhận một đợt stop mới |
| AUTH_DENIED / INVALID_REQUEST | Thiếu quyền hoặc invalid schema/range/content; không được tạo mutation |
| STALE_CONTEXT / CLOCK_DOMAIN_MISMATCH | Sai boot/scope/control epoch/config hoặc không diễn giải được monotonic timestamp |
| OPERATION_CONFLICT / ADMISSION_EXPIRED | Cùng ID khác content hoặc unknown operation không còn window để commit |
| SUPERVISOR_UNAVAILABLE / OUTCOME_UNKNOWN | Không xác thực được authority/outcome; query/recovery, không blind replay hoặc giả định no effect |
| RESOURCE_EXHAUSTED | Hết declared finite capacity trước mutation; không chấp nhận một phần manifest |
| STOP_INCOMPLETE | Deadline outcome INCOMPLETE: thiếu exit confirmation/participant còn sống; không được báo STOPPED từ đó |

Lỗi platform không phải UDS NRC; không thêm diagnostic-request lifecycle/progress API hoặc durable cloud-job workflow.

## 5. Stop transaction, deadline và recovery

Supervisor linearizes một intent tại `t0` và ghi nhận đủ scope/manifest/identity/deadline trước ACCEPTED.
Stop deadline bất biến `t0+5000ms`; cleanup cutoff đề xuất `t0+4000ms`, phần còn lại dành enforcement/exit observation.
Admission <=1s là budget riêng trước t0; profile này có thể tới **6s từ request ingress tới stop deadline**.
Đây là proposed clarification của SYS-LC-007, chưa được gọi là đạt yêu cầu5s tính từ CLI request; LP-001 cần review trước baseline.
CLI/query/evidence phải hiển thị riêng `request_received_at`, admission outcome và thời điểm quan sát outcome, `accepted_at=t0`, cleanup cutoff và stop deadline.
Mốc ingress là lúc nhận local request hợp lệ; không tuyên bố bao gồm external network delay hoặc thời gian user thao tác CLI.
Reply nhận muộn không thay accepted_at; admission timeout có thể là OUTCOME_UNKNOWN dù supervisor đã accepted trước đó.
Các mốc chưa biết phải là unknown/null có reason, không bịa một thời điểm acceptance hoặc kết luận chắc chắn chưa thực hiện.
Mất reply, duplicate stop, participant thay đổi hoặc coordinator restart không được reset t0, manifest hay deadline.
Coordinator báo PREPARING_STOP/gate STOPPING; participant đóng admission khi quan sát event/snapshot, không tuyên bố atomic transition toàn hệ thống.
Hold của PowerMgr hoặc cleanup đang chạy không kéo dài stop; grant đến trước khi Power quan sát STOPPING không cấp quyền nhận việc mới.
Consumer cleanup trước, provider cần thiết giữ tới boundary theo pinned dependency plan; Lifecycle dừng theo plan sau điều phối cần thiết, không chờ từng service thêm5s.
Supervisor chặn normal start/restart trong stopped/stopping control epoch; coordinator recovery nếu có chỉ tiếp tục cùng intent và phải nằm trong deadline cũ.
Tại deadline, đóng băng outcome: GRACEFUL khi toàn bộ exit được xác nhận qua đường graceful; FORCED khi đã cần cưỡng chế và xác nhận toàn bộ exit; INCOMPLETE khi thiếu confirmation.
Current observations sau deadline có thể cập nhật; outcome/timing verdict cũ không được sửa thành Pass do exit muộn.
STOPPED chỉ được outside observer công bố khi supervisor xác nhận toàn bộ pinned scope instances đã thoát, kể cả Lifecycle; late STOPPED observation không xóa deadline miss.
Send-stop/flush ACK không phải process-exit evidence hoặc durable commit; ghi riêng điều owner thật sự xác nhận.
Không bảo đảm Lifecycle giao được final STOPPED event từ chính process đã thoát.
Latch sống qua Lifecycle crash/restart trong cùng boot khi supervisor/adapter vẫn hoạt động và state còn toàn vẹn.
Supervisor lỗi/mất state: authority UNKNOWN, chặn rearm/admission mới; không coi fail-closed policy là bằng chứng enforcement vẫn chạy.
Supervisor crash/reboot durability và kernel task chưa thoát sau signal là fault/feasibility gate; không giả PASS vì đã gửi kill.
Abrupt model power loss do harness vẫn có thể kết thúc mọi workload trước event/flush; không đi qua graceful-stop guarantee.

## 6. Software requirements

Các câu bắt buộc dưới đây là proposed engineering contract, không tự trở thành user acceptance.

| ID | Yêu cầu quan sát được | Parent | Planned verification |
|---|---|---|---|
| SWE-LCM-001 | LifecycleMgr phải là owner operating context/stop coordination riêng process; Power giữ canonical input và supervisor giữ process enforcement | SYS-LCM-001/003 | VLM-01/04 |
| SWE-LCM-002 | Local status/config error phải quan sát được <=10s theo target hiện có, không chờ cloud/Power/app READY; status query target <=1s ở reference load | SYS-LCM-001 | VLM-01/02 |
| SWE-LCM-003 | Capability lifecycle, readiness, health và operating mode phải riêng fields/reasons; RUNNING không đồng nghĩa mọi capability READY | SYS-LCM-001 | VLM-02 |
| SWE-LCM-004 | Self-control chưa init/resync phải báo INITIALIZING; sau init/no ignition báo STANDBY; valid OFF→PARKED, ACC/ON/START→ACTIVE | SYS-LCM-002 | VLM-03 |
| SWE-LCM-005 | Power-reported invalid/stale ignition, mất Power link hoặc context không revalidate được phải giữ known mode với authoritative=false và reason riêng; không tự stop, giả OFF hoặc suy canonical STALE từ cache cũ | SYS-LCM-002 | VLM-04/05/06 |
| SWE-LCM-006 | Power phải tiếp tục sở hữu canonical quality. Lifecycle dùng authenticated current owner context với source evaluation/original valid time và cache ceiling last_valid+3000ms; bounded revalidation trước khi dùng quá ceiling, nếu không xác nhận được thì authority=false/CACHE_UNCONFIRMED. IPC/duplicate/unchanged historical metadata không gia hạn ceiling và không buộc every-sample event | SYS-LCM-002 | VLM-05/06 |
| SWE-LCM-007 | Snapshot/observation phải coherent, có initial/reconnect resync và nhận biết generation/revision; drop retired-generation/non-increasing revision events không tạo effect | SYS-LCM-002/003 | VLM-06/07 |
| SWE-LCM-008 | Gate v1 phải tuân LC-POWER-1; RUNNING chỉ sau self-init và supervisor NO_STOP hiện hành, độc lập Power/app readiness. Normal restart/reconnect trước accepted stop được resync RUNNING trong cùng control epoch, không cần new run | SYS-LCM-003 | VLM-01/07/08 |
| SWE-LCM-009 | Gate disconnect/generation change/unconfirmed authority phải là UNKNOWN phía consumer tới authenticated resync; old RUNNING không được mở STOPPING | SYS-LCM-003 | VLM-07/08 |
| SWE-LCM-010 | Stop mutation phải xác thực quyền và pin immutable boot/clock/scope/control epoch/manifest/config/operation identity; old context không tác động run mới | SYS-LCM-004/008 | VLM-09/16/20 |
| SWE-LCM-011 | Chỉ báo ACCEPTED sau supervisor linearizes intent với t0/stop ID/deadline; absent Lifecycle record hoặc reply timeout không được coi là no effect | SYS-LCM-004 | VLM-09/10 |
| SWE-LCM-012 | Unknown admission phải bounded <=1s và commit trước immutable not_after; quá hạn không được commit mới. CLI/query phải phân biệt request_received_at, admission outcome/observation, accepted_at và stop deadline; unknown outcome không được giả thành no effect | SYS-LCM-004 | VLM-09/17 |
| SWE-LCM-013 | Exact accepted retry trong current epoch phải trả historical acceptance/current observations mà không reset deadline; changed content cùng ID phải conflict | SYS-LCM-004 | VLM-10/17 |
| SWE-LCM-014 | Scope đang stopping không tạo intent/deadline mới từ operation khác; old epoch replay bị từ chối và chỉ query history theo contract | SYS-LCM-004/007 | VLM-10/16/17 |
| SWE-LCM-015 | Stop đã accepted phải noncancellable; ignition ON, Power hold hoặc config change không được mở admission lại | SYS-LCM-005 | VLM-11/18 |
| SWE-LCM-016 | Tổng stop deadline phải là t0+5s; profile cleanup4s/enforcement reserve1s không cộng timeout riêng mỗi participant; admission riêng không được che bằng claim5s từ ingress | SYS-LCM-005 | VLM-09/12/13 |
| SWE-LCM-017 | Phải công bố PREPARING_STOP/STOPPING cho accepted intent và preserve stop identity/deadline qua Lifecycle generation change | SYS-LCM-003/005/007 | VLM-07/11/14 |
| SWE-LCM-018 | Participant đóng admission khi quan sát stop; không được tuyên bố gate IPC globally atomic hoặc coi late hold grant là quyền làm việc sau stop | SYS-LCM-005 | VLM-08/11 |
| SWE-LCM-019 | Cleanup phải theo pinned manifest/dependency plan, giữ provider cần thiết trong budget; không phụ thuộc HealthMgr report đầy đủ để xác định scope | SYS-LCM-005/008 | VLM-12/18 |
| SWE-LCM-020 | Supervisor phải giữ deadline/enforcement khi Lifecycle chết trong supported fault model; normal participant restart bị chặn, coordinator recovery chỉ tiếp tục intent cũ | SYS-LCM-005/007 | VLM-14 |
| SWE-LCM-021 | Deadline outcome GRACEFUL/FORCED/INCOMPLETE phải dựa supervisor exit evidence tại deadline, không dựa stop/flush ACK hoặc đã gửi kill | SYS-LCM-006 | VLM-12/13 |
| SWE-LCM-022 | Thiếu exit confirmation phải báo STOP_INCOMPLETE + unresolved participants; không công bố STOPPED từ trạng thái chưa xác định | SYS-LCM-006 | VLM-13/15 |
| SWE-LCM-023 | Outside observer chỉ công bố STOPPED khi toàn pinned scope kể cả Lifecycle đã exit; API không hứa final event từ process đã chết | SYS-LCM-006 | VLM-13/15 |
| SWE-LCM-024 | Deadline outcome/timing verdict phải immutable sau deadline; late exit chỉ cập nhật current observation, không sửa thành on-time Pass | SYS-LCM-006 | VLM-15 |
| SWE-LCM-025 | Lifecycle restart phải resync supervisor: NO_STOP hiện hành cho phép same-epoch RUNNING; accepted intent bắt buộc giữ STOPPING/stop ID/deadline và không tự rearm. Historical ignition không phục hồi thành fresh | SYS-LCM-002/007 | VLM-06/07/14 |
| SWE-LCM-026 | Supervisor unavailable/state unknown phải fail closed cho control admission/rearm, giữ API reason; không giả định timer/enforcement còn sống | SYS-LCM-007 | VLM-01/14/19 |
| SWE-LCM-027 | Control epoch mới chỉ được operator authorize sau confirmed old scope STOPPED; INCOMPLETE hoặc Lifecycle restart không đủ điều kiện new run | SYS-LCM-007 | VLM-15/16 |
| SWE-LCM-028 | Scope phải giới hạn configured TCU group và pin process instance/cgroup; exclude host OS/SSH/supervisor/outside observer, chống PID reuse | SYS-LCM-008 | VLM-16/20 |
| SWE-LCM-029 | Active manifest/config revision và stop deadline không hot-reset; thay đổi scope/apply policy phải có review và new-run/restart semantics | SYS-LCM-008 | VLM-18 |
| SWE-LCM-030 | Health/report outage chỉ ảnh hưởng report authority; workload độc lập không bị global stop/restart, stop không chờ health vô hạn | SYS-LCM-001/008 | VLM-02/18 |
| SWE-LCM-031 | Owner persistence report phải phân biệt cleanup requested/acknowledged/confirmed commit; Lifecycle không tự suy durable hoặc diagnostic result thành công | SYS-LCM-005/006 | VLM-12/15 |
| SWE-LCM-032 | Read/observe/log/history/mutation admission phải có finite limits và explicit overflow/slow-consumer semantics trước affected code; không cấp một phần manifest | SYS-LCM-008 | VLM-21 |
| SWE-LCM-033 | Power gate UNKNOWN không cấm owner ReleaseHold hợp lệ; Power still enforce identity/envelope/cache và expiry gốc, acquire/renew theo LC-POWER-1 | SYS-LCM-003 | VLM-08 |
| SWE-LCM-034 | Abrupt-loss simulation phải không chờ Lifecycle/hold/flush, không tác động board power thật và không thêm UDS request-progress/job model | SYS-LCM-007/008 | VLM-19/20 |

## 7. Planned verification scenarios

Tất cả scenario **NOT RUN**. Component fixtures có controlled clock; integration dùng process/supervisor thật trong scoped test setup.
Khi kiểm tra stop4/5s với ignition FRESH, Power tiếp tục nhận valid sample mỗi1s và Lifecycle được refresh/revalidate current context; không yêu cầu Power gửi mọi equal-value sample thành event.

| Case | Tình huống | Expected observations / evidence |
|---|---|---|
| VLM-01 | Start thiếu Power/cloud; supervisor available rồi unknown | Local status/error <=10s target; supervisor NO_STOP + self-init cho RUNNING/STANDBY; unknown supervisor INITIALIZING/UNKNOWN, không vòng phụ thuộc Power |
| VLM-02 | App RUNNING nhưng NOT_READY/DEGRADED; Health mất report; broker lỗi | Fields/reasons riêng; lỗi capability độc lập không ngăn local function hoặc tự global restart |
| VLM-03 | Sau init: no ignition, OFF, ACC, ON, START | STANDBY, PARKED, ACTIVE đúng mapping; không tự software stop từ OFF |
| VLM-04 | Đang ACTIVE/PARKED rồi input INVALID hoặc Power disconnect | Giữ known mode; authoritative=false/reason; last-valid value/time không bị đổi hoặc tạo OFF |
| VLM-05 | Power last valid t=0; invalid t=2s; query owner trước/tại/sau3s; valid recovery | Owner INVALID được áp dụng khi nhận, không gia hạn origin age; current Power xác nhận canonical STALE tại>=3s; revalidation lỗi là context unconfirmed, không giả source STALE |
| VLM-06 | Power nhận ON hợp lệ mỗi1s trong>3s, coalesce equal-value events; Lifecycle refresh context, rồi inject refresh timeout/old reply; thêm delayed reconnect/restart | Current refresh giữ ACTIVE/authority đúng mà không false-STALE hoặc every-sample events; original/new valid times được giữ; timeout qua cache ceiling giữ mode, authority=false/CACHE_UNCONFIRMED, last-reported quality kèm evaluation time |
| VLM-07 | Normal Lifecycle restart/reconnect trước stop rồi supervisor NO_STOP same epoch; đối chiếu restart during stop; thêm old generation/duplicate events | Normal path resync RUNNING không new epoch/rearm; stopping path giữ stop ID/deadline; authenticated resync/drop old effects không mở accepted stop |
| VLM-08 | Power chưa ready; gate UNKNOWN rồi RUNNING rồi STOPPING; acquire race và ReleaseHold khi outage | Không circular startup; new holds chặn khi unknown/stopping; exact retained history không new grant; owner release vẫn theo Power contract |
| VLM-09 | Stop valid với controlled supervisor admission delay tối đa1s; trì hoãn reply sau commit | ACCEPTED sau t0 commit; deadline=t0+5s, cleanup=t0+4s; request_received_at/admission outcome/observation/t0/deadline riêng; reply trễ không thay t0, end-to-end local ingress có thể6s proposal |
| VLM-10 | Drop reply sau supervisor accepted; LC không có local record; retry same ID/payload rồi khác ID | Query authority tìm cùng intent; deadline không đổi; request khác ALREADY_STOPPING; absence local record không proof no effect |
| VLM-11 | Stop khi OFF/diagnostic busy; ON trở lại; Power hold còn15s | PREPARING_STOP/STOPPING không hủy; hold không kéo dài deadline; không giả asynchronous gate đóng admission đồng thời toàn hệ thống |
| VLM-12 | Một consumer cleanup cần provider; Health treo; owner báo flush ACK | Scope lấy pinned manifest; cleanup plan bounded tổng4s/5s; ACK không tự durable; provider stop theo dependency plan |
| VLM-13 | Hung participant; cưỡng chế trước5s; có hoặc thiếu exit confirmation tại5s | FORCED chỉ khi toàn scope confirmed exit; thiếu confirmation INCOMPLETE+unresolved; gửi signal không tự Pass/STOPPED |
| VLM-14 | Kill Lifecycle t0+2s; supervisor sống; coordinator recovery được phép; normal app restart | Intent/deadline gốc vẫn enforce; normal restart bị chặn; recovered coordinator không gate RUNNING/rearm/reset5s |
| VLM-15 | At5s INCOMPLETE rồi process exit muộn; Lifecycle cũng exit; query outside observer | Deadline verdict vẫn INCOMPLETE/miss; current STOPPED observation có timestamp mới nếu toàn scope confirmed; không retro Pass hoặc hứa final event |
| VLM-16 | Old scope epoch message replay sau authorized new run; PID được dùng lại | Old operation không stop run mới; manifest match process instance/cgroup; new epoch chỉ sau old STOPPED confirmed và operator authorize |
| VLM-17 | Retry accepted sau deadline; đổi deadline dưới cùng ID; unknown operation expired | Exact current-epoch lịch sử không new effect; conflict khi content đổi; expired unknown không commit, timeout có thể outcome unknown |
| VLM-18 | Config/manifest change và Health outage giữa stop | Pin original revision/scope/deadline; không drop participant hoặc tự mở gate; apply policy/new run cần explicit action |
| VLM-19 | Supervisor crash/state lost; riêng harness abrupt model power loss | UNKNOWN/fail closed không proof enforcement; không tự new run; abrupt loss không flush/final event guarantee, host BBB không reset |
| VLM-20 | Caller thiếu role; request stop host/SSH; forged clock/scope; PID-reuse fixture; UDS0x11 | Typed rejection trước effect; chỉ pinned TCU group; không tạo physical reset hoặc generic diagnostic-progress API |
| VLM-21 | Slow observer/log; request/history capacity exhausted; queue flood | Bounded admission/coalesce/disconnect-resync theo limits được chốt LP-003/004; không unbounded allocation, không partial scope acceptance |

## 8. Traceability và gates còn mở

| Parent | Software allocation |
|---|---|
| SYS-LCM-001 | SWE-LCM-001..003,030: startup và thuộc tính độc lập |
| SYS-LCM-002 | SWE-LCM-004..007,025: mode/quality/recovery |
| SYS-LCM-003 | SWE-LCM-007..009,017,033: LC-POWER-1 |
| SYS-LCM-004 | SWE-LCM-010..014: acceptance/retry/deadline admission |
| SYS-LCM-005 | SWE-LCM-015..020,031: stop transaction và bounded cleanup |
| SYS-LCM-006 | SWE-LCM-021..024,031: completion/exit evidence |
| SYS-LCM-007 | SWE-LCM-014,017,020,025..027,034: recovery/fault boundaries |
| SYS-LCM-008 | SWE-LCM-010,019,028..030,032,034: scope/config/resources |

| Open point | Owner / resolution gate |
|---|---|
| LP-001 | User + roles: review noncancellable profile,1s admission riêng với end-to-end<=6s proposal,4+1 split, last-known policy; clarify SYS-LC-007 start marker trước baseline |
| LP-002 | Architect/Developer SWE.2: actual supervisor latch/query/timer/enforcer, scoped units/cgroups, dependency DAG, coordinator recovery và new-run authorization; demonstrate LC-crash survival. Chốt cách quan sát/enforce process con hoặc recovery instance để không báo toàn scope STOPPED chỉ vì original PID đã exit |
| LP-003 | Architect/Developer SWE.2: IPC/auth identity, canonical immutable envelope/clock encoding, replay/result/history capacity, exact fields/error codes and safe bounded retention |
| LP-004 | Platform/Developer: finite payload/observer/queue/log/history bytes, RSS/CPU/latency budgets và measurement startup/admission/stop on documented Ubuntu build |
| LP-005 | Future fault/recovery policy: supervisor crash/reboot persistence and unknown kernel-task state; supported fault model không bao gồm magically surviving all supervisor failures |
| LP-006 | Participant owners: stop-adoption contracts, synchronous diagnostic deadline/cancel/partial-result behavior và persistence meaning; không gán policy cleanup chung cho mọi business |

Power PP-002 nay có **proposed semantic contract LC-POWER-1**; authentication/binding/adoption và runtime evidence vẫn mở cùng PP-003/004, LP-002..006.
Review tài liệu/PlantUML chỉ kiểm tra cấu trúc và tính nhất quán được quan sát; không chứng minh supervisor implementation, timing hoặc bounded memory đã đạt.
