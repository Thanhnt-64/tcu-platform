#pragma once

#include "Binder.h"
#include "Types.h"

namespace tcu::remotediag {
class IRemoteDiagMgr {
  public:
    virtual ~IRemoteDiagMgr();
    virtual ExecutionResult Execute(const ExecutionRequest&) = 0;
    virtual ExecutionResult ContinueReceive(const ReceiveRequest&) = 0;
    virtual ExecutionResult Cancel(const ControlRequest&) = 0;
    virtual ExecutionResult Close(const ControlRequest&) = 0;
};
enum class Operation : ipc::OperationId { Execute = 1, ContinueReceive = 2, Cancel = 3, Close = 4 };
class RemoteDiagProxy final : public ipc::rpc::ServiceProxy<IRemoteDiagMgr> {
  public:
    using ServiceProxy::ServiceProxy;
    ExecutionResult Execute(const ExecutionRequest&) override;
    ExecutionResult ContinueReceive(const ReceiveRequest&) override;
    ExecutionResult Cancel(const ControlRequest&) override;
    ExecutionResult Close(const ControlRequest&) override;
};
class RemoteDiagStub final : public ipc::rpc::ServiceStub<IRemoteDiagMgr> {
  public:
    using ServiceStub::ServiceStub;

  private:
    ipc::rpc::Reply onTransact(ipc::OperationId, const ipc::Bytes&) override;
};
struct RemoteDiagApi {
    static constexpr ipc::ServiceId id = 0x1001;
    static constexpr const char* name = "tcu.remotediag";
    using Interface = IRemoteDiagMgr;
    using Proxy = RemoteDiagProxy;
    using Stub = RemoteDiagStub;
};
} // namespace tcu::remotediag
