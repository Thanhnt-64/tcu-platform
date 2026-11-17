# Backlog

| ID | Task / acceptance criteria | Owner | Ưu tiên | State | Dependency / evidence |
|---|---|---|---|---|---|
| TASK-001 | Tạo bộ P0 draft có link và status nhất quán | Assistant | P0 | Done | Các file trong commit khởi tạo; self-check, chưa user review |
| TASK-002 | Review charter/workflow, ghi accepted hoặc sửa và câu hỏi còn mở | User + Assistant | P0 | In review | TASK-001; chưa có review user |
| TASK-003 | Draft use case Vehicle → Cloud gồm normal/offline/recovery, acceptance criteria review được | Assistant + User | P1 | Todo | Có thể draft trước; chốt sau TASK-002 |
| TASK-004 | Ghi hardware/OS inventory và kế hoạch kiểm chứng từng interface | User + Assistant | P1 | Blocked | Q-001, Q-002 |
| TASK-005 | Chốt quality scenarios và resource budgets cho increment đầu | User + Assistant | P1 | Todo | TASK-003, TASK-004 |
| TASK-006 | Phân tích ownership/process và contracts theo use case | Assistant + User | P1 | Todo | TASK-003, TASK-005 |
| TASK-007 | Thiết lập remote nếu user cung cấp repo/đích và yêu cầu đồng bộ | User + Assistant | P2 | Blocked | Origin đã cấu hình; GitHub connector trả 404, cần xác minh repo access và thống nhất branch |

P0/P1/P2 ở cột ưu tiên nghĩa là cao/tiếp theo/để sau. Acceptance completion chưa được suy ra từ tiến độ viết code.
