# Handoff — phiên tiếp theo SWE.1

## Đã thống nhất hướng

Reusable automotive business platform; mỗi platform business service một process riêng, application ở trên, simulated hardware/adaptation ở dưới. Không dùng proposal gom 7 process cũ. CommonAPI/AAOS/AUTOSAR Adaptive là nguồn tham khảo tư duy, không yêu cầu tương thích hoặc cài nguyên platform.

## Đọc đầu phiên

1. [Status](status.md) và [SYS.3](../sys3/system-architecture.md).
2. [Service catalog](../sys3/service-catalog.md): business owner, APIs/events, dependencies và requirement allocation.
3. [SYS.2](../sys2/README.md): behavior cần bảo toàn; [review/evidence](../verification/sys2-sys3-review.md).

## Mục tiêu SWE.1

- Tạo software requirements allocation từ SYS.2 theo business/service boundary mới, không viết lại vô ích hoặc gán tất cả system requirements cho mọi service.
- Ưu tiên RemoteDiag / Diagnostic: API externally observable, admission/deadline, execution ownership, failure/restart contract và traceability.
- Phân biệt requirements cần cho platform API với app-specific workflow/transport. Đổi MQTT adapter không làm đổi RemoteDiag business.
- Giữ constraints quality/snapshot/source independence và điều kiện trước các test đã chốt.
- Chỉ chọn IPC technology/library, thread model, exact schemas/IDL và class design tại SWE.2/3 khi đủ requirement; CommonAPI/SOME-IP không mặc định thay mọi IPC.

## Git

Branch project-setup; master chưa merge. Đợt SYS.3 revision chỉ một commit local, chưa push nếu user chưa yêu cầu. Khi chỉnh tiếp trước push có thể amend commit đó; không amend/rewrite c258536 đã được push. Mỗi lần push từ nay một commit mới.

## Còn phải đo trước implementation acceptance

Ubuntu/kernel/network namespace/SocketCAN/ISO-TP inventory, privilege fixture và tổng resource khi nhiều process. SYS.2 256MiB/CPU budget là target cần verify, không tự nới để hợp kiến trúc. Không có software/hardware tests đã chạy hoặc release baseline.
