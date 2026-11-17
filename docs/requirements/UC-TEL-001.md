# UC-TEL-001 — Thu thập và gửi telemetry

Status: Proposed v0.1. Author: Assistant. Reviewer: pending User.
Nguồn: mục tiêu vehicle monitoring trong hội thoại; TASK-003. Không phải spec đã Accepted.

## Mục tiêu / phạm vi

Consumer ngoài TCU quan sát được trạng thái xe cùng thời điểm và chất lượng dữ liệu.
Actor chính: người vận hành/consumer. Actor hỗ trợ: vehicle source và MQTT broker.
Không bao gồm diagnostic, NTRIP, failover nhiều interface hay cam kết durable offline queue.

## Preconditions và trigger

- Có vehicle source thật hoặc giả lập đã cấu hình và mapping tín hiệu xác định.
- Có định danh TCU/vehicle, cấu hình endpoint, chính sách publish và xác thực phù hợp môi trường.
- Người vận hành khởi động monitoring; service báo readiness theo dependency thực tế.
- Broker chưa sẵn sàng không được làm toàn TCU báo ready giả hoặc ngăn thu thập vô thời hạn.

## Main flow

1. TCU nhận frame/sample từ nguồn, ghi thời điểm tiếp nhận monotonic để đánh giá age.
2. Kiểm tra frame/mapping; giải mã và chuẩn hóa đơn vị.
3. Cập nhật giá trị và quality; phân biệt chưa nhận dữ liệu với giá trị 0 hợp lệ.
4. Theo policy, tạo snapshot với identity, message ID, schema version và timestamp/clock quality.
5. Gửi qua MQTT tới topic đã cấu hình; ghi trạng thái publish theo mức bảo đảm đã chọn.
6. Consumer đọc payload, đối chiếu signal và quan sát trạng thái truyền/dữ liệu.

## Alternative / error flows

| Trigger | Hành vi đề xuất | Cần chốt |
|---|---|---|
| Frame sai độ dài/không hợp lệ | Không cập nhật như sample hợp lệ; có counter/log giới hạn tốc độ | Rule validation |
| ID không được mapping | Bỏ qua, không làm crash | Mức observability |
| Nguồn ngừng phát | Chuyển signal sang stale theo timeout; không hiển thị dữ liệu cũ như mới | Threshold và biểu diễn |
| Broker/network mất | Ingest tiếp tục trong resource budget, retry có backoff; không retry quay vòng nóng | Retry, queue/drop policy |
| Clock UTC chưa sync | Báo clock quality; vẫn dùng monotonic cho timeout | Schema timestamp |
| Message gửi lại | Identity đủ cho consumer nhận diện trùng theo policy đã chọn | QoS, ID qua restart |
| Service restart | Readiness phục hồi đúng; không khôi phục signal cũ thành fresh | Startup và persistence |
| Config sai | Báo lỗi có thể xác định; không âm thầm dùng endpoint khác | Config validation |

## Proposed requirements

Tất cả REQ dưới đây là Proposed; chưa có test Pass hoặc architecture allocation.

| ID | Hành vi cần đáp ứng | Verification dự kiến |
|---|---|---|
| REQ-TEL-001 | Với frame đúng mapping, TCU cung cấp giá trị/đơn vị đúng theo bộ test vector đã thống nhất | Decoder vectors + end-to-end |
| REQ-TEL-002 | Consumer phân biệt được valid zero, unavailable, stale và invalid nếu áp dụng | Scenario cho từng quality state |
| REQ-TEL-003 | Payload có định danh nguồn, schema version, message identity và thông tin thời gian/quality theo contract | Schema validation |
| REQ-TEL-004 | Mất broker không làm ingest bị chặn vô hạn; retry/queue nằm trong budget và policy xác định | Fault injection + resource measurement |
| REQ-TEL-005 | Khi broker phục hồi, TCU tự khôi phục publish trong thời gian mục tiêu TBD | Disconnect/reconnect scenario |
| REQ-TEL-006 | Thiếu nguồn hoặc mất kết nối quan sát được qua status/counter; không ghi credential vào log | Fault scenario + log review |

## Acceptance scenarios — cần hoàn thiện trước implementation

- AC-TEL-001: phát chuỗi vector đã biết gồm 0, giá trị giữa dải và biên; consumer nhận đúng giá trị/đơn vị trong tolerance và latency đã chốt.
- AC-TEL-002: ngừng nguồn quá stale threshold; quality đổi đúng, không tạo timestamp giả như sample mới.
- AC-TEL-003: gửi frame malformed và ID lạ; không crash, dữ liệu hợp lệ tiếp theo vẫn xử lý đúng.
- AC-TEL-004: ngắt broker trong khoảng thử nghiệm đã chốt; CPU/RAM/queue không vượt budget, hành vi drop/buffer đúng policy.
- AC-TEL-005: bật lại broker; publish khôi phục theo deadline và xử lý message trùng đúng contract.

Không thể kết luận Pass trước khi signal set, tolerance, rate, latency, timeout và resource budget được chốt.

## Sequence logic, chưa gán process

```mermaid
sequenceDiagram
    participant Source as Vehicle source
    participant Ingest as Ingest/Decode capability
    participant State as Vehicle state
    participant Telemetry as Telemetry capability
    participant Broker as MQTT broker
    participant Consumer as Consumer
    Source->>Ingest: Frame/sample
    Ingest->>State: Value, unit, quality, receive time
    Telemetry->>State: Read snapshot theo policy
    State-->>Telemetry: Values + age/quality
    Telemetry->>Broker: Publish telemetry
    Broker-->>Consumer: Deliver message
    Note over Telemetry,Consumer: Publish ack không đồng nghĩa consumer đã xử lý
    alt Broker unavailable
        Telemetry->>Telemetry: Bounded retry + buffer/drop policy TBD
        Note over Ingest,State: Thu thập tiếp tục theo resource budget
    end
```

## Review questions

1. Signal set đầu tiên: đề xuất speed, ignition, fuel; user chọn/điều chỉnh.
2. Cách hiển thị ban đầu: MQTT CLI consumer đủ hay cần dashboard ngay?
3. Chấp nhận Ethernet đang có cho demo đầu, để Wi-Fi/cellular sau khi có thiết bị?
4. Laptop/BBB OS, rate, latency và buffer/drop policy: còn mở, chưa tự ấn định.
