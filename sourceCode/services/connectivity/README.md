# Connectivity service

Internal IPC hiện hành không dùng Auth/HMAC/credential/role ACL theo user. [Profile](../../../docs/architecture/internal-ipc-profile.md) giữ native-session ownership và business guards; rebuild clients/services cùng nhau. Các report lịch sử bên dưới chỉ áp dụng revision được ghi.

Quản lý path readiness/probes, Wi-Fi-first/fallback/recovery, finite override và một route writer. Process riêng `connectivity-service`, native typed [IConnectivityMgr](interface/IConnectivityMgr.h) có [Proxy/Stub.cpp](interface/IConnectivityMgr.cpp), fixture và reverse listener.

[Build/demo/Linux host test](../../core-services.md), [SWE.1](../../../docs/swe1/connectivity-manager-requirements.md), [SWE.2](../../../docs/swe2/core-services-architecture.md), [SWE.3](../../../docs/swe3/core-services-detailed-design.md), [test/trace/gaps](../../../docs/verification/core-services-verification.md).

Backend `fixture` chỉ công bố simulated effect; `linux` chỉ thay owned route trong pinned isolated namespace. Cloud actual Linux acceptance BLOCKED do capability. Không modem/RF thật; durable preference đợi ConfigMgr runtime, không fake apply success.
