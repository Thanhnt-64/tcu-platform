# LifecycleMgr — Developer role review

Ngày: 2026-11-24, Asia/Saigon. Scope: LCM-SIM-1 engineering draft và LC-POWER-1 semantic contract. Reviewer là Developer agent khác vai author trong phiên ba vai; không phải user acceptance hoặc independent automotive assessment.

Inputs: [LifecycleMgr SRS](../swe1/lifecycle-manager-requirements.md), [LC-POWER-1](../swe1/lifecycle-power-contract.md), [system parents](../sys2/lifecycle-control-addendum.md), [PowerMgr SRS](../swe1/power-manager-requirements.md), [boundary](../swe1/diagrams/lifecycle-boundary.puml), [stop/recovery](../swe1/diagrams/lifecycle-stop-recovery.puml).

## Assessment

Đã đọc và đối chiếu tài liệu. Boundary Power input/quality, Lifecycle operating context và outside supervisor process enforcement nhất quán. Stop intent sống qua Lifecycle restart trong supported same-boot supervisor-survival model; không có lời hứa supervisor failure vẫn enforce được. Gate IPC không được gọi globally atomic. STOPPED cần confirmed exit; late observation không sửa deadline verdict. Scope loại host OS/SSH/supervisor/observer, không phát sinh physical power action.

Disposition sau author revision: LCM-REV-001/002 đã được làm rõ ở mức document review; runtime behavior vẫn **NOT VERIFIED**. Phù hợp để user review proposed profile; các gates LP-001..006 vẫn mở đúng phạm vi, tài liệu chưa implementation-ready hoặc baseline. Toàn bộ product, fault injection, timing/resource và BBB tests **NOT RUN**.

## Findings ghi nhận tại review đầu

Giữ nguyên finding, severity và requested change bên dưới để truy vết. Trạng thái trong bảng là lịch sử của lượt review đầu; current disposition được ghi riêng sau bảng.

| ID | Severity / state | Finding và thay đổi cần có | Evidence / planned check |
|---|---|---|---|
| LCM-REV-001 | High — author clarification requested | Lifecycle SRS §3/SWE-LCM-006 và LC-POWER-1 §5 tính age theo origin last-valid reception, nhưng chưa giải quyết việc Power Observe là bounded latest-state và không bắt buộc notify mỗi sample cùng giá trị. Power vẫn nhận ON hợp lệ mỗi giây có thể không phát event mới, trong khi Lifecycle giữ timestamp snapshot đầu rồi tự báo stale ở giây3. Phải giữ Power là canonical quality owner và định nghĩa freshness của bản Power context mà Lifecycle sử dụng: refresh/revalidate current context có giới hạn trước khi coi cached metadata là nguồn hiện hành; nếu không xác thực được thì authority=false với context/revalidation reason, không khẳng định producer đã ngừng nhận valid sample chỉ từ cache cũ. Có thể chọn semantic refresh/revalidation contract phù hợp; không âm thầm bắt Power gửi mọi sample hoặc tạo một ignition-quality owner thứ hai. | Power SWE-PWR-004/008, signal latest-state semantics; Lifecycle SWE-LCM-005..007, VLM-05/06; LC-POWER-1 §5. Thêm case Power nhận valid equal-value mỗi1s trong >3s nhưng coalesce event: Lifecycle không false-STALE vì timestamp cache. Case refresh lỗi phải phân biệt context authority missing với canonical source quality. Các case NOT RUN. |
| LCM-REV-002 | Medium — author clarification requested | LC-POWER-1 §3 ghi RUNNING chỉ trở lại trong authorized control epoch mới sau old scope STOPPED, nhưng câu này chưa giới hạn cho trường hợp stop đã latched. Nếu Lifecycle crash/reconnect bình thường khi cùng epoch chưa từng accepted stop, authenticated NO_STOP resync phải cho phép gate RUNNING trở lại trong epoch hiện có. Nếu không, contract mâu thuẫn startup/recovery rule và có thể giữ Power gate UNKNOWN vĩnh viễn dù không có stop. Làm rõ hai nhánh: normal UNKNOWN→resynced NO_STOP→RUNNING trong same epoch; nếu intent STOPPING đã latched thì chỉ authorized new run sau confirmed old exit mới RUNNING lại. | Lifecycle SWE-LCM-008/009/025/027, LC-POWER-1 §3 và §7, VLM-01/07/08/14/16. Thêm normal coordinator restart before any stop, same-epoch resync thành RUNNING, đối chiếu với restart during accepted stop phải STOPPING và giữ deadline. NOT RUN. |
| LCM-REV-003 | Gate retained — không phải author contradiction | Count/finite-resource intent chưa thay thế actual finite payload/history/observer/log byte budgets, supervisor latch/timer/enforcer, manifest/DAG, authentication và content-binding design. LP-002/003/004/006 đã giữ các vấn đề này trước affected code. Không thể gọi memory/timing bounded đã được chứng minh chỉ vì có requirement hữu hạn. | SWE-LCM-019/028/032/034 và LP-002..006. Review hiện chỉ xác nhận gate được ghi nhận; chưa chọn hoặc đo budgets. |
| LCM-REV-004 | Confirmed design constraint — giữ trong tests | Admission <=1s cộng stop5s từ t0 có thể thành6s từ ingress; được ghi là proposed clarification, chưa âm thầm đạt SYS-LC-007 theo marker cũ. Acceptance/reply loss không chứng minh no effect; query supervisor mới xác định intent. Old-epoch request không mutation run mới; retained history chỉ dùng như history qua query, không tạo stop mới. | SRS §4/§5, SWE-LCM-010..016, VLM-09/10/16/17, LP-001. Deadline acceptance/timing, operation-history retention/binding và old-run query cases còn NOT RUN. |

