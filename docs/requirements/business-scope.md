# Business scope — historical draft v0.1

Status: Proposed. Author: Assistant. Source: hội thoại khởi tạo và review P0 ngày 2026-11-17. User chưa review chi tiết tài liệu này.

## Bối cảnh và actor

TCU thu thập trạng thái xe, trao đổi với hệ thống ngoài và tiếp tục hoạt động có kiểm soát khi dependency lỗi.
Actor: người vận hành (dashboard/CLI), ECU hoặc simulator, backend/broker, GNSS receiver và NTRIP caster. Developer/tester cấu hình môi trường và gây lỗi để kiểm thử.
Phần cứng hiện chỉ xác nhận BBB; user xác nhận BBB và laptop chạy Ubuntu, chưa rõ version/kernel. Các thiết bị khác chưa xác minh; cách triển khai simulator còn là đề xuất.

## Capability và use case dự kiến

| Capability | Use case | Kết quả nghiệp vụ | State |
|---|---|---|---|
| Vehicle monitoring | UC-TEL-001 thu thập và gửi telemetry | Consumer biết giá trị, thời điểm và chất lượng tín hiệu | Draft chi tiết |
| Offline operation | UC-TEL-002 lưu và gửi lại | Dữ liệu được giữ/gửi theo quota và durability đã cam kết | Outline; policy TBD |
| Connectivity | UC-CONN-001 chọn và đổi đường truyền | App khôi phục phiên sau thay đổi network | Outline |
| Remote diagnostics | UC-DIAG-001 thực hiện job đọc DID/DTC | Người vận hành nhận kết quả hoặc lý do thất bại | Outline |
| Positioning | UC-POS-001 cung cấp vị trí và correction | Phân biệt fix, fix stale và correction health | Outline |
| Vehicle services | UC-SIP-001 consume/expose SOME/IP | Trao đổi method/event và phát hiện availability | Outline; vai trò cần chốt |
| System management | UC-SYS-001 cấu hình và quan sát health | Biết cấu hình nào áp dụng, service nào không ready | Outline |
| Lifecycle | UC-SYS-002 startup/shutdown/recovery | Hành vi xác định khi reboot/crash/ignition thay đổi | Outline |

Capability không quyết định service/process. Command, persistence, configuration, security và time là concern xuyên nhiều use case.

## Đề xuất increment đầu

Vehicle source → TCU → MQTT consumer. Chứng minh ingest, decode, quality và reconnect trước khi mở rộng.
Offline bền vững và failover là use case liên quan, chưa mặc định thuộc increment đầu.
Chưa chốt tín hiệu, tần suất, payload, phiên bản MQTT, QoS, buffer hay giao thức simulator.
CAN vật lý cần transceiver; vcan chỉ local trên một kernel, không tự nối laptop và BBB. Mô phỏng nguồn có thể chạy cùng host với SocketCAN hoặc dùng test adapter qua network, phải ghi rõ chế độ.

Chi tiết để review: [UC-TEL-001](UC-TEL-001.md).

Phạm vi mới nhất được tổng hợp để review tại [SYS.1](../sys1/stakeholder-requirements.md); bảng outline ở đây là bước khởi tạo, không phải trạng thái elicitation hiện tại.
