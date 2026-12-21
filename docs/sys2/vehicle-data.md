# SYS.2 — Vehicle Data working specification v0.3

Source: SYS.1 STK-002/STK-020. User đồng ý quality revision trong chat ngày 2026-11-18. Chưa baseline SYS.2 hoặc target acceptance. User đã đồng ý notification/latest-state/slow-consumer principles ngày 2026-11-18; timing/resource budgets chưa chốt. Current `9d6f645` có [software design/ICD](../swe3/core-services-interface-contract.md) và [scoped results](../verification/core-services-verification.md); [SYS→SWE allocation](../sys3/implementation-allocation.md) giữ trace, không tự biến planned scenarios thành SYS.5 PASS.

## Signal catalog — agreement giữ nguyên

| Signal | Domain | Expected input period | Stale threshold |
|---|---|---|---|
| vehicle_speed | 0–250 km/h | 100 ms | 500 ms |
| ignition_state | OFF/ACC/ON/START | On change + mỗi 1 giây | 3 giây |
| fuel_level | 0–100 % | 1 giây | 3 giây |

Wire mapping, encoding, timestamp nguồn và replay dữ liệu cũ chưa có user baseline. [VehicleData SWE.1](../swe1/vehicle-data-requirements.md) và [signal/CAN fixture profile](../swe1/vehicle-data-signal-profile.md) bổ sung engineering proposals để triển khai/kiểm chứng sau; fixture mapping không phải DBC thực hoặc user agreement mới.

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
Consumer latest-state không yêu cầu giao đủ mọi sample. Semantics nguồn, định dạng timestamp, precision age, timing budget, restart/source generation và notification timing/resource budgets còn mở.

## Change record

v0.1 quality gộp UNAVAILABLE/VALID/INVALID/STALE đã được user đồng ý trước đây. v0.2 thay bằng value_status + last_input_status sau review AI và user chấp thuận. Không tiếp tục dùng bảng chuyển quality gộp như contract hiện hành.
Các ID SYS-VD-001..015 từng nêu trong chat là draft trước baseline; bảng trên là revision mới, ID đã diễn đạt lại. Khi baseline phải chốt ID/traceability, không suy diễn ID chat là contract bất biến.

## Notification contract — agreement 2026-11-18

| ID | Hành vi | Verification scenario dự kiến |
|---|---|---|
| SYS-VD-011 | Thay đổi value, value_status hoặc last_input_status thuộc phạm vi thông báo latest-state; không yêu cầu giao mọi sample hoặc mọi trạng thái trung gian | Repeated speed=60 không mặc định một notification cho mỗi sample; thay quality quan sát được |
| SYS-VD-012 | receive_age_ms tăng không tạo event liên tục; khi đọc tính tuổi theo snapshot time. Freshness tiếp tục được làm mới bởi input hợp lệ dù value không đổi | Value không đổi nhưng input tiếp tục; sau đó dừng input dẫn đến STALE |
| SYS-VD-013 | Initial/reconnect sync không để consumer giữ snapshot lỗi thời vô hạn vì update xảy ra giữa đọc và bắt đầu notification | OFF→ON tại ranh giới sync/subscribe, consumer lấy được current state |
| SYS-VD-014 | Consumer chậm không chặn ingest hoặc consumer khác; tài nguyên phục vụ consumer hữu hạn | Pause một consumer, ingest và consumer khác tiếp tục trong budget TBD |
| SYS-VD-015 | Khi không bảo đảm continuity, consumer nhận biết cần resync và lấy lại latest state; backlog không được trình bày như current state | Consumer chậm/reconnect/gap rồi resync |

Event history cần giữ đủ (ví dụ mọi ignition transition) là nhu cầu riêng; không dựa vào latest-state notification. Current binding chọn atomic initial/Activate/latest slot, confidence lease/CheckObservation trên native binderSocket, mô tả tại [ICD](../swe3/core-services-interface-contract.md). Timing/byte quotas vẫn cần measurements trước acceptance; lựa chọn cơ chế không thay requirement hoặc là bằng chứng mọi race đã test.