Review notes không tự sửa requirements. Các disposition dưới đây dựa trên việc đọc lại actual SRS/contract đã sửa, không phải đánh dấu runtime verified từ wording.

## Author revision và current disposition

Second reading: 2026-11-24, sau khi Architect sửa Lifecycle SRS và LC-POWER-1. Không thực thi daemon, IPC, fault injection hoặc measurement.

| Finding | Current document-review disposition | Actual revision đã đối chiếu | Evidence/gate còn thiếu |
|---|---|---|---|
| LCM-REV-001 | Clarified ở mức tài liệu | SRS §3/SWE-LCM-005/006 và LC-POWER-1 §5 giữ Power là canonical quality owner. Context có source evaluation time, original valid reception và conservative cache ceiling last_valid+3000ms. Lifecycle cần bounded refresh/revalidation để dùng context qua ceiling; refresh chưa xác nhận thì authority=false/CACHE_UNCONFIRMED, không tự gán canonical source STALE hoặc buộc every-sample event. Metadata cũ/evaluation/IPC time mới không gia hạn ceiling. VLM-05/06 bổ sung owner-assessed STALE, coalesced constant valid input, refresh timeout/old reply. | Exact cadence, timeout, load/queue bound và shared binding còn LP-003/004; source/refresh/restart runtime cases NOT RUN. Không chứng minh refresh luôn kịp hoặc authority không có gap. |
| LCM-REV-002 | Clarified ở mức tài liệu | SRS §3/SWE-LCM-008/025 và LC-POWER-1 §3/§7 tách normal same-epoch recovery khi supervisor xác nhận NO_STOP với restart trong accepted stop. Nhánh đầu có thể RUNNING sau self-init/authenticated resync mà không rearm; nhánh sau giữ STOPPING/stop identity/deadline, chỉ authorized new-run sau confirmed old exit mới RUNNING lại. VLM-07 ghi đối chiếu hai nhánh. | Supervisor lifecycle/authority recovery, generation ordering và restart inhibition còn LP-002/003/005; runtime normal-restart/accepted-stop cases NOT RUN. |
| LCM-REV-003 | Open implementation gates retained | Author không đóng actual finite budgets, supervisor latch/timer/enforcer, manifest/DAG, auth/content binding hoặc participant adoption bằng document review. LP-002/003/004/006 vẫn được ghi rõ trước affected code. | Chọn implementation/budgets, kiểm chứng trên Ubuntu inventory và thực hiện planned tests. Chưa measurement. |
| LCM-REV-004 | Confirmed design constraint retained | Start-marker clarification vẫn explicit: admission riêng có thể thành6s ingress→deadline; LP-001 chờ review. Timeout/no local record không suy no effect; old epoch không mutation run mới và lịch sử là observation/query. | User review profile/start marker, retry/history/binding và timing scenarios vẫn chưa có product evidence. |

