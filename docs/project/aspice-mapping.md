# ASPICE process mapping — hướng thực hành

Đây là mapping phục vụ học, không phải assessment hoặc tuyên bố đạt chuẩn. P0–P4 là phase nội bộ, không tương đương một-một với process ASPICE. Chưa chọn phiên bản PAM làm reference chính thức.

| Process | Mục đích trong dự án | Nội dung đã trao đổi |
|---|---|---|
| SYS.1 Requirements Elicitation | Thu thập/làm rõ nhu cầu stakeholder, phạm vi, constraint; đạt agreement, theo dõi thay đổi và câu hỏi | Mục tiêu, simulation scope, nghiệp vụ và scenario mong muốn |
| SYS.2 System Requirements Analysis | Chuyển nhu cầu thành system requirements có cấu trúc, kiểm chứng được; phân tích tính khả thi/nhất quán và traceability | Signal contract, quality, startup/readiness và failure behavior |
| SYS.3 System Architectural Design | Phân rã, interface, allocation và hành vi phối hợp của các phần tử hệ thống | Layer, service/process boundary, coordinator và systemd |
| SWE.1 Software Requirements Analysis | Refine/allocate yêu cầu tới software, phân tích interfaces, constraints và verification criteria | Service SRS, typed contracts, parent trace, planned cases và deferred gates trong [reading index](../swe1/README.md) |
| SWE.2 / SWE.3 | Thiết kế software architecture/interfaces rồi detailed units và hành vi bên trong | Đã có [core architecture](../swe2/core-services-architecture.md)/[ICD](../swe3/core-services-interface-contract.md)/[units](../swe3/core-services-detailed-design.md), [diagnostic design](../swe3/diagnostic-design.md) vàConfig skeleton; stage scope không tự hoàn tất toàn process |
| SWE.4 | Unit verification dựa trên unit design/code | Lập strategy sớm; refine unit cases khi có SWE.3, thực thi khi có unit/test object |
| SWE.5 | Software integration và kiểm chứng interactions theo software architecture | Chuẩn bị từ SWE.2, thực thi từng integration increment; chưa gán level chỉ vì hai process giao tiếp |
| SWE.6 | Kiểm chứng software theo software requirements | Planned SWE-ID/case trace trong SRS là đầu vào; cần test object/environment và result evidence |
| SYS.4 | System integration và kiểm chứng interfaces/interactions theo SYS.3 | Chuẩn bị từ system architecture; thực thi khi các system elements sẵn sàng theo integration sequence |
| SYS.5 | Kiểm chứng integrated system theo system requirements | Chuẩn bị từ SYS.2, thực thi với system fixture và declared scope; còn shared app requirements khi apps defer |

Cập nhật 2026-12-05: đã có SYS.1/2/3 drafts và SWE.1 core-service drafts; app SWE.1 để sau theo user. Các refinements đều giữ provenance/acceptance scope; không gọi mọi draft là baseline hoặc toàn bộ process đã hoàn thành. Xem [status](status.md), [batch review](../verification/core-service-drafts.md) và [verification index](../verification/README.md).

V-model là quan hệ giữa work products và verification basis; không phải đợi viết hết requirements/design rồi mới bắt đầu nghĩ về test. Strategy, cases và coverage được chuẩn bị ở phía yêu cầu/thiết kế; result evidence có sau khi test object và môi trường sẵn sàng. Regressions chạy theo change/impact trong từng increment.

SoftwareItem và system-element boundary cần refine tại SYS.3/SWE.2. Một business process không mặc định là một SoftwareItem; service integration scenario có thể phục vụ SWE.5 hoặc SYS.4 tùy allocation và test objective. Chưa chọn PAM edition nên tên/chi tiết process sẽ map lại theo edition được chọn; không tuyên bố assessment. TASK-024 hiện có [strategy draft](../verification/strategy.md) để review, chưa closed SoftwareItem/whole-project coverage; không thay bằng số lượng case đã viết.

## Đề xuất điều kiện review kết thúc vòng SYS.1 hiện tại

- Xác định stakeholder, mục tiêu, boundary và external simulation scope.
- Bao phủ các nhóm nghiệp vụ: vehicle data, lifecycle/power, connectivity, cloud, diagnostics, positioning/correction, system management.
- Ghi normal/error/recovery scenarios, constraint và nhu cầu chất lượng ở mức stakeholder.
- Giải quyết xung đột; câu hỏi chưa giải quyết có owner, impact và kế hoạch xử lý, không bỏ qua blocker của scope.
- User review phạm vi requirement agreement; lưu version/nguồn và thay đổi có truy vết.

Các tiêu chí này là checklist tailored đề xuất, chưa phải checklist đánh giá ASPICE chính thức. SYS.1 vẫn tiếp diễn khi nhu cầu thay đổi; không phải một cổng waterfall hoàn thành vĩnh viễn.