Revision v0.3 bổ sung notification đã được user chốt; không thay scope sang lossless stream.

## Restart, source availability và reference performance profile

Các yêu cầu dưới là **agent-selected proposal** theo ủy quyền hoàn thiện spec ngày 2026-11-18; không diễn đạt như user đã chọn từng default. Không có nguồn timestamp trong profile v1 nên chỉ bảo đảm receive age. Live simulator tạo sample hiện tại; historical replay có timestamp cũ là chế độ mở rộng riêng, chưa yêu cầu tự phát hiện mọi bản phát lại.

| ID | Yêu cầu | Verification scenario dự kiến |
|---|---|---|
| SYS-VD-016 | Restart tạo data generation phân biệt được; current state reset theo SYS-VD-004. Cache lịch sử không được phục vụ như current; consumer reconnect resync generation mới | Restart provider trong khi consumer còn chạy |
| SYS-VD-017 | Availability quan sát được của nguồn độc lập với freshness; disconnect không ép stale trước tuổi, reconnect không tự fresh lại. Không suy diễn ECU disconnected chỉ từ im lặng CAN | Ngắt nguồn ở age 50ms, reconnect trước/sau stale |
| SYS-VD-018 | Frame không nhận diện được signal bị loại và tăng counter; không đổi last_input_status của signal bất kỳ | Malformed/unmapped frame xen input hợp lệ |
| SYS-VD-019 | Cung cấp read một signal hoặc toàn catalog: ID, last good value/null, unit nếu áp dụng, cả hai status và receive_age_ms/null. UNKNOWN_SIGNAL khác known signal unavailable | Đọc signal lạ và signal chưa có sample |
| SYS-VD-020 | Snapshot có thời điểm quan sát nhất quán; age tính riêng từng signal tại thời điểm đó. Không yêu cầu các signal được đo đồng thời | Cập nhật liên tục trong lúc đọc |
| SYS-VD-021 | Trong tải chuẩn, input được nhận đầy đủ phản ánh vào state ≤100ms; read snapshot ≤100ms; meaningful change tới consumer bình thường ≤200ms | Timestamp monotonic tại biên input/output |
| SYS-VD-022 | Snapshot không trả FRESH khi tuổi ≥threshold; stale notification ≤100ms sau threshold. Age xuất millisecond không âm, làm tròn xuống, quyết định stale dùng độ chính xác clock nội bộ | Boundary ±1ms và UTC jump |
| SYS-VD-023 | API ready ≤10s khi config hợp lệ, không đợi sample nguồn. Hỗ trợ 8 consumer; consumer thứ 9 nhận RESOURCE_LIMIT. Resync ≤1s sau channel ổn định | Startup không source, 8+1 consumers, reconnect |
| SYS-VD-024 | Sau 1s không có tiến triển gửi cho consumer hoặc hết allowance 64KiB/consumer, không tăng buffer: đánh dấu gap hoặc đóng stream để client resync; không chặn ingest/consumer khác | Pause một consumer 30s; các consumer khác vẫn đạt budget |
| SYS-VD-025 | API đọc không sửa source; injection chỉ qua simulator control. Snapshot numeric tolerance theo input decoded contract; so sánh reference float tolerance 1e-6 đơn vị cho profile hiện tại | Read-only access, zero/boundary vectors |

Tải chuẩn Vehicle Data: ba signal theo catalog, tối đa 8 consumer đọc 1 lần/giây và nhận latest-state notification, một consumer pause trong fault case. CPU/RSS tổng theo platform reference load; không cấp toàn bộ budget cho Vehicle Data. Memory allowance là giới hạn behavior đề xuất, không bắt buộc cách tổ chức queue hoặc IPC cụ thể.
