# Handoff — ConfigMgr SWE.1 và owner activation contract

Cập nhật 2026-11-24, Asia/Saigon. Diagnostic, PowerMgr và LifecycleMgr đã có published drafts; current work là ConfigMgr. Không gọi các artifact này là runtime-verified baseline.

## Slice đang review

Đọc [trao đổi ba vai ConfigMgr](../proposals/configuration/design-discussion.md) → [system addendum](../sys2/configuration-control-addendum.md) → [ConfigMgr SRS](../swe1/configuration-manager-requirements.md) → [owner contract](../swe1/configuration-owner-contract.md) → [fixture catalog](../swe1/configuration-reference-catalog.md) → [review](../verification/configuration-manager-review.md).

Proposed CFG-SIM-1: trusted deployment catalog, one atomic config+operation receipt commit, authoritative desired=persisted; owner actual activation riêng. Per-owner target revision không đổi bởi owner khác; Config restart đổi manager instance nhưng giữ durable store identity/revisions và làm current owner confidence UNKNOWN tới resync. Whole-owner snapshot có pending restart thì HOT patch kế tiếp không được bỏ qua restart bằng cách chỉ so desired trước đó.

CP gates trước code: storage atomicity/durability/provisioning/compaction, identity/envelope/reconcile/fencing, resource measurement và actual owner adoption. not_after là admission ceiling; commit đã admit có thể vượt caller timeout, cần query outcome, không suy rollback. Fresh first initialization mới R0; missing/corrupt initialized store không tự defaults reset. Factory reset/migration unsupported trong v1.

Giữ Lifecycle LP-001 timing review: admission<=1s riêng +stop5s từ supervisor acceptance có thể gần6s từ request; chưa claim5s end-to-end. LP-002/003/004 supervisor/manifest/IPC/resources còn mở. Shared contract làm rõ Power PP-002 về semantics, không runtime verified. Config không reset Power budgets hoặc Lifecycle active stop/deadline.

Next slice đề xuất HealthMgr. Giữ CP/LP/PP/diagnostic open points trước implementation liên quan; không tự chọn class/thread/IPC hoặc bổ sung board-power MCU.

## Đã thống nhất hướng

Reusable automotive business platform; mỗi platform business service một process riêng, application ở trên, simulated hardware/adaptation ở dưới. Không dùng proposal gom 7 process cũ. CommonAPI/AAOS/AUTOSAR Adaptive là nguồn tham khảo tư duy, không yêu cầu tương thích hoặc cài nguyên platform.

## Đọc đầu phiên

1. [Status](status.md) và [SYS.3](../sys3/system-architecture.md).
2. [Service catalog](../sys3/service-catalog.md): business owner, APIs/events, dependencies và requirement allocation.
3. [SYS.2](../sys2/README.md): behavior cần bảo toàn; [review/evidence](../verification/sys2-sys3-review.md).

## Mục tiêu SWE.1

- Tạo software requirements allocation từ SYS.2 theo business/service boundary mới, không viết lại vô ích hoặc gán tất cả system requirements cho mọi service.
- Dùng [reading index](../swe1/README.md) cho ADA, RemoteDiag, Diagnostic, MCU, PowerMgr, LifecycleMgr và ConfigMgr; xử lý deferred gates của từng slice trước code phụ thuộc.
- Phân biệt requirements cần cho platform API với app-specific workflow/transport. Đổi MQTT adapter không làm đổi RemoteDiag business.
- Giữ constraints quality/snapshot/source independence và điều kiện trước các test đã chốt.
- Chỉ chọn IPC technology/library, thread model, exact schemas/IDL và class design tại SWE.2/3 khi đủ requirement; CommonAPI/SOME-IP không mặc định thay mọi IPC.

## Git

Branch project-setup; master chưa merge. PowerMgr đã publish ở72ebe20, LifecycleMgr ởaa4f5a9 theo user authorization. User đã yêu cầu publish ConfigMgr ngày2026-11-24; một commit mới cho cả milestone và final review. Không rewrite commit đã push, không tự merge hoặc tạo baseline.

## Còn phải đo trước implementation acceptance

Ubuntu/kernel/network namespace/SocketCAN/ISO-TP inventory, privilege fixture và tổng resource khi nhiều process. SYS.2 256MiB/CPU budget là target cần verify, không tự nới để hợp kiến trúc. Không có software/hardware tests đã chạy hoặc release baseline.
