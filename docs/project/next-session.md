# Handoff — LifecycleMgr SWE.1 và shared Power contract

Cập nhật 2026-11-24, Asia/Saigon. Diagnostic và PowerMgr đã có standalone drafts; current work là LifecycleMgr. Không gọi các artifact này là runtime-verified baseline.

## Slice đang review

Đọc [trao đổi ba vai LifecycleMgr](../proposals/lifecycle/design-discussion.md) → [system addendum](../sys2/lifecycle-control-addendum.md) → [LifecycleMgr SRS](../swe1/lifecycle-manager-requirements.md) → [Lifecycle–Power contract](../swe1/lifecycle-power-contract.md) → [review](../verification/lifecycle-manager-review.md).

Proposed LCM-SIM-1: OS/scoped supervisor ngoài workload group giữ stop latch/deadline; LifecycleMgr điều phối operating context và stop, PowerMgr giữ input/quality/hold. CLI observer ngoài nhóm đọc process-exit evidence sau Lifecycle exit. Stop không hủy sau acceptance, LC restart không rearm. Power hold/idle vẫn là advisory, không thực thi sleep.

Đặc biệt review LP-001 timing: proposed admission<=1s tách khỏi stop5s từ supervisor acceptance, có thể gần6s từ request; không tuyên bố5s end-to-end. LP-002/003/004 gồm actual supervisor/enforcement capability, manifest/dependency stop plan, identity/IPC và finite budgets trước affected code. Supervisor lỗi không được coi là vẫn enforce deadline. Shared contract làm rõ Power PP-002 ở mức semantics; binding/integration chưa verified.

Next slice đề xuất ConfigMgr, sau đó HealthMgr. Giữ các LP/PP/diagnostic open points trước implementation liên quan; không tự chọn class/thread/IPC hoặc bổ sung board-power MCU.

## Đã thống nhất hướng

Reusable automotive business platform; mỗi platform business service một process riêng, application ở trên, simulated hardware/adaptation ở dưới. Không dùng proposal gom 7 process cũ. CommonAPI/AAOS/AUTOSAR Adaptive là nguồn tham khảo tư duy, không yêu cầu tương thích hoặc cài nguyên platform.

## Đọc đầu phiên

1. [Status](status.md) và [SYS.3](../sys3/system-architecture.md).
2. [Service catalog](../sys3/service-catalog.md): business owner, APIs/events, dependencies và requirement allocation.
3. [SYS.2](../sys2/README.md): behavior cần bảo toàn; [review/evidence](../verification/sys2-sys3-review.md).

## Mục tiêu SWE.1

- Tạo software requirements allocation từ SYS.2 theo business/service boundary mới, không viết lại vô ích hoặc gán tất cả system requirements cho mọi service.
- Dùng [reading index](../swe1/README.md) cho ADA, RemoteDiag, Diagnostic, MCU, PowerMgr và LifecycleMgr; xử lý deferred gates của từng slice trước code phụ thuộc.
- Phân biệt requirements cần cho platform API với app-specific workflow/transport. Đổi MQTT adapter không làm đổi RemoteDiag business.
- Giữ constraints quality/snapshot/source independence và điều kiện trước các test đã chốt.
- Chỉ chọn IPC technology/library, thread model, exact schemas/IDL và class design tại SWE.2/3 khi đủ requirement; CommonAPI/SOME-IP không mặc định thay mọi IPC.

## Git

Branch project-setup; master chưa merge. PowerMgr đã publish ở72ebe20 theo user authorization. LifecycleMgr giữ local cho tới khi user yêu cầu push; một commit chưa chia sẻ cho cả milestone, amend khi sửa. Không rewrite commit đã push, không tự merge hoặc tạo baseline.

## Còn phải đo trước implementation acceptance

Ubuntu/kernel/network namespace/SocketCAN/ISO-TP inventory, privilege fixture và tổng resource khi nhiều process. SYS.2 256MiB/CPU budget là target cần verify, không tự nới để hợp kiến trúc. Không có software/hardware tests đã chạy hoặc release baseline.
