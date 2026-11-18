# Project status

Cập nhật: 2026-11-18 (Asia/Saigon).

- Phase: P0 đang review; chuẩn bị P1 ở mức draft, chưa đóng P0.
- Trạng thái: bộ tài liệu khởi tạo Proposed; đã push project-setup, chờ user review tại [Draft PR #1](https://github.com/Thanhnt-64/tcu-platform/pull/1).
- Baseline: chưa có. Release/code sản phẩm: chưa có.
- Repo: local tại /workspace/tcu-platform; origin = https://github.com/Thanhnt-64/tcu-platform.git. Nhánh làm việc: project-setup; nhánh tích hợp: master.
- GitHub access đã xác minh: private repo, có quyền push. Repo ban đầu trống; master chỉ được khởi tạo bằng commit rỗng, tài liệu đã bàn giao qua Draft PR #1, chưa merge.
- User đã chấp thuận tên nhánh project-setup. Chỉ merge sau review và xác nhận đạt.
- Đã làm: khởi tạo Git, charter/workflow, roadmap/backlog, câu hỏi/rủi ro, kiến trúc nháp, [activity log](activity-log.md) tổng hợp.
- Đã xác nhận mọi external signal/data giả lập; luồng telemetry, signal contract và startup/readiness được review trong chat. Xem [discussion record](../requirements/discussion-record.md).
- Chưa chốt: Ubuntu version/kernel, capacity, diagnostic protocol details, process boundary và quality targets.
- Đã bổ sung: business scope, UC-TEL-001 và quy tắc lưu spec; user đồng ý cách làm, kiến trúc chưa chốt.
- Bị chặn: kiểm chứng phần cứng cần thông tin và thao tác thực tế từ user.

## Tiếp theo

1. Theo user chuyển trọng tâm SYS.2: [Vehicle Data](../sys2/vehicle-data.md), quality và notification/reconnect/slow-consumer principles đã đồng ý; còn timing/resource budgets.
2. User bổ sung Ubuntu version/kernel/môi trường, capacity; review phần còn mở P0.
3. TASK-004/005: feasibility và quality targets trước implementation.

Nguồn công việc: [backlog](backlog.md). Câu hỏi: [questions](questions.md).

- Xác nhận mới: BBB và laptop dùng Ubuntu; mọi diagram dùng PlantUML source .puml. Đã chuyển hai diagram hiện có; chưa xác minh driver/kernel thực tế.

- Nhịp Git mới: cập nhật/commit local, chưa push các thay đổi mới; chờ chốt nội dung SYS.1. Các bản spec trên GitHub cũ hơn local.

- Đã thảo luận/đồng ý các nhóm nghiệp vụ SYS.1; bản tổng hợp toàn văn còn chờ review. Tài liệu tách SYS.1/SYS.2/SYS.3; chỉ commit local, chưa push.

- User cho phép thêm agent reviewer để thảo luận và học business. Chỉ là review AI, không independent industry validation. Giữ local, chưa push.

- SYS.1 v0.2 đã đồng bộ clarification mới nhất: power loss, queue theo business, 0x11 response-only, CAN/SOME-IP độc lập, caster ngoài và phản ứng ignition/config. Chưa push/baseline.
