# Diagram conventions

User chọn PlantUML cho mọi diagram ngày 2026-11-17. Source of truth là file .puml trong repo; Markdown liên kết tới source để không nhân bản code.

- Mỗi source dùng @startuml / @enduml; ghi rõ Proposed khi nội dung chưa accepted.
- Sửa diagram cùng spec liên quan. Diagram không tự xác nhận process boundary.
- GitHub không tự render PlantUML như Mermaid. Xem bằng PlantUML local hoặc editor extension có local renderer.
- Ví dụ từ repo root, sau khi cài PlantUML và dependencies phù hợp: `plantuml -tsvg docs/architecture/diagrams/*.puml`.
- SVG/PNG là output dẫn xuất, không thay source. Tránh gửi tài liệu repo private tới public renderer.

Sources: [overview](system-overview.puml), [telemetry sequence](UC-TEL-001-sequence.puml).
