#pragma once

#include "Binder.h"
#include "Types.h"

namespace tcu::ada {
class IADAMgr {
  public:
    virtual ~IADAMgr();
    virtual Result Execute(const Request&) = 0;
    virtual Stats GetStats(const StatsRequest&) = 0;
};
enum class Operation : ipc::OperationId { Execute = 1, GetStats = 2 };
class ADAProxy final : public ipc::rpc::ServiceProxy<IADAMgr> {
  public:
    using ServiceProxy::ServiceProxy;
    Result Execute(const Request&) override;
    Stats GetStats(const StatsRequest&) override;
};
class ADAStub final : public ipc::rpc::ServiceStub<IADAMgr> {
  public:
    using ServiceStub::ServiceStub;

  private:
    ipc::rpc::Reply onTransact(ipc::OperationId, const ipc::Bytes&) override;
};
struct ADAApi {
    static constexpr ipc::ServiceId id = 0x1101;
    static constexpr const char* name = "tcu.ada";
    using Interface = IADAMgr;
    using Proxy = ADAProxy;
    using Stub = ADAStub;
};
} // namespace tcu::ada
