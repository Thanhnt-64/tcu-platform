# ASPICE process mapping — hướng thực hành

Đây là mapping phục vụ học, không phải assessment hoặc tuyên bố đạt chuẩn. P0–P4 là phase nội bộ, không tương đương một-một với process ASPICE. Chưa chọn phiên bản PAM làm reference chính thức.

| Process | Mục đích trong dự án | Nội dung đã trao đổi |
|---|---|---|
| SYS.1 Requirements Elicitation | Thu thập/làm rõ nhu cầu stakeholder, phạm vi, constraint; đạt agreement, theo dõi thay đổi và câu hỏi | Mục tiêu, simulation scope, nghiệp vụ và scenario mong muốn |
| SYS.2 System Requirements Analysis | Chuyển nhu cầu thành system requirements có cấu trúc, kiểm chứng được; phân tích tính khả thi/nhất quán và traceability | Signal contract, quality, startup/readiness và failure behavior |
| SYS.3 System Architectural Design | Phân rã, interface, allocation và hành vi phối hợp của các phần tử hệ thống | Layer, service/process boundary, coordinator và systemd |

Hiện trọng tâm là SYS.1 nhưng đã có đầu vào/draft SYS.2–SYS.3. Những quyết định sớm được giữ để phân tích lại; không ghi tất cả thành stakeholder requirements hay tuyên bố SYS.2/3 hoàn thành.

## Đề xuất điều kiện review kết thúc vòng SYS.1 hiện tại

- Xác định stakeholder, mục tiêu, boundary và external simulation scope.
- Bao phủ các nhóm nghiệp vụ: vehicle data, lifecycle/power, connectivity, cloud, diagnostics, positioning/correction, system management.
- Ghi normal/error/recovery scenarios, constraint và nhu cầu chất lượng ở mức stakeholder.
- Giải quyết xung đột; câu hỏi chưa giải quyết có owner, impact và kế hoạch xử lý, không bỏ qua blocker của scope.
- User review phạm vi requirement agreement; lưu version/nguồn và thay đổi có truy vết.

Các tiêu chí này là checklist tailored đề xuất, chưa phải checklist đánh giá ASPICE chính thức. SYS.1 vẫn tiếp diễn khi nhu cầu thay đổi; không phải một cổng waterfall hoàn thành vĩnh viễn.
