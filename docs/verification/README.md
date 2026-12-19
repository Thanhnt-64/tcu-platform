# Verification workspace

Workspace có requirements/design/planned cases và executed software evidence. Bắt đầu tại [verification strategy](strategy.md), [SYS→SWE allocation](../sys3/implementation-allocation.md) và [SWE.1 index](../swe1/README.md). [Core-service draft review](core-service-drafts.md) giữ historical spec review, không là current test report.

[Current SLDD/plain internal IPC evidence](sldd-verification.md) cập nhật user change bỏ internal Auth. Các report sau giữ history của authenticated revisions, không chứng minh plain profile mới.

Previous reports: [diagnostic native correction](ipc-correction-verification.md) +[trace](ipc-correction-trace.md) tại a6c1095, [Power/Connectivity/VehicleData](core-services-verification.md) tại9d6f645. Có unit/sanitizer/native integration/fault/expiry assertions trong declared profiles; kernel/Linux actual acceptance bị BLOCKED trên Cloud, target Ubuntu/BBB/system campaigns chưa complete. Report PASS có exact scope, không tự Verified toàn requirement. P0/V1/V2 reports là historical theo revision.

Evidence sau này cần test ID, requirement, commit/build, môi trường/phần cứng, setup, expected/actual, pass/fail và giới hạn.
Log phải loại credential. Không đánh dấu test Pass nếu mới chuẩn bị procedure.
Validation với user khác verification của developer; ghi reviewer và mức độc lập thực tế.

- [Diagnostic V1 independent evidence](diagnostic-v1-verification.md): separate MCU/RemoteDiag/ADA processes, userspace CAN/ISO-TP simulation, partial/bounds/fault cases; kernel/local Diagnostic và5PARTIAL limitations giữ rõ. Source hashes/reports được lưu trong evidence/.

- [Diagnostic V2](diagnostic-v2-verification.md) và [trace](diagnostic-v2-trace.md): local server, raw auth replay, remaining quotas/expiry/control/shutdown; kernel host runtime giữ BLOCKED riêng.
