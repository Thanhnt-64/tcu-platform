# SWE.3 — ConfigMgr detailed design và declaration skeleton

Ngày: 2026-12-07, Asia/Saigon. User yêu cầu định nghĩa đầy đủ khung ConfigMgr trước: class, function, data types và luồng gọi; business trong từng function triển khai dần sau. Phạm vi hiện tại là ConfigMgr, không tự mở SWE.3 cho các service/app khác.

- [Detailed design ConfigMgr](configuration-manager-detailed-design.md): units, APIs, ownership, execution, flows, implementation backlog và traceability.
- [Function contracts](configuration-function-contracts.md): pre/postconditions, outputs/effects, errors và execution cho từng function group.
- [Review/traceability/evidence](../verification/configuration-swe3-review.md): 36 requirement-to-unit rows, self-review và giới hạn kiểm chứng.
- [Public IConfigMgr](../../interfaces/configuration/include/tcu/config/IConfigMgr.hpp), [callback](../../interfaces/configuration/include/tcu/config/IConfigListenMgr.hpp) và [data types](../../interfaces/configuration/include/tcu/config/Types.hpp).
- [Root ConfigMgr](../../services/configuration/include/tcu/config/service/ConfigMgr.hpp) và [hướng dẫn kiểm tra skeleton](../../services/configuration/README.md).
- Đầu vào: [SWE.2 working draft](../swe2/configuration-manager-architecture.md), [SWE.1](../swe1/configuration-manager-requirements.md), [owner contract](../swe1/configuration-owner-contract.md), [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md).

Status: Draft / declaration-only construction. Các nontrivial function chỉ có declaration, chưa business bodies, runtime process hoặc IPC/storage integration. User yêu cầu hoàn thiện/push full spec ngày 2026-12-07; package hiện gồm field/state contracts, diagrams linked từ SDD, unit trace và evidence. Có kiểm tra C++17 declarations/PlantUML syntax; chưa functional unit tests SWE.4 hoặc integration SWE.5.
