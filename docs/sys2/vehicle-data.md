# SYS.2 — Vehicle Data working specification v0.2

Source: SYS.1 STK-002/STK-020. User đồng ý quality revision trong chat ngày 2026-11-18. Chưa baseline SYS.2; chưa có product test evidence. Phần notification chi tiết đang thảo luận, không mặc định Accepted.

## Signal catalog — agreement giữ nguyên

| Signal | Domain | Expected input period | Stale threshold |
|---|---|---|---|
| vehicle_speed | 0–250 km/h | 100 ms | 500 ms |
| ignition_state | OFF/ACC/ON/START | On change + mỗi 1 giây | 3 giây |
| fuel_level | 0–100 % | 1 giây | 3 giây |

Wire mapping, encoding, timestamp nguồn và replay dữ liệu cũ còn mở.

## Quality revision đã đồng ý

| ID | Yêu cầu | Verification scenario dự kiến |
|---|---|---|
| SYS-VD-001 | Tiếp nhận signal theo catalog, validation kiểu/enum/dải; chưa áp dụng physical cross-signal rules | Valid zero, range boundary, invalid type/enum |
| SYS-VD-002 | Cung cấp last valid value nếu có; không ghi đè bằng sample bị loại | Valid 60 rồi input 999 |
| SYS-VD-003 | value_status thuộc UNAVAILABLE/FRESH/STALE; last_input_status độc lập NONE/VALID/INVALID | Các tổ hợp startup/error/freshness |
| SYS-VD-004 | Startup: value=null, receive_age_ms=null, value_status=UNAVAILABLE, last_input_status=NONE | Startup trước input |
| SYS-VD-005 | Input hợp lệ cập nhật value và receive time, value_status=FRESH và last_input_status=VALID | Recovery sau lỗi/stale |
| SYS-VD-006 | Input lỗi có thể gán signal cập nhật last_input_status=INVALID; không đổi last valid value/time | Invalid liên tục không gia hạn freshness |
| SYS-VD-007 | Có last valid value: value_status=STALE khi receive age đạt threshold, FRESH khi dưới threshold | Ngay trước/tại/sau boundary |
| SYS-VD-008 | Chưa có last valid value: value_status=UNAVAILABLE và age=null kể cả nhận input lỗi | Invalid-only từ startup |
| SYS-VD-009 | receive_age_ms dùng monotonic từ lần tiếp nhận sample hợp lệ gần nhất, không khẳng định tuổi phép đo ở nguồn | UTC jump không đổi freshness |
| SYS-VD-010 | Consumer latest-state lấy lại được trạng thái hiện tại sau connect/reconnect và nhận biết stream interruption | Connect/reconnect và update đồng thời |

FRESH mô tả tuổi tiếp nhận, không bảo đảm phù hợp cho mọi quyết định nghiệp vụ. Last input có thể VALID nhưng value đã STALE nếu không có input mới. Frame không nhận diện được signal không được tùy ý thay status signal khác.
Consumer latest-state không yêu cầu giao đủ mọi sample. Semantics nguồn, định dạng timestamp, precision age, timing budget, restart/source generation và notification contract chi tiết còn mở.

## Change record

v0.1 quality gộp UNAVAILABLE/VALID/INVALID/STALE đã được user đồng ý trước đây. v0.2 thay bằng value_status + last_input_status sau review AI và user chấp thuận. Không tiếp tục dùng bảng chuyển quality gộp như contract hiện hành.
Các ID SYS-VD-001..015 từng nêu trong chat là draft trước baseline; bảng trên là revision mới, ID đã diễn đạt lại. Khi baseline phải chốt ID/traceability, không suy diễn ID chat là contract bất biến.
