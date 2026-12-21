# Design discussion — tóm tắt review SYS.2/3

Đây là tóm tắt trao đổi thực tế giữa agents và integrator, không phải transcript nguyên văn hoặc independent industry validation. Mục đích để user học rationale và đọc spec theo vấn đề; quyết định mới vẫn Proposed.

| Câu hỏi / phản biện | Phương án tích hợp | Bài học / giới hạn |
|---|---|---|
| Sample mới lỗi nhưng value cũ hợp lệ thì INVALID nói về cái gì? | Tách value_status và last_input_status; receive age riêng | Trạng thái phải có đối tượng rõ; freshness không chứng minh an toàn mọi nghiệp vụ |
| Consumer đọc snapshot rồi subscribe có mất update không? | Contract đồng bộ snapshot+stream không khoảng mù, boot/revision là candidate mechanism | Nhu cầu là current state đúng, không phải cứ có event là đủ |
| Chia process theo demo hay theo reusable business platform? | User thay proposal 7 process: mỗi platform business service một process; app tách khỏi business, OS/library vẫn giải quyết primitives | Không tự gộp Power/Config/Health hay Diagnostic/RemoteDiag chỉ để giảm process count; budget cần đo lại |
| MQTT PUBACK đã đủ xóa diagnostic result chưa? | Không; PUBACK là broker handoff, result chờ application ack hoặc TTL | Delivery assurance phải nói rõ điểm đến; không gọi là exactly-once execution |
| Đổi route có thực sự làm TCP cũ đổi path không? | Actual virtual dual-WAN topology, source-routed probes; fault old path và bắt packet, app reconnect | Route label hay app log không đủ chứng minh failover |
| Mất caster thì đổi Wi-Fi/cellular? | Endpoint fault khác path fault; route policy dựa probe paths | Phân biệt fault domain tránh ping-pong |
| Config endpoint cập nhật nóng hay restart? | Owner registry: HOT với reconnect/new-jobs-only detail hoặc RESTART_REQUIRED | Event không chứng minh config đã áp dụng; desired/persisted/applied khác nhau |
| Chỉ có simulator thì ECUReset phải reboot simulator? | Không; 0x11 response oracle không reset/session side effects | Không mở rộng scope sang business ECU ngoài system boundary |
| Default timeout/quota có phải yêu cầu user đã chấp thuận? | Ghi derived engineering profile và verification target | Agent tự quyết để draft hoàn chỉnh, không giả nguồn agreement |

## Cách đọc để học

1. SYS.1: mình cần kết quả gì và boundary ở đâu.
2. SYS.2: với từng scenario, input nào dẫn tới output/error/state nào; xác minh ra sao.
3. SYS.3: ai sở hữu state/resource, interface nối ai, lỗi có bị lan không.
4. Verification: requirement có kịch bản kiểm chứng và evidence chưa; hiện product scenarios đều NOT RUN.

Tài liệu này chỉ giữ rationale nổi bật; Git/PR giữ thay đổi chi tiết, ADR riêng sẽ tạo khi baseline quyết định kiến trúc cần giữ lâu dài.
