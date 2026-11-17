# Project charter — draft v0.1

## Mục tiêu đã được user nêu

- Học C++ thực tế: ownership, memory, templates, pattern, concurrency và IPC.
- Xây mô hình TCU nhiều module trên BeagleBone Black, kết hợp mô phỏng và phần cứng.
- Bao phủ CAN, MQTT, SOME/IP, UDS (ISO 14229), NTRIP và Wi-Fi/cellular 4G/5G.
- Phân tầng Hardware/MCU-facing → Platform/Core → Application.
- Luyện phân tích, kiến trúc, kiểm thử và quản lý dự án bằng Git/Markdown, có lịch sử truy vết.

## Xác nhận bổ sung từ user — 2026-11-17

User đồng ý cách làm theo increment; yêu cầu và thiết kế sau khi chốt phải lưu dạng spec có lịch sử. Hiện chỉ xác nhận BBB; phần cứng bổ sung chưa kiểm chứng. User xác nhận BBB và laptop dùng Ubuntu, chưa rõ version/kernel. Mọi diagram dùng PlantUML. Software architecture tiếp tục bàn từ phương án trước, chưa chốt boundary/process.

## Phạm vi đề xuất cần review

Một BBB, một mô hình xe và ECU simulator trên laptop. Broker/backend có thể chạy local.
Mỗi increment bàn giao một luồng xuyên hệ thống chạy được; chưa yêu cầu đầy đủ mọi protocol trong increment đầu.
Binder/Android là hướng học mở rộng, chưa thuộc bản đầu. OTA, ECU flashing, fleet backend và chức năng điều khiển xe thật đề xuất để sau.

## Vai trò

User: stakeholder/product owner, developer, tester phần cứng và reviewer.
Assistant: analyst, kiến trúc, điều phối backlog, developer và reviewer tùy task.
Phân công mỗi task phải cụ thể; không suy diễn tính độc lập khi cùng một người thực hiện và review.

## Thành công dự kiến

Có demo tái tạo được, hành vi lỗi được kiểm chứng, tài liệu/implementation nhất quán và truy vết yêu cầu đến evidence.
Chỉ tiêu latency, resource, data loss/recovery và tiến độ chưa chốt; phải đo hoặc thống nhất ở P1.
Không nhằm chứng nhận sản phẩm automotive hoặc ASPICE.
