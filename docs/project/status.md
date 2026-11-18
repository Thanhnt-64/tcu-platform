# Project status

Cập nhật: 2026-11-18, Asia/Saigon.

- Giai đoạn: SYS.1 scope đã trao đổi; theo user tập trung hoàn thiện SYS.2/3. Không tuyên bố process ASPICE assessment hoàn tất hoặc P0/P1 baseline tự động.
- Branch: project-setup; integration master; remote origin Thanhnt-64/tcu-platform.
- User ủy quyền agents tự phân tích/chọn chi tiết và thảo luận để hoàn thiện SYS.2/3; không yêu cầu hỏi từng business nhỏ. Decisions mới ghi derived defaults, không giả user đã review từng con số.
- Bộ draft local: [SYS.1](../sys1/stakeholder-requirements.md), [SYS.2 package](../sys2/README.md), [SYS.3 architecture](../sys3/system-architecture.md).
- 117 system requirements; SYS.3 có 6 PlantUML, cộng 2 source lịch sử. Process allocation 7 candidates là SWE.2 proposal, không thay đồng ý về boundary.
- Không có implementation/product test evidence. Engineering targets cần feasibility/measurements trên Ubuntu/BBB. Chưa có release/tag baseline.
- Git: tiếp tục commit local, chưa push những thay đổi sau lần handoff PR #1. Không merge master; không rewrite lịch sử đã push.

## Tiếp theo

1. Review gói SYS.2/3 và decision rationale để user học; chỉnh draft theo phản hồi.
2. Khi user yêu cầu, gộp/dọn các commit chưa push, cập nhật PR #1; approval merge là bước riêng.
3. Trước implementation: inventory Ubuntu/kernel, xác minh namespaces/SocketCAN/ISO-TP và resource feasibility; chốt SWE.1/2/interface schemas theo increment.

Open points còn cần dữ liệu thực: Ubuntu version/kernel, access/debug và capacity. Không dùng chúng làm lý do bỏ trống business spec. Xem [review/evidence plan](../verification/sys2-sys3-review.md) và [backlog](backlog.md).
