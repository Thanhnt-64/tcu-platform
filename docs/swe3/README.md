# SWE.3 — Detailed design index

Current additions: [Diagnostic hiện hành](diagnostic-design.md) và [Power / Connectivity / VehicleData units/contracts](core-services-detailed-design.md). [Core verification/trace](../verification/core-services-verification.md) và [source guide](../../sourceCode/core-services.md) phân biệt code/test/gaps. Nội dung ConfigMgr dưới đây giữ scope declaration-only, không giới hạn các task mới user đã giao.

- [Core native ICD](core-services-interface-contract.md): API IDs/methods, DTO/timing/roles/errors, immutable mutation retry và observation consumer contract.
- [SYS→SWE allocation](../sys3/implementation-allocation.md) và [verification strategy](../verification/strategy.md): parent trace/current object/planned verification, chưa full-SWE acceptance.

## ConfigMgr — declaration-only package

Ngày: 2026-12-07, Asia/Saigon. User yêu cầu định nghĩa đầy đủ khung ConfigMgr trước: class, function, data types và luồng gọi; business trong từng function triển khai dần sau. Phạm vi hiện tại là ConfigMgr, không tự mở SWE.3 cho các service/app khác.

- [Detailed design ConfigMgr](configuration-manager-detailed-design.md): units, APIs, ownership, execution, flows, implementation backlog và traceability.
- [Function contracts](configuration-function-contracts.md): pre/postconditions, outputs/effects, errors và execution cho từng function group.
- [Review/traceability/evidence](../verification/configuration-swe3-review.md): 36 requirement-to-unit rows, self-review và giới hạn kiểm chứng.
- [Public IConfigMgr](../../sourceCode/services/configuration/interface/IConfigMgr.hpp), [callback](../../sourceCode/services/configuration/interface/IConfigListenMgr.hpp) và [data types](../../sourceCode/services/configuration/interface/Types.hpp).
- [Root ConfigMgr](../../sourceCode/services/configuration/service/include/ConfigMgr.hpp) và [hướng dẫn kiểm tra skeleton](../../sourceCode/services/configuration/service/README.md).
- Đầu vào: [SWE.2 working draft](../swe2/configuration-manager-architecture.md), [SWE.1](../swe1/configuration-manager-requirements.md), [owner contract](../swe1/configuration-owner-contract.md), [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md).

Status: Draft / declaration-only construction. Các nontrivial function chỉ có declaration, chưa business bodies, runtime process hoặc IPC/storage integration. User yêu cầu hoàn thiện/push full spec ngày 2026-12-07; package hiện gồm field/state contracts, diagrams linked từ SDD, unit trace và evidence. Có kiểm tra C++17 declarations/PlantUML syntax; chưa functional unit tests SWE.4 hoặc integration SWE.5.

Source layout cập nhật theo user 2026-12-14: ConfigMgr gom dưới sourceCode/services/configuration/{interface,service}, IPC source checkout branch dev ở sourceCode/binderSocket. Xem [source guide](../../sourceCode/README.md). Namespace/signatures và business scope không đổi; common implementation template làm khi bắt đầu service cụ thể đầu tiên.

Refinement theo screenshot: public headers trực tiếp `interface/*.hpp`, private headers `service/include/*.hpp`, implementation `service/src/*.cpp`. Include directives được rút gọn theo tên file, không lặp namespace bằng nhiều tầng folder; Make include paths và source/spec links dùng layout này.

- [Diagnostic V1 increment](diagnostic-v1-design.md): implementation allocation, selected policies/timers, native binder adaptation, sequence và explicit gaps. Engineering working design, chưa baseline hoặc whole-spec verification.

- [Diagnostic V2 historical design](diagnostic-v2-design.md): original local server/SQLite/kernel increment. Current native/binary persistence thay ở [design hiện hành](diagnostic-design.md); không implement theo superseded SQLite/runtime hoặc giữ source V1/V2 song song.
