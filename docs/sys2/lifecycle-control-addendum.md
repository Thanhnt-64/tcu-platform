# SYS.2 addendum — Lifecycle và bounded software stop

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

Document: SYS-LCM-ADD-001. Version: 0.1. Ngày: 2026-11-24, Asia/Saigon. Status: **Proposed engineering clarification**, chưa user baseline, chưa có product tests.

## 1. Nguồn và authority

Inputs: [SYS.1 STK-003/004/018/019/020](../sys1/stakeholder-requirements.md), [SYS-LC-001..009 và SYS-OPS](platform-requirements.md), [Power policy](power-policy-addendum.md), [thảo luận ba vai](../proposals/lifecycle/design-discussion.md). Các constraint mô phỏng, nguồn/ignition độc lập và service/process đến từ user. Các target 10s/5s đã có trong engineering draft; chúng chưa được đo trên BBB.

Stop intent bên ngoài workload group, non-cancellable stop, control epoch, admission 1s và chia cleanup4s/enforcement1s là **agent proposal**. Không gán ngược thành user agreement hoặc tuyên bố systemd sẵn có toàn bộ các bảo đảm này.

## 2. Clarification timing cần review trước baseline

Profile đề xuất LCM-SIM-1 chọn `t0` là thời điểm supervisor commit stop intent. `deadline=t0+5000ms`, `cleanup_until=t0+4000ms`. Request admission riêng tối đa1000ms, cùng immutable `not_after`.

Vì vậy một request được admission sát giới hạn có thể mất **tới khoảng6s từ lúc admission bắt đầu tới stop deadline**, chưa tính vận chuyển trước admission. Đây là proposed clarification cho start marker còn chưa rõ của SYS-LC-007; **không chứng minh target5s end-to-end từ CLI đã đạt hoặc tự thay target cũ thành6s**. LP-001 yêu cầu review mốc đo trước baseline/acceptance. Retry không khởi động lại bất kỳ đồng hồ nào.

Tại deadline phải có outcome và bằng chứng exit hiện có. `STOP_INCOMPLETE`/thiếu bằng chứng không được coi là đạt target stop. Gửi lệnh kill không chứng minh đã thoát; general-purpose Linux không mặc nhiên cung cấp hard real-time exit guarantee.

## 3. Refined system requirements được đề xuất

| ID | Yêu cầu quan sát được | Parent / rationale | Verification intent |
|---|---|---|---|
| SYS-LCM-001 | Local control/status phải phản hồi startup/config/dependency status trong startup target10s, không đợi Power/cloud hay mọi capability READY. Process lifecycle, capability readiness và health là các thuộc tính riêng; thiếu một dependency không dừng chức năng độc lập | SYS-LC-001..003, SYS-OPS-001 | Startup thiếu Power/cloud/Health, self-config error |
| SYS-LCM-002 | Operating context có INITIALIZING/ACTIVE/PARKED/STANDBY/PREPARING_STOP/STOPPED. OFF hợp lệ→PARKED; ACC/ON/START→ACTIVE; sau self-init/control sync mà chưa biết ignition→STANDBY. Invalid/stale/disconnected giữ last-known mode với authority=false; không biến OFF thành stop. Không restore cached ignition thành fresh sau restart | SYS-LC-004..006/008/009 | Quality/mode matrix, provider restart và origin age |
| SYS-LCM-003 | Contract stop gate versioned cho consumer phân biệt RUNNING/STOPPING với UNKNOWN cục bộ khi mất authority. RUNNING không đòi Power/app READY; authenticated resync chọn generation hiện hành, old-generation/revision không mở lại gate. Mất control authority không được suy ra RUNNING | SYS-LC-006, SYS-PWR-005/006, Power PP-002 | Reconnect, delayed events, generation replacement |
| SYS-LCM-004 | Trước ACCEPTED, supervisor ngoài nhóm workload phải chốt một stop intent gồm scope/control epoch, operation identity, manifest, accepted_at/deadline. Request dùng immutable envelope/deadline, reply loss query/retry cùng operation; duplicate hoặc request khác trong cùng stop không gia hạn deadline | SYS-LC-007, agent refinement | Lost reply, delayed admission, old control epoch |
| SYS-LCM-005 | Accepted stop không hủy bởi ignition ON hoặc hold. Từ t0, mọi prepare/drain/enforce nằm trong tổng target5s với proposed cleanup4s/reserve1s, không cộng per-service timeout. Admission ở owner đóng khi quan sát stop; không cam kết event chuyển mọi process đồng thời. Không đợi broker, hold hoặc HealthMgr vô hạn | SYS-LC-007, SYS-PWR-006, timing clarification ở §2 | Stop with hung owner, delayed gate/hold grant, bounded phases |
| SYS-LCM-006 | Observer ngoài scope chỉ báo STOPPED khi supervisor xác nhận tất cả process instances trong manifest đã thoát. Outcome GRACEFUL/FORCED/INCOMPLETE, enforcement action, owner cleanup/durability và process observation phải phân biệt. Late exit không sửa deadline result thành Pass, không hứa final event từ process đã chết | SYS-LC-001/007, STK-003/019 | Missing exit evidence, LM exit, late completion |
| SYS-LCM-007 | Stop intent/deadline phải tồn tại qua Lifecycle restart trong cùng boot khi supervisor còn nguyên state. Restart không tự rearm hoặc mở control epoch mới. Chỉ operator được bắt đầu run mới sau confirmed old scope exit; supervisor mất state phải fail closed/UNKNOWN, không tự tạo deadline mới. Không hứa enforcer vẫn sống khi chính supervisor lỗi | SYS-LC-007/008, SYS-OPS-012, agent refinement | LM crash at2s, supervisor unavailable, explicit rearm |
| SYS-LCM-008 | Scope/manifest có version và process identity, loại OS/SSH/supervisor/observer; không suy từ PID hoặc Health reports thành membership. Local stop/test control được phân quyền, resource/queue/log/metadata hữu hạn; config không hot-reset active stop. Abrupt model power loss độc lập và không thực hiện board reset/suspend/power cut | SYS-LC-008/009, SYS-OPS-006/009..013 | Scope isolation/authentication, overload/config, model loss |

Allocation: [LifecycleMgr SRS](../swe1/lifecycle-manager-requirements.md), [Lifecycle–Power semantic contract](../swe1/lifecycle-power-contract.md). Mọi planned scenario NOT RUN.

## 4. Impact và giới hạn

- Một `lifecycle-service` process; supervisor/OS facility và test fixture không tự thành business service mới. Cần SWE.2 capability evidence cho latch, scoped termination, restart inhibition và observer sau stop.
- Giữ PowerMgr canonical input/quality/holds; LifecycleMgr không điều khiển driver, cấp điện dự phòng hoặc tự thực thi sleep từ idle eligibility.
- Không thêm lifecycle/progress API cho UDS tester request. Diagnostic synchronous request/partial/cancel vẫn theo owner SRS; participant stop adoption cần review riêng.
- Không tái đưa durable cloud jobs từ allocation cũ vào diagnostic slice. [DP-013](../proposals/diagnostic/open-points.md) vẫn là global reconciliation gate.
- Shared contract làm rõ Power PP-002 ở mức semantic proposal. Binding/authentication/finite budgets/integration evidence vẫn mở; không dùng doc review thay runtime verification.
