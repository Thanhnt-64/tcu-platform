# SWE.2 — Software architectural design

Trạng thái: bắt đầu ConfigMgr qua Q&A với user, 2026-12-05, Asia/Saigon. Chưa architecture baseline, implementation hoặc product verification.

## Current increment

User request tiếp theo đã mở [Power / Connectivity / VehicleData implementation architecture](core-services-architecture.md), gồm ownership/API/execution, finite profiles, fixture/Linux boundary và hai PlantUML sources. [Verification](../verification/core-services-verification.md) ghi evidence hiện hành; ConfigMgr phần dưới vẫn là declaration-only scope đã chọn.

User chọn ConfigMgr là service đầu tiên để thiết kế SWE.2 và muốn học business qua trao đổi. Đầu vào là [SWE.1 ConfigMgr](../swe1/configuration-manager-requirements.md), [CONFIG-OWNER-1](../swe1/configuration-owner-contract.md), [fixture catalog](../swe1/configuration-reference-catalog.md) và [ADR-002 IPC reuse](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md).

- [ConfigMgr architecture working draft](configuration-manager-architecture.md): sáu component, API inventory (§4), ba technical drafts (§5), allocation36requirements (§6), startup/stop (§7), deployment/CFG-I1 proposal và acceptance criteria (§8).
- [ConfigMgr SWE.2 Q&A record](../proposals/configuration/swe2-discussion.md): tình huống, đề xuất, phản biện, câu trả lời và trạng thái từng kết luận.

## Cách làm

Mỗi vòng bắt đầu từ một business scenario, đối chiếu SWE.1, xem architectural consequences rồi ghi decision/rationale/impact. User làm stakeholder, reviewer và cùng học vai architect; assistant giải thích lựa chọn, phản biện và cập nhật artifacts. Các câu hỏi đã đủ câu trả lời trong spec được giải thích lại trước, không bắt user tự tìm trong toàn bộ tài liệu.

SWE.2 xác định components/responsibilities, interfaces/data ownership, dynamic behavior, dependency/deployment, concurrency/resource constraints và kiến trúc xử lý lỗi. Business clarification làm thay đổi yêu cầu phải cập nhật SWE.1/parents và trace tương ứng; không giấu requirement mới trong design.

SWE.3 tiếp tục thiết kế detailed units, algorithms, class/method và implementation-level lifetime. Threading hoặc ownership ảnh hưởng toàn component vẫn cần giải quyết ở SWE.2; không dồn mọi concurrency concern sang SWE.3.

Cập nhật theo user ngày 2026-12-06: assistant liệt kê API từ SWE.1; concurrency, subscription và timeout/shutdown được ghi phương án draft trước, refine theo increment khi implement. Chưa cần chốt mọi mutex/class detail hoặc yêu cầu user tự chọn; giữ rõ phần đã thống nhất, proposal, dependency và evidence. Vòng hiện tại đã có API inventory, chưa implementation hoặc SWE.2 baseline.

Ngày 2026-12-07 user đồng ý giữ startup/stop làm working draft để triển khai và sửa theo kết quả thực tế. Assistant bổ sung deployment/CFG-I1 proposal; sau review phạm vi sẽ vào SWE.3 cho package đầu rồi implement increment, không đợi mọi app hoặc chi tiết toàn platform hoàn tất. Numerical profiles/auth/storage/dispatch vẫn cần resolution/evidence theo affected work; tài liệu không tự đóng các gate ấy.

Checkpoint mới: user yêu cầu define toàn bộ khung ConfigMgr trước, business mỗi function để sau, rồi bổ sung/push spec SWE.3 đầy đủ. [SWE.3](../swe3/README.md) hiện có function/data/state contracts, units/ownership/flows, C++17 declaration skeleton và review/traceability. Component/startup/stop/deployment sources đã được lưu sau chat review direction; logical architecture giữ nguyên, root provider thêm trusted server context theo binding refinement. Chưa executable, code business hoặc framework integration.

## Planned outputs và review criteria

Architecture có static/dynamic/deployment views bằng PlantUML, component/interface contracts và requirement allocation có rationale. Relevant CP/IPC decisions có owner/disposition, failure/timing/resource risks và planned integration evidence. Các alternatives được cân nhắc theo requirement, không chọn framework/database chỉ vì quen dùng.

Verification strategy/cases được chuẩn bị trong lúc thiết kế, thực thi khi có test object; exact SWE.5/SYS.4 classification phụ thuộc SoftwareItem/system-element allocation. Xem [ASPICE mapping](../project/aspice-mapping.md) và TASK-024 trong [backlog](../project/backlog.md).

User xác nhận từng business/architecture decision theo phạm vi trao đổi; việc mở SWE.2 không tự accept toàn bộ SWE.1 Proposed profile. App work vẫn để sau, IPC dùng SocketDesignService đã chọn; chưa có code hoặc source integration trong kickoff này.
