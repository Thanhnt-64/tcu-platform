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

## Agreement bổ sung — Connectivity và Diagnostic

User yêu cầu phân biệt tài liệu SYS.1/2/3 trước khi push, giữ toàn bộ nội dung thảo luận và truy vết. Phân loại chi tiết chưa thực hiện đầy đủ; đây là record trung gian.

### Connectivity — nhu cầu stakeholder đã đồng ý

Ưu tiên Wi-Fi, fallback cellular, quay lại khi ổn định; policy cấu hình được. Không có mạng vẫn thu thập local, tự phục hồi; phân biệt lỗi broker/caster với lỗi network, cho phép app reconnect. Có fault injection. Bắt buộc đổi route/interface thực sự trong Linux để tác động kết nối app; không chỉ đổi nhãn giả lập. Phương án virtual interface/namespace/routing còn mở cho SYS.2/3. Không đòi modem thật.

### Diagnostic — nhu cầu và constraint đã đồng ý

Cloud và CLI nội bộ dùng chung quy tắc nghiệp vụ; chọn ECU đích và mở rộng nhiều ECU. Job có identity/status/deadline; tránh thực thi lại request trùng. Job đã nhận tiếp tục theo điều kiện local khi mất cloud, lưu kết quả để gửi lại. ECU không phản hồi/lỗi phải kết thúc hữu hạn, không treo chức năng khác. Điều phối tránh xung đột session cùng ECU; ECU độc lập có thể đồng thời theo budget. Shutdown từ chối job mới, xử lý job đang chạy theo policy. Có fault injection và phân quyền đọc/thay đổi.

TCU restart: job đang chạy được đánh dấu interrupted, không tự chạy lại; user tạo job mới khi cần. Kết quả đã lưu bền vững phục hồi được. Job bị gián đoạn không khẳng định ECU chưa thực hiện thao tác. Roadmap bao phủ CAN/ISO-TP và DoIP; chi tiết sequencing cần SYS.2/3.

### Diagnostic protocol scope do user chỉ định

Danh sách dưới là constraint đầu vào cho SYS.2, không thay thế đặc tả protocol chi tiết:

| SID | Service / phạm vi |
|---|---|
| 0x22 | ReadDataByIdentifier |
| 0x19 | ReadDTCInformation |
| 0x11 | ECUReset — ECU giả lập, không reboot BBB |
| 0x10 | DiagnosticSessionControl — default và extended session |
| 0x3E | TesterPresent |
| 0x2C | DynamicallyDefineDataIdentifier |
| 0x27 | SecurityAccess |

Danh sách này thay phạm vi đề xuất trước (0x14 clear DTC và 0x31 self-test routine); hai service đó không thuộc phạm vi hiện tại. Subfunction, DID/DTC catalog, dynamic DID rules, reset behavior, security levels/seed-key test algorithm, session/security matrix, NRC và timer chưa chốt. Không suy diễn 0x2C là routine control.

## Tổng hợp mới

Xem [SYS.1](../sys1/stakeholder-requirements.md), [SYS.2](../sys2/requirements-inputs.md), [SYS.3](../sys3/architecture-inputs.md). User đã đồng ý Positioning/NTRIP, System Management (CLI trước, chưa OTA), Cloud có offline store-and-forward và SOME/IP client/server. Record này giữ provenance; tài liệu tổng hợp chưa baseline.
