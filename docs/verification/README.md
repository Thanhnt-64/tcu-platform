# Verification workspace

Workspace hiện có SYS.2/3 và SWE.1 engineering drafts, planned verification scenarios cùng review artifacts. [Core-service draft index](core-service-drafts.md) liên kết bốn service mới và peer reviews; [SWE.1 reading index](../swe1/README.md) liên kết các package trước đó.

Các checks đã thực hiện chủ yếu là review tài liệu, source/fixture inspection và structural links/IDs/PlantUML checks. Chưa có product test/runtime hoặc evidence phần cứng của TCU; các planned case vẫn NOT RUN. Tài liệu P0 cũ là lịch sử, không phải toàn bộ trạng thái hiện tại.

Evidence sau này cần test ID, requirement, commit/build, môi trường/phần cứng, setup, expected/actual, pass/fail và giới hạn.
Log phải loại credential. Không đánh dấu test Pass nếu mới chuẩn bị procedure.
Validation với user khác verification của developer; ghi reviewer và mức độc lập thực tế.

- [Diagnostic V1 independent evidence](diagnostic-v1-verification.md): separate MCU/RemoteDiag/ADA processes, userspace CAN/ISO-TP simulation, partial/bounds/fault cases; kernel/local Diagnostic và5PARTIAL limitations giữ rõ. Source hashes/reports được lưu trong evidence/.

- [Diagnostic V2](diagnostic-v2-verification.md) và [trace](diagnostic-v2-trace.md): local server, raw auth replay, remaining quotas/expiry/control/shutdown; kernel host runtime giữ BLOCKED riêng.
