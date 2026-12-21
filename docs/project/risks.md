# Risks & assumptions

| ID | Rủi ro / giả định | Impact | Giảm thiểu / next action | Owner / state |
|---|---|---|---|---|
| R-001 | Modem/driver/nguồn không phù hợp BBB | Cellular không khả thi như dự kiến | Inventory + thử độc lập trước tích hợp | User + Assistant / Open |
| R-002 | 512 MB RAM và nhiều daemon gây áp lực tài nguyên | OOM, latency, khó debug | Đo RSS/CPU/thread/queue từ increment đầu; chưa chốt 15 process | Assistant / Open |
| R-003 | Scope quá rộng so với thời gian học | Nhiều module dang dở | Vertical increments và giới hạn WIP | Cả hai / Open |
| R-004 | Mất nguồn khi ghi hoặc queue đầy | Mất/corrupt dữ liệu | Định nghĩa durability/quota, fault tests | Assistant / Open |
| R-005 | NTRIP có stream nhưng receiver không hỗ trợ correction phù hợp | Không đạt RTK dù network tốt | Xác minh receiver/RTCM; dùng sink giả lập khi cần | User + Assistant / Open |
| R-006 | Tài liệu/process quá nặng | Ít thời gian thực hành | Tài liệu ngắn có người dùng rõ, review mỗi milestone | Cả hai / Open |
| A-001 | User sở hữu BBB và đã thử free caster | Chỉ xác nhận từ hội thoại; chưa biết setup hiện tại | Xác minh Q-001/002; caster availability chưa test | User / Unverified details |
