# Working agreement

- Đọc README, docs/project/status.md, workflow.md, backlog.md và câu hỏi mở đầu phiên.
- Trao đổi bằng tiếng Việt; giữ thuật ngữ kỹ thuật khi hữu ích.
- User và assistant cộng tác ở nhiều vai trò. Ghi đúng ai đề xuất, ai review; self-review không phải independent review.
- Không coi phương án assistant từng đề xuất là quyết định user đã chấp thuận.
- Hỏi khi thiếu thông tin làm thay đổi scope, phần cứng, chi phí hoặc quyết định khó đảo ngược. Tiếp tục công việc độc lập không bị chặn.
- Chưa chốt 15 service/process. Tách process dựa trên ownership, lifecycle, failure isolation và phép đo.
- Không tạo sub-agent trừ khi user yêu cầu rõ.
- Không ghi credential, SIM secret, certificate private key hoặc Wi-Fi password vào Git/log.
- Không tự thay driver, pinmux, nguồn điện hay firmware thiết bị thật khi chưa rõ setup và tác động.
- Cập nhật tài liệu cùng thay đổi implementation. Dùng ID ổn định và relative Markdown links.
- Task Done cần evidence và review status; không tự ghi user đã review.
- Journal ghi append theo phiên; ADR cũ giữ lại và đánh dấu superseded khi thay thế.
- Git commit cục bộ theo thay đổi có ý nghĩa; không tự push/publish. Không đặt Git identity giả cho user.
- Tham chiếu tinh thần ASPICE, không tuyên bố compliance hay capability level.
- Mọi diagram dùng PlantUML source .puml; không dùng Mermaid. Link source từ spec, tránh code trùng.
