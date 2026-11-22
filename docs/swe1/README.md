# Software requirements — reading index

Các tài liệu hiện là engineering drafts đã review theo phạm vi ghi trong từng file, không tự thành baseline hay product Pass. Diagrams dùng PlantUML; source giữ trong repo. Các ảnh chụp/progress public không bắt buộc chỉ vì có internal resource states.

| Slice | Start here | Companion documents |
|---|---|---|
| ADA | [ADA requirements](ada-requirements.md) | [Diagnostic proposal/agreements](../proposals/diagnostic/architecture.md), [deferred decisions](../proposals/diagnostic/open-points.md) |
| Diagnostic local | [Local server SRS](diagnostic-requirements.md) | [DID/DTC catalog and vectors](diagnostic-data-catalog.md), [local review](../verification/local-diagnostic-review.md) |
| MCU communication | [MCU SRS](mcu-requirements.md) | [API ICD](mcu-interface-contract.md), [PN profile](mcu-network-profile.md), [transport profile](mcu-transport-profile.md), [verification](../verification/mcu-verification.md) |

MCU implementation reading order: SRS→ICD→PN/transport→JSON examples→verification cases. Choose architecture/binding/module/thread layout in SWE.2 while preserving these contracts; first run documented kernel capability gates. Shared function signatures/data layout are specified, not a promise every Linux kernel supports all selected socket behavior.

RemoteDiag has agreed behavior and MCU-bound contracts in the diagnostic proposal, but its separate full SWE.1 allocation and cross-package reconciliation remain distinct tasks; don't label them complete just because MCU SRS exists.
