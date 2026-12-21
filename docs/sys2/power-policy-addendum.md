# SYS.2 addendum — Power observation và idle policy

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

Document: SYS-PWR-ADD-001. Version: 0.1. Ngày: 2026-11-22, Asia/Saigon. Status: **Proposed engineering draft**, không phải user acceptance, baseline hoặc kết quả kiểm thử.

## 1. Nguồn và phạm vi thay đổi

Nguồn đã có: [SYS.1 STK-001/002/003/004/018/019/020](../sys1/stakeholder-requirements.md), [SYS-LC-001..009](platform-requirements.md), [signal quality](vehicle-data.md). User đã chọn nguồn/ignition độc lập, external input giả lập, power loss abrupt, một business service/process và yêu cầu ba agent thảo luận PowerMgr công khai.

Nhu cầu **hold có giới hạn, parking epoch và idle eligibility** do Customer mô phỏng đề xuất trong [cuộc trao đổi](../proposals/power/design-discussion.md); chưa có user acceptance cho phần mở rộng này hoặc các con số PWR-SIM-1. Addendum bổ sung system parents để truy vết, không gán ngược chúng thành nhu cầu user đã chốt.

## 2. System requirements được đề xuất

| ID | Hành vi hệ thống cần có | Nguồn / rationale | Verification intent |
|---|---|---|---|
| SYS-PWR-001 | Công bố nguồn và ignition riêng biệt. Startup hoặc mất khả năng quan sát không được suy diễn ignition OFF hay nguồn LOST. Ignition tái sử dụng hai trục quality và thời gian last-valid; sample lỗi không gia hạn freshness. Supply của profile mô phỏng là trạng thái AVAILABLE/LOST do harness chốt, disconnect làm current source UNKNOWN | STK-001/002/003, SYS-LC-008/009; refinement supply của agent | Startup/no-input/invalid/stale/disconnect và explicit LOST |
| SYS-PWR-002 | Consumer đọc và đồng bộ latest state khi connect/reconnect, nhận biết provider/source generation và revision. Age dùng monotonic của nguồn; không làm mới dữ liệu chỉ vì IPC nhận lại snapshot. Notification không bắt buộc giao mọi sample hoặc mọi trạng thái trung gian | STK-002/020, SYS-LC-006, SYS-VD-011..016 | Resync/restart/slow consumer và timestamp preservation |
| SYS-PWR-003 | Cho workload được cấp quyền trì hoãn idle có thời hạn. Một parking epoch có giới hạn wall-time chung; renew, cấp hold mới, repeated OFF hoặc gián đoạn dữ liệu không mở lại giới hạn. Hold không bảo đảm điện năng hoặc thời gian chạy vật lý | Customer/Architect/Developer đề xuất; STK-020 intent | Expiry boundary, repeated acquire/renew, epoch reset, cap |
| SYS-PWR-004 | Hold gắn owner đã xác thực, owner instance và provider generation; không kế thừa sau restart. Retry cùng operation không tạo thêm tác dụng trong contract; mutation quá hạn, sai identity hoặc hết tài nguyên bị từ chối rõ ràng. Khởi động chỉ nhận OFF không tự cấp ngân sách mới | Agent proposal để tránh leaked/stale holds và replay | Owner isolation, reply loss, retry late, provider restart |
| SYS-PWR-005 | Công bố idle eligibility tại snapshot revision khi nguồn AVAILABLE, adapter connected, ignition OFF/FRESH/last-input VALID, stop gate RUNNING đã biết và không có hold hiệu lực. UNKNOWN/INVALID/STALE chặn eligibility. Đây là kết quả chính sách quan sát được, không tự đổi operating mode, dừng workload hoặc thực thi sleep | Customer/Architect proposal; giữ SYS-LC-004/005 | Decision matrix, OFF vs PARKED vs idle, quality transitions |
| SYS-PWR-006 | Software stop vẫn chịu tổng deadline 5 giây theo SYS-LC-007 và không đợi hold hết hạn. Sau khi quan sát STOPPING, không cấp hoặc renew hold. Power loss mô phỏng vẫn abrupt, không chờ thông báo LOST hoặc flush; không tác động nguồn/suspend/reboot BBB thật | STK-003, SYS-LC-007..009; gate refinement | Stop/acquire race; held workload + abrupt model loss |
| SYS-PWR-007 | CLI giải thích source/ignition quality, generation, epoch budget, hold owner/deadline và lý do eligibility hoặc API error. Tài nguyên và mutation retry có giới hạn; profile/config revision quan sát được, log không lộ token. Thay config không âm thầm gia hạn quyền đang tồn tại | STK-018/019/020; agent proposal | Status/error inspection, overload, restart-required config |
| SYS-PWR-008 | Profile hiện tại chỉ mô phỏng quan sát và quyền trì hoãn. Trước khi dùng eligibility để thực thi sleep/wake phải review lại admission/commit race, restart recovery, workload completion và khả năng phần cứng. Chưa phân bổ board-power API cho MCU diagnostic hiện tại | Agent scope/architecture constraint, STK-001/003 | Review scope, no real board action; tracked gates |

Detailed allocation: [PowerMgr SWE.1](../swe1/power-manager-requirements.md), [SWE.2](../swe2/core-services-architecture.md), [SWE.3/ICD](../swe3/core-services-interface-contract.md). `9d6f645` có controlled state/native hold/Observe evidence tại [verification](../verification/core-services-verification.md); chưa full wall-clock/abrupt-loss/Lifecycle/UbuntuBBB campaign. Không dùng structural hoặc unit fake thay acceptance runtime cần thiết.

## 3. Impact lên kiến trúc hiện có

- Giữ PowerMgr canonical ignition/source và LifecycleMgr authoritative operating context/software stop. Đề xuất mở rộng PowerMgr thêm hold registry + idle policy, trong **cùng power-service process**.
- `PARKED` không đồng nghĩa đã ngủ, mất nguồn, hoặc idle eligible. Điều kiện quality chặt hơn để cho phép idle không thay quy tắc last-known operating mode trong SYS-LC-005.
- Đề xuất thêm stop-gate observation từ LifecycleMgr; mất gate chỉ chặn quyền hold/eligibility, không chặn Power API đọc nguồn và không làm LifecycleMgr chờ vòng phụ thuộc.
- Chưa yêu cầu ADA, Diagnostic, telemetry hoặc NTRIP tích hợp hold ngay. Cần review nghiệp vụ từng client trước khi thay SRS của chúng; client fixture có thể kiểm chứng PowerMgr độc lập.
- Không thêm một MCU điều khiển nguồn, daemon driver mới hoặc transport IPC mặc định. Binding, quyền caller và exact field contract là gate SWE.2.

[SYS.3 catalog](../sys3/service-catalog.md) đã phản ánh hold/idle implementation cùng power-service và fixture-vs-real gate boundary; numeric profile vẫn engineering proposal, không tự accepted từ code. [Boundary diagram](../swe1/diagrams/power-boundary.puml) minh họa target ownership; real Lifecycle integration chưa có.
