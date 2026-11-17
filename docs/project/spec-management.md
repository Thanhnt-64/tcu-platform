# Specification management

Nguyên tắc được user xác nhận 2026-11-17: yêu cầu và thiết kế chốt phải lưu trong repo để tái sử dụng. Chi tiết quy trình dưới đây là đề xuất thực hiện.

- Requirements spec ở docs/requirements: mục tiêu, hành vi, quality criteria, acceptance và ID.
- Architecture/design spec ở docs/architecture: layer, ownership, deployment, sequence/state machine.
- Interface spec sẽ ở docs/architecture/interfaces khi có contract: schema, version, error, timeout, reconnect/backpressure.
- Test procedure/results ở docs/verification; truy vết tới requirement và revision được kiểm tra.

Mỗi spec ghi version tài liệu, status, author, reviewer và nguồn. Git giữ revision chính xác; version văn bản không thay commit SHA.
Accepted chỉ sau review rõ phạm vi. Baseline ghi commit và artifact list sau khi commit tồn tại; nếu cần dùng tag sau review. Chưa tạo baseline trong P0.
Thay đổi baseline phải ghi lý do/impact và review lại; Git giữ bản cũ. ADR giữ rationale của quyết định kiến trúc, không thay nội dung contract hiện hành.
Merge PR tài liệu không tự chuyển mọi spec thành Accepted. Không tự tuyên bố ASPICE compliance.

## Diagram

User xác nhận mọi diagram dùng PlantUML. Lưu source .puml, link từ spec; xem [quy ước](../architecture/diagrams/README.md).
