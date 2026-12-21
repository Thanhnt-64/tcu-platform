# SYS.2 — System requirements inputs

Status: Working inputs, chưa baseline SYS.2. [SYS.1](../sys1/stakeholder-requirements.md) là nơi đọc stakeholder scope hiện tại. [Discussion record](../requirements/discussion-record.md) giữ provenance và chi tiết agreement trước khi phân loại.

| Input | Nội dung / agreement | STK liên quan |
|---|---|---|
| Signal contract | speed 0–250 km/h / 100 ms / stale 500 ms; ignition OFF/ACC/ON/START on-change + 1s / stale 3s; fuel 0–100% / 1s / stale 3s | STK-002 |
| Quality | Đã thay quality gộp: value_status UNAVAILABLE/FRESH/STALE + last_input_status NONE/VALID/INVALID; receive_age_ms monotonic. Xem [Vehicle Data](vehicle-data.md) | STK-002/020 |
| Lifecycle | INITIALIZING, STANDBY, ACTIVE, PARKED, PREPARING_SHUTDOWN, STOPPED; STANDBY khi ignition unknown/invalid/stale là quyết định đã mở lại; phản ứng theo từng nghiệp vụ qua event cần phân tích | STK-003/004 |
| Status | Lifecycle, readiness + reason, health riêng; API ready không có nghĩa dữ liệu đã có | STK-004 |
| UDS scope | 0x22 ReadDataByIdentifier, 0x19 ReadDTCInformation, 0x11 ECUReset, 0x10 sessions, 0x3E TesterPresent, 0x2C DynamicallyDefineDataIdentifier, 0x27 SecurityAccess | STK-011/012 |
| Diagnostic recovery | Restart đánh dấu interrupted, không tự retry thao tác có thể đã chạy ở ECU; không khẳng định ECU chưa thực hiện | STK-014 |

Đã agreed trong hội thoại không có nghĩa toàn bộ SYS.2 hoàn tất. Còn thiếu DID/DTC/subfunction/session-security matrix, NRC/timer, wire schemas, data freshness detail, resource/retention budgets và verification methods.

[UC-TEL-001 cũ](../requirements/UC-TEL-001.md) là draft phân tích nguồn, không thay scope mới: toàn dự án có offline queue. Latest-only, publish 1s/ignition-change chưa được chốt; các đề xuất đó không tự trở thành requirement Accepted.
Test criteria sẽ liên kết STK → SYS requirement → verification; hiện chưa có product test evidence.

Clarification 2026-11-18: ECU simulator chỉ mô phỏng response 0x11, không bắt buộc reset/mất liên lạc/thay session-security-dynamic DID. Power loss không có cơ hội flush; software stop là tình huống riêng. Queue policy theo business; CAN và SOME/IP độc lập, không mặc định hợp nhất signal. NTRIP dùng caster test ngoài; local caster/replay chỉ tùy chọn cho test.
