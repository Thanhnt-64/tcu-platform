# ADR-001 — Reusable automotive business platform

Ngày: 2026-11-18. Direction accepted by User trong hội thoại; deployment/API details Proposed, chưa baseline. Source: user yêu cầu sửa SYS.3 trước phiên SWE.1.

## Context

Kiến trúc trước gom capability vào 7 process theo luồng demo. User muốn platform business dùng lại được, app ở tầng trên scale linh hoạt, adaptation/driver giả lập ở dưới. Việc gom Power/Health/Configuration hay Diagnostic/RemoteDiag làm mờ ranh giới học và reuse.

## Decision

- Mỗi platform business service là một process độc lập, sở hữu business state và API/event của mình.
- App phụ thuộc platform contracts; platform không phụ thuộc MQTT/NTRIP/cloud app cụ thể.
- Diagnostic service sở hữu UDS execution/session/transport; RemoteDiag là platform service riêng sở hữu workflow/job/dedup/result.
- Positioning cung cấp fix và correction-sink API; NTRIP app sở hữu caster protocol/session.
- Hardware adaptation/simulation ở tầng dưới; library logging/storage/IPC/parser không tự biến thành daemon.
- Tham khảo tư duy AAOS/AUTOSAR Adaptive và CommonAPI; không tuyên bố tương thích hoặc bắt buộc dùng toàn bộ framework.

## Alternatives và consequences

Proposal 7 process được thay thế, giữ trong Git history. Không chọn số lượng process chỉ để khớp 15 khối cũ. Candidate cụ thể xem [SYS.3](../../sys3/system-architecture.md) và [catalog](../../sys3/service-catalog.md).
Tách process tăng chi phí IPC và tài nguyên; tổng budget SYS.2 phải đo lại trên BBB, không tự coi feasible. CommonAPI/SOME-IP/D-Bus/Unix socket binding và schema cụ thể còn thuộc SWE.2.

## Review boundary

User đồng ý nguyên tắc phân tầng/process trên; chưa review từng API, candidate service list hoặc resource allocation. Handoff tiếp theo: SWE.1 theo business owner, không implementation trước requirement allocation.

## Refinement — 2026-12-05

Phần lựa chọn IPC còn mở bên trên được refine bởi [ADR-002](ADR-002-reuse-socketdesignservice-ipc.md): User chọn tái sử dụng SocketDesignService. Nguyên tắc phân tầng và business service/process của ADR-001 giữ nguyên; exact binding/profile và evidence vẫn cần SWE.2/integration review.
