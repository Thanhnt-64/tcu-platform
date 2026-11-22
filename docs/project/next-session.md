# Handoff — PowerMgr SWE.1 và bước kế tiếp

Cập nhật 2026-11-22, Asia/Saigon. Diagnostic slices đã có standalone SRS; current work là PowerMgr, không còn là phiên bắt đầu SWE.1.

## Slice đang review

Đọc [trao đổi ba vai PowerMgr](../proposals/power/design-discussion.md) → [system addendum](../sys2/power-policy-addendum.md) → [PowerMgr SRS](../swe1/power-manager-requirements.md) → [review](../verification/power-manager-review.md).

Hold/epoch/idle là agent proposal chờ user review, đặc biệt TTL15s, cap60s và restart khi OFF có budget0. Chỉ quan sát eligibility; không dừng service hoặc sleep thật. LifecycleMgr vẫn sở hữu operating mode và tổng software-stop deadline5s.

Next action: review PP-001..005 trong PowerMgr SRS; tiếp tục LifecycleMgr SWE.1 để làm rõ stop-gate/reconnect contract PP-002, rồi SWE.2 theo slice đã đủ gate. Chưa cần chọn class/thread/IPC hoặc bổ sung board-power MCU.

## Đã thống nhất hướng

Reusable automotive business platform; mỗi platform business service một process riêng, application ở trên, simulated hardware/adaptation ở dưới. Không dùng proposal gom 7 process cũ. CommonAPI/AAOS/AUTOSAR Adaptive là nguồn tham khảo tư duy, không yêu cầu tương thích hoặc cài nguyên platform.

## Đọc đầu phiên

1. [Status](status.md) và [SYS.3](../sys3/system-architecture.md).
2. [Service catalog](../sys3/service-catalog.md): business owner, APIs/events, dependencies và requirement allocation.
3. [SYS.2](../sys2/README.md): behavior cần bảo toàn; [review/evidence](../verification/sys2-sys3-review.md).

## Mục tiêu SWE.1

- Tạo software requirements allocation từ SYS.2 theo business/service boundary mới, không viết lại vô ích hoặc gán tất cả system requirements cho mọi service.
- Dùng [reading index](../swe1/README.md) cho ADA, RemoteDiag, Diagnostic, MCU và PowerMgr; xử lý deferred gates của từng slice trước code phụ thuộc.
- Phân biệt requirements cần cho platform API với app-specific workflow/transport. Đổi MQTT adapter không làm đổi RemoteDiag business.
- Giữ constraints quality/snapshot/source independence và điều kiện trước các test đã chốt.
- Chỉ chọn IPC technology/library, thread model, exact schemas/IDL và class design tại SWE.2/3 khi đủ requirement; CommonAPI/SOME-IP không mặc định thay mọi IPC.

## Git

Branch project-setup; master chưa merge. User cho phép publish PowerMgr draft ngày 2026-11-22. Tập hợp spec và cập nhật handoff của đợt này vào một commit mới; không rewrite các commit đã push. Mỗi đợt push một commit mới, không tự merge hoặc tạo baseline.

## Còn phải đo trước implementation acceptance

Ubuntu/kernel/network namespace/SocketCAN/ISO-TP inventory, privilege fixture và tổng resource khi nhiều process. SYS.2 256MiB/CPU budget là target cần verify, không tự nới để hợp kiến trúc. Không có software/hardware tests đã chạy hoặc release baseline.
