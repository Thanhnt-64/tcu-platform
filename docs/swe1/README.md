# Software requirements — reading index

Ngày 2026-12-06, user chọn cách viết **mục đích nghiệp vụ → yêu cầu chính xác → giới hạn/xử lý lỗi**, không thêm ví dụ hoặc procedures vào từng requirement. Bắt đầu bằng [cách đọc và thuật ngữ chung](reading-guide.md); mỗi service/contract có phần giải thích vai trò riêng. Các requirements dài được tách thành mục có mã ổn định thay cho một ô bảng nén nhiều ý.

Các tài liệu hiện là engineering drafts đã review theo phạm vi ghi trong từng file, không tự thành baseline hay product Pass. Diagrams dùng PlantUML; source giữ trong repo. Các ảnh chụp/progress public không bắt buộc chỉ vì có internal resource states.

Current implementation map: [SYS→SWE allocation](../sys3/implementation-allocation.md), [diagnostic native design/trace](../swe3/diagnostic-design.md), [core SWE.2](../swe2/core-services-architecture.md), [core SWE.3/ICD](../swe3/core-services-interface-contract.md).7services có executable; Config declaration-only, Lifecycle/Health/Positioning draft. “Proposed/draft” là acceptance status của spec, không nghĩa toàn bộ source chưa tồn tại. [Verification strategy](../verification/strategy.md) và [current reports](../verification/README.md) phân biệt executed/partial/deferred/blocked; historical checkpoints không thay current source.

| Slice | Start here | Companion documents |
|---|---|---|
| ADA | [ADA requirements](ada-requirements.md) | [Diagnostic proposal/agreements](../proposals/diagnostic/architecture.md), [deferred decisions](../proposals/diagnostic/open-points.md) |
| RemoteDiag | [RemoteDiag SRS](remote-diagnostic-requirements.md) | [System parents](../sys2/remote-diagnostic-addendum.md), [MCU ICD](mcu-interface-contract.md), [open decisions](../proposals/diagnostic/open-points.md) |
| Diagnostic local | [Local server SRS](diagnostic-requirements.md) | [DID/DTC catalog and vectors](diagnostic-data-catalog.md), [local review](../verification/local-diagnostic-review.md) |
| MCU communication | [MCU SRS](mcu-requirements.md) | [API ICD](mcu-interface-contract.md), [PN profile](mcu-network-profile.md), [transport profile](mcu-transport-profile.md), [verification](../verification/mcu-verification.md) |
| PowerMgr (proposed) | [PowerMgr SRS](power-manager-requirements.md) | [System parents](../sys2/power-policy-addendum.md), [full three-role discussion](../proposals/power/design-discussion.md), [review](../verification/power-manager-review.md) |
| LifecycleMgr (proposed) | [LifecycleMgr SRS](lifecycle-manager-requirements.md) | [System parents](../sys2/lifecycle-control-addendum.md), [Lifecycle–Power contract](lifecycle-power-contract.md), [public discussion](../proposals/lifecycle/design-discussion.md), [review](../verification/lifecycle-manager-review.md) |
| ConfigMgr (proposed) | [ConfigMgr SRS](configuration-manager-requirements.md) | [System parents](../sys2/configuration-control-addendum.md), [owner contract](configuration-owner-contract.md), [reference catalog](configuration-reference-catalog.md), [public discussion](../proposals/configuration/design-discussion.md), [review](../verification/configuration-manager-review.md) |
| HealthMgr (draft) | [HealthMgr SRS](health-manager-requirements.md) | [Report contract](health-report-contract.md), [platform peer review](../verification/core-platform-services-review.md) |
| Connectivity (draft) | [Connectivity SRS](connectivity-manager-requirements.md) | [Network profile](connectivity-network-profile.md), [platform peer review](../verification/core-platform-services-review.md) |
| VehicleData (draft) | [VehicleData SRS](vehicle-data-requirements.md) | [Signal/CAN fixture profile](vehicle-data-signal-profile.md), [data peer review](../verification/core-data-services-review.md) |
| Positioning/GNSS (draft) | [Positioning SRS](positioning-manager-requirements.md) | [Fix/correction contract](positioning-data-contract.md), [data peer review](../verification/core-data-services-review.md) |

User priority 2026-12-05: hoàn thiện bốn core-service drafts trên trước; **Telemetry, Cloud MQTT, NTRIP và SOME/IP app SWE.1 để sau**. Định nghĩa consumer/sink API và fixture cho core không tự thực hiện app. [Batch integration review](../verification/core-service-drafts.md) giữ phạm vi coverage, findings và planned verification; scenario `NOT RUN` không phải product Pass.

MCU implementation reading order: SRS→ICD→PN/transport→JSON examples→verification cases. Choose architecture/binding/module/thread layout in SWE.2 while preserving these contracts; first run documented kernel capability gates. Shared function signatures/data layout are specified, not a promise every Linux kernel supports all selected socket behavior.

RemoteDiag now has a standalone SWE.1 artifact consolidating reviewed behavior. Cross-package reconciliation/pending continuation policies are still explicitly gated in that spec; file existence does not imply those policies or product tests are complete.