Không phát hiện thêm contradiction bắt buộc sửa trong phạm vi author changes vừa đọc lại. Việc này chỉ xác nhận các yêu cầu liên quan đã được diễn đạt nhất quán; không xác nhận implementation hoặc automation đã đạt.

## Các boundary được giữ qua review

- Gate UNKNOWN/STOPPING chặn new hold acquire/renew; owner release theo Power identity/envelope/cache vẫn được xét, và rejected release không kéo dài hold.
- Exact retained Power acquire retry có thể trả historical grant trong STOPPING/UNKNOWN, tách current token validity; không làm new grant hoặc kéo dài stop.
- Source UNKNOWN không phải ignition OFF; source LOST không phải process exit evidence. Lifecycle không điều khiển driver hoặc sleep từ idle eligibility.
- Normal app start/restart bị chặn sau accepted intent; coordinator recovery, nếu được cho phép, chỉ tiếp tục same stop/deadline. Không thêm5s sau restart.
- Cleanup request/ACK không tự chứng minh durability hoặc exit. Deadline INCOMPLETE giữ nguyên dù exit đến muộn; current STOPPED observation có thể cập nhật riêng.
- Supervisor sống ngoài stopped scope; observer query sau Lifecycle exit không phụ thuộc final event từ process đã chết. Supervisor failure không được che bằng claim fail-closed=enforcement survived.
- Semantic PP-002 được proposed specification; PP-003/004 và LP implementation/adoption gates chưa đóng. Không thêm diagnostic-request lifecycle/progress API hoặc durable cloud-job business.

## Review evidence boundary

Performed: đọc các input documents và PlantUML sources, đối chiếu business ownership, time/acceptance markers, source freshness, generation/recovery, scope isolation và status evidence.

Không chạy structural checker, PlantUML engine, implementation, IPC harness, process fault injection, benchmark hoặc hành động BBB trong lượt review này. Root ghi evidence công cụ sau khi tích hợp author revision. Mọi planned product scenario **NOT RUN**.

## Root — structural evidence và integration question

Ngày2026-11-24: `python3 tools/check_specs.py` PASS với282 local Markdown links,379 unique SYS/SWE requirement IDs và19 PlantUML envelopes toàn repo. Checker chỉ kiểm tra cấu trúc/link/ID; không kiểm tra runtime hoặc automotive correctness.

PlantUML1.2025.2 `-checkonly` trên hai source Lifecycle mới: exit0. Có Fontconfig warning về cache directory, không có syntax error. `git diff --cached --check` kiểm tra whitespace cả các file mới trước commit. Không chạy product tests, fault injection, benchmark hoặc thao tác BBB.

Root bổ sung câu hỏi integration vào LP-002: nếu cho phép coordinator recovery hoặc có process con, cần accounting/enforcement cho những instance đó; original PID đã exit chưa đủ chứng minh cả scoped group đã dừng. Đây là gate cần chốt cùng supervisor/manifest trước code, không phải finding được đánh dấu runtime verified.
