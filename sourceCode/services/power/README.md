# Power service

Quản lý nguồn/ignition chuẩn, quality/origin, parking epoch, finite hold và advisory idle eligibility. Process riêng `power-service`, native typed [IPowerMgr](interface/IPowerMgr.h) có [Proxy/Stub.cpp](interface/IPowerMgr.cpp), fixture và reverse listener riêng.

[Build/demo/source guide](../../core-services.md), [SWE.1](../../../docs/swe1/power-manager-requirements.md), [SWE.2](../../../docs/swe2/core-services-architecture.md), [SWE.3](../../../docs/swe3/core-services-detailed-design.md), [test/trace/gaps](../../../docs/verification/core-services-verification.md).

Không physical sleep/power-off, live Config/Lifecycle/Health integration hoặc target acceptance trong increment này. Numeric defaults là engineering profile chờ review.
