# Working agreement

- Đọc README, docs/project/status.md, workflow.md, backlog.md và câu hỏi mở đầu phiên.
- Trao đổi bằng tiếng Việt; giữ thuật ngữ kỹ thuật khi hữu ích.
- User và assistant cộng tác ở nhiều vai trò. Ghi đúng ai đề xuất, ai review; self-review không phải independent review.
- Không coi phương án assistant từng đề xuất là quyết định user đã chấp thuận.
- Hỏi khi thiếu thông tin làm thay đổi scope, phần cứng, chi phí hoặc quyết định khó đảo ngược. Tiếp tục công việc độc lập không bị chặn.
- User chốt automotive business platform: mỗi business service độc lập một process; application tách trên platform, adaptation/simulation tách dưới. Không tự gộp business services thành monolith để giảm process count. Libraries/utilities không mặc định thành service. Danh sách process cụ thể còn được refine qua SWE.1/2.
- Không tạo sub-agent trừ khi user yêu cầu rõ.
- Không ghi credential, SIM secret, certificate private key hoặc Wi-Fi password vào Git/log.
- Không tự thay driver, pinmux, nguồn điện hay firmware thiết bị thật khi chưa rõ setup và tác động.
- Cập nhật tài liệu cùng thay đổi implementation. Dùng ID ổn định và relative Markdown links.
- Task Done cần evidence và review status; không tự ghi user đã review.
- Ghi docs/project/activity-log.md theo phiên/milestone, mục mới ở đầu; không tạo journal/mục cho từng push. Cập nhật mục đang làm nếu cùng phiên. Khi dài, archive theo quý và giữ link. ADR cũ giữ lại, đánh dấu superseded khi thay thế.
- Git commit cục bộ theo thay đổi có ý nghĩa; không tự push/publish. Không đặt Git identity giả cho user.
- Tham chiếu tinh thần ASPICE, không tuyên bố compliance hay capability level.
- Mọi diagram dùng PlantUML source .puml; không dùng Mermaid. Link source từ spec, tránh code trùng.
- User cho phép tạo/sửa commit chưa push trong lúc thảo luận; chỉ push khi chốt nội dung và user xác nhận. Không rewrite commit đã chia sẻ.
- Mỗi đợt push chỉ một commit mới: amend/squash các commit chưa push trước bàn giao. Không amend hoặc force-push lịch sử đã chia sẻ nếu chưa được yêu cầu.
- Trước diagnostic design/code đọc docs/proposals/diagnostic/open-points.md; giải quyết hoặc scope-out rõ các DP liên quan, không dùng unaccepted default làm requirement.
