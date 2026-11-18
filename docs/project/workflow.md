# Workflow v0.1 — đề xuất thực hành

## Vòng đời

P0 setup → P1 requirements/feasibility → P2 architecture baseline → P3 incremental development → P4 validation/release.
Có thể làm spike và quay lại bước trước; không đóng phase chỉ vì đã có tài liệu.

## Task

Trạng thái: Todo → In progress → In review → Done; Blocked phải ghi blocker và next action.
Mỗi task có ID, owner, đầu ra, acceptance criteria, dependency và evidence/review.
Ưu tiên P0/P1/P2 ở backlog là độ ưu tiên, không phải phase. Tối đa một task chính đang triển khai mỗi người; spike hỗ trợ ghi riêng.

Definition of Ready: hiểu mục tiêu, đầu ra, acceptance criteria và dependency; phần chưa biết có cách xử lý.
Definition of Done: tiêu chí đạt, kiểm tra phù hợp có evidence, tài liệu/truy vết cập nhật, kết quả review rõ ràng. Task chỉ chuẩn bị draft có thể Done nhưng artifact vẫn Proposed.

## Review và baseline

Artifact: Draft → Proposed → Accepted → Superseded. Accepted ghi người review, ngày và phạm vi.
P0 hoàn thành khi user review charter, workflow, cấu trúc và kế hoạch P1; câu hỏi còn mở có owner/ảnh hưởng.
P1 hoàn thành khi use case/quality criteria đủ cho increment đầu và các rủi ro khả thi chính có evidence hoặc phương án giảm thiểu.
P2 hoàn thành khi ownership, deployment, interface và các luồng lỗi chính đủ rõ, có review và liên kết yêu cầu.
Baseline là commit được ghi nhận cùng danh sách artifact/phạm vi; chỉ tạo tag baseline sau review. Không gọi bộ draft là baseline.

## Change và truy vết

REQ-xxx → architecture/ADR → TASK-xxx → TEST-xxx → evidence tại revision cụ thể.
Thay đổi yêu cầu đã Accepted: ghi lý do, impact lên code/test/schedule, người quyết định; rồi cập nhật liên kết. ADR ghi quyết định kiến trúc, không thay backlog.
Bug ghi tái hiện, expected/actual, mức ảnh hưởng, môi trường/revision và test xác nhận sửa.
Chưa có requirement/test chính thức thì ghi TBD; không tạo liên kết giả để đủ biểu mẫu.

## Git và bàn giao

Commit nhỏ có mục đích. User chọn master làm nhánh tích hợp; làm trên nhánh riêng và chỉ merge sau khi user xác nhận đạt. Tên từng nhánh phải cùng thống nhất theo ngữ cảnh, chưa áp dụng prefix cố định. Nhánh P0 đã thống nhất: project-setup. Repo remote ban đầu trống; master được bootstrap bằng commit rỗng để tạo PR. Các commit draft local được giữ trong lịch sử nhánh làm việc.
Không sửa lịch sử đã chia sẻ. Không push nếu chưa được yêu cầu. Không commit secret/log thô chứa dữ liệu nhạy cảm.
Cuối phiên: cập nhật status/backlog và [activity log](activity-log.md) (kết quả, quyết định, blocker, kiểm tra/giới hạn, next action). Ghi theo phiên/milestone, mục mới ở đầu; cùng phiên cập nhật mục hiện tại, không thêm mục theo mỗi push. Git/PR giữ chi tiết thay đổi, ADR giữ rationale. Khi log dài, archive các mục cũ theo quý trong docs/project/archive/ và giữ liên kết; chưa tạo archive khi chưa cần.
ASPICE chỉ là tham chiếu cách làm: yêu cầu, thiết kế, verification, configuration, change/problem management. Chưa có assessment scope.

## Cập nhật cách làm 2026-11-17

Được tạo/sửa commit local để lưu tiến độ thảo luận; có thể gộp/amend các commit chưa push trước bàn giao. Không rewrite lịch sử đã chia sẻ. Chờ chốt phạm vi SYS.1 và xác nhận trước push; merge master vẫn cần xác nhận riêng. Xem [ASPICE mapping](aspice-mapping.md).

Mỗi đợt push từ nay chỉ một commit mới; trong đợt có thể amend/squash phần local chưa chia sẻ. Không amend commit đã push chỉ để thay tài liệu. SYS.3 đang được đổi sang reusable business platform trước handoff SWE.1.
