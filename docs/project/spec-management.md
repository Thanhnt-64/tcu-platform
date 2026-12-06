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

## Cách viết service spec — user chọn 2026-12-06

Theo [quy ước đọc service specs](../swe1/reading-guide.md), đầu tài liệu giải thích vai trò và thuật ngữ. Mỗi requirement có mục đích nghiệp vụ, yêu cầu chính xác và giới hạn/xử lý lỗi cần thiết. User bỏ mục ví dụ và cách kiểm chứng trong mẫu từng requirement; giữ procedure/vector/reference ở phần riêng để bảo toàn truy vết. Dùng ngôn ngữ dễ hiểu, tách nhiều nghĩa vụ thành từng ý; giữ ID, code/API names và các giá trị kỹ thuật ổn định. Nếu chỉnh cách nói có thể thay nghĩa, ghi vấn đề riêng thay vì tự quyết nghiệp vụ.

## Diagram

User xác nhận mọi diagram dùng PlantUML. Lưu source .puml, link từ spec; xem [quy ước](../architecture/diagrams/README.md).

## Bộ tài liệu hiện hành sau phân loại

- SYS.1: docs/sys1/stakeholder-requirements.md.
- SYS.2: docs/sys2/README.md và các spec theo domain.
- SYS.3: docs/sys3/system-architecture.md và diagrams/.
- docs/requirements và docs/architecture/overview.md giữ nguồn thảo luận/proposal ban đầu; nếu mâu thuẫn, xem clarification mới và bộ sys tương ứng, không triển khai theo draft lịch sử.
- Agent-completed draft không đồng nghĩa user Accepted; nguồn agreement và derived default phải phân biệt. User cho phép agents hoàn thiện local, chưa push/merge.
