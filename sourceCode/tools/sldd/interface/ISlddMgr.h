#pragma once
#include "Binder.h"
#include "Types.h"
namespace tcu::sldd {
class ISlddMgr {
  public:
    virtual ~ISlddMgr();
    virtual CommandList ListCommands(const Request&) = 0;
    virtual Result ExecuteCommand(const Request&) = 0;
};
class SlddProxy final : public ipc::rpc::ServiceProxy<ISlddMgr> {
  public:
    using ServiceProxy::ServiceProxy;
    CommandList ListCommands(const Request&) override;
    Result ExecuteCommand(const Request&) override;
};
class SlddStub final : public ipc::rpc::ServiceStub<ISlddMgr> {
  public:
    using ServiceStub::ServiceStub;

  private:
    ipc::rpc::Reply onTransact(ipc::OperationId, const ipc::Bytes&) override;
};
struct SlddApi {
    static constexpr ipc::ServiceId id = 0x1701;
    static constexpr const char* name = "tcu.sldd";
    using Interface = ISlddMgr;
    using Proxy = SlddProxy;
    using Stub = SlddStub;
};
} // namespace tcu::sldd
