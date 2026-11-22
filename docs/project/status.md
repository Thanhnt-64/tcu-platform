# Project status

Cập nhật: 2026-11-22, Asia/Saigon.

- Giai đoạn: SYS.1 scope đã trao đổi; theo user tập trung hoàn thiện SYS.2/3. Không tuyên bố process ASPICE assessment hoàn tất hoặc P0/P1 baseline tự động.
- Branch: project-setup; integration master; remote origin Thanhnt-64/tcu-platform.
- User ủy quyền agents tự phân tích/chọn chi tiết và thảo luận để hoàn thiện SYS.2/3; không yêu cầu hỏi từng business nhỏ. Decisions mới ghi derived defaults, không giả user đã review từng con số.
- Bộ draft local: [SYS.1](../sys1/stakeholder-requirements.md), [SYS.2 package](../sys2/README.md), [SYS.3 architecture](../sys3/system-architecture.md).
- SYS.2 giữ 117 system requirements. SYS.3 đã chuyển theo direction user sang reusable business platform, mỗi service một process; allocation cũ 7 process bị thay thế. Danh sách đề xuất hiện tại: 9 platform services và 4 app processes; chưa baseline từng API.
- Không có implementation/product test evidence. Engineering targets cần feasibility/measurements trên Ubuntu/BBB. Chưa có release/tag baseline.
- Git: c258536 đã push theo yêu cầu user; đợt sửa SYS.3 hiện tại chỉ một commit local chưa push. Không merge master, không rewrite commit đã chia sẻ.

## Bàn giao phiên tiếp theo — SWE.1

1. Đọc [SYS.3](../sys3/system-architecture.md), [service catalog](../sys3/service-catalog.md), [ADR-001](../architecture/decisions/ADR-001-reusable-business-platform.md) và [next-session](next-session.md).
2. Phân tích SWE.1 theo từng owner: software requirements và API behavior, trace SYS.2 → service → SWE requirement; không viết lại nguyên SYS.2 để tạo tài liệu trùng.
3. Tạm để IPC binding/IDL, class/thread/unit cụ thể cho SWE.2; CommonAPI là hướng tham khảo, không mandate. Xác minh feasibility Ubuntu/kernel và tổng resource trước acceptance implementation.

Open points cần dữ liệu thực: Ubuntu version/kernel, access/debug, capacity. Product tests chưa chạy. Mỗi đợt push mới một commit; chỉ push/merge khi user yêu cầu.

## Diagnostic scope clarification — 2026-11-21

User chốt SYS.3 direction cũ đủ để sang SWE.1, sau đó làm rõ diagnostic boundary: CLI only, ADA (Abstract Diagnostic Access) validates req/resp; RemoteDiag routes local Diagnostic UDS server hoặc MCU ISO-TP/CAN tới external responders. Đang review [proposal](../proposals/diagnostic/architecture.md) có physical/functional flows, APIs và3 PlantUML sources. Proposal mới supersedes ý nghĩa Diagnostic-client/RemoteDiag-cloud-job khi accepted; chưa tự đổi117 requirement IDs hoặc catalogue thành baseline mới. Không push/merge.

## UDS reference source

User supplied ISO14229-1:2013 PDF. [Targeted source review](../references/iso14229-1-2013-review.md) verified session/TesterPresent clauses; not full conformance. PDF/extracted text outside repo; only derived notes committed. Corrected blanket keepalive prohibition and universal2s claim. ADA direct MCU partial-network API and configurable RemoteDiag timer execution recorded in proposal.

Diagnostic deferred decisions: [DP-001..013](../proposals/diagnostic/open-points.md). Trước design/code từng slice, kiểm tra gate tương ứng; chưa dùng proposal queue/session/functional defaults như agreement. Next: request lifecycle và error catalogue trên chat trước, chưa triển khai session manager.

SWE.1 đang thực hiện: [ADA draft](../swe1/ada-requirements.md),13 yêu cầu derived từ agreement; row-level DP gates, SYS.2 diagnostic impact reconciliation chưa đóng. Next review ADA table trên chat, rồi RemoteDiag/Diagnostic/MCU allocation; không implementation trước gates.

RemoteDiag review22/11: sync API chain và MCU correlation theo proposal§15, timer contracts tách biệt; DP-014 mới. RD requirements đang thảo luận, chưa coi bảng chat là accepted toàn bộ.

Local Diagnostic draft complete: [SWE.1](../swe1/diagnostic-requirements.md), [DID/DTC catalog +golden vectors](../swe1/diagnostic-data-catalog.md), [SYS-LD allocation](../sys2/local-diagnostic-addendum.md).26software requirements +20data rules; default-only22/19(01/02/03)/2C(01/03); DP016/017 now specified/reviewed, no product implementation claim.

## MCU-SIM-1 detailed spec complete for review

User ủy quyền root+agents hoàn thiện MCU: [SRS](../swe1/mcu-requirements.md), [API/record ICD](../swe1/mcu-interface-contract.md), [PN](../swe1/mcu-network-profile.md), [CAN/ISO-TP](../swe1/mcu-transport-profile.md), [verification](../verification/mcu-verification.md).74software requirements, originalJSONconfig/vectors,3PlantUMLsources. Business/interface decisions chosen and reviewed, not runtimeverified. Next implementation work is MCU SWE.2/capability gates; parentSYS-MCU addendum separates this slice from broader olddiagnosticcatalog. One local commit after060a6eb, no push/merge until requested.
