# VehicleData service

Internal IPC hiện hành không dùng Auth/HMAC/credential/role ACL theo user. [Profile](../../../docs/architecture/internal-ipc-profile.md) giữ native-session ownership và business guards; rebuild clients/services cùng nhau. Các report lịch sử bên dưới chỉ áp dụng revision được ghi.

Decode simulated CAN speed/fuel, giữ last-valid/quality/freshness và coherent snapshots. Ignition là read-only projection từ Power qua public typed Proxy. Process riêng `vehicle-data-service`, [IVehicleDataMgr](interface/IVehicleDataMgr.h) có [Proxy/Stub.cpp](interface/IVehicleDataMgr.cpp), fixture và reverse listener.

[Build/demo/source guide](../../core-services.md), [SWE.1](../../../docs/swe1/vehicle-data-requirements.md), [SWE.2](../../../docs/swe2/core-services-architecture.md), [SWE.3](../../../docs/swe3/core-services-detailed-design.md), [test/trace/gaps](../../../docs/verification/core-services-verification.md).

CAN frame input hiện qua authenticated IPC fixture, chưa SocketCAN ingest. Missing Power bỏ current authority nhưng giữ last-known, không chặn local signal API. Live configuration/Health integration và Ubuntu/BBB acceptance chưa có.
