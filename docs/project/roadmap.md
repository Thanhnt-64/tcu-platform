# Roadmap — chưa ước lượng lịch

| Phase / increment | Đầu ra | Điều kiện |
|---|---|---|
| P0 | Bộ quản lý dự án và charter | User review phạm vi/cách làm |
| P1 | Use case, quality scenarios, hardware feasibility | Đủ hiểu để chọn increment đầu |
| P2 | Kiến trúc baseline, contracts, test strategy | Review ownership và fault behavior |
| P3 / I1 đề xuất | CAN simulator → BBB → MQTT consumer | Traceable demo, timestamp, reconnect |
| P3 / I2 đề xuất | Offline queue + Wi-Fi/cellular failover | Kiểm chứng replay/duplicate/quota |
| P3 / I3 đề xuất | Remote UDS jobs | Session, timeout, negative response |
| P3 / I4 đề xuất | GNSS + NTRIP | Correction age, reconnect, receiver capability |
| P3 / I5 đề xuất | SOME/IP và resilience | Discovery, event và service recovery |
| P4 | Integrated validation và release | Evidence theo phạm vi đã Accepted |

Thứ tự I2–I5 điều chỉnh theo phần cứng và giá trị học; chưa phải cam kết delivery.
Chưa có deadline vì chưa biết capacity. Estimate sau khi tách task và có dữ liệu từ increment đầu.
