# Discussion record — 2026-11-17

Nguồn: hội thoại user/assistant. Đây là bản ghi agreement, không phải toàn bộ requirement baseline. Reviewer: User, qua xác nhận trong chat; chưa independent review hoặc xác nhận formal ASPICE conformity.

## Phạm vi đã xác nhận

Mọi external signal/data dùng giả lập. BBB và laptop chạy Ubuntu; version/kernel còn mở. Vehicle simulator → TCU → MQTT → consumer là luồng được đồng ý. Không suy diễn phải mua module thật.

## Signal contract đã đồng ý

| Signal | Kiểu / dải | Chu kỳ | Stale timeout |
|---|---|---|---|
| vehicle_speed | Số thực km/h, 0–250 | 100 ms | 500 ms |
| ignition_state | OFF / ACC / ON / START | Khi đổi + 1 giây | 3 giây |
| fuel_level | Số thực %, 0–100 | 1 giây | 3 giây |

Quality: UNAVAILABLE khi chưa có sample; VALID; INVALID khi sample sai; STALE khi quá timeout từ sample hợp lệ gần nhất. Sample sai không ghi đè last valid value. Timeout dùng monotonic; telemetry có UTC và clock quality. Simulator hỗ trợ kịch bản xác định và fault injection. Chưa chốt wire encoding/CAN mapping.

## Power/lifecycle và startup

Ignition và power_supply_state (AVAILABLE/LOST) độc lập; power loss chỉ giả lập, không cắt điện BBB.
Các mode đã thảo luận: INITIALIZING, STANDBY, ACTIVE, PARKED, PREPARING_SHUTDOWN, STOPPED. Chi tiết transition/timer cần hoàn thiện.

User đồng ý rõ startup/readiness/dependency:
- Khởi tạo theo dependency, phần độc lập có thể song song.
- Tách lifecycle (STARTING/RUNNING/STOPPING/STOPPED/FAILED), readiness (READY/NOT_READY + reason), health (OK/DEGRADED/FAULT/UNKNOWN).
- Vehicle Data có thể ready khi chưa có sample; dữ liệu là UNAVAILABLE.
- STANDBY khi ignition chưa xác định hoặc invalid/stale; không tự mặc định OFF/ON.
- Dependency lỗi được cô lập theo chức năng; retry có backoff và giới hạn tài nguyên.
- Lifecycle Coordinator sở hữu system mode và điều phối; systemd quản lý process. Chưa chốt coordinator là process riêng.
- Diagnostic job đã nhận không yêu cầu cloud luôn kết nối; job recovery/result delivery cần định nghĩa tiếp.

## Chưa chốt

Telemetry periodic 1 giây, ignition-change publish và latest-only offline policy mới là đề xuất, chưa Accepted. Consumer CLI/Ethernet, process boundary, interface, quality budgets và timer shutdown còn cần review.
Các nhóm nghiệp vụ tổng thể tiếp tục làm rõ trước khi đi sâu implementation. Tiếp theo Connectivity và Diagnostic job failure/recovery.

## Cách lưu thay đổi

User cho phép tạo/sửa commit local trong lúc thảo luận. Khi chốt SYS.1 theo phạm vi đã review, tổng hợp commit chưa push rồi mới push theo xác nhận. Không amend/rewrite commit đã chia sẻ; chưa merge master.
