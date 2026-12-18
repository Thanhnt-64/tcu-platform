#pragma once

#include "IRemoteDiagMgr.h"
#include "Looper.h"
#include <memory>
#include <thread>

namespace tcu::remotediag::service {
class RemoteDiagInputMgr;
struct PeerDisconnectedEvent;
class RemoteDiagMgr final : public IRemoteDiagMgr {
  public:
    static std::shared_ptr<RemoteDiagMgr> create(ipc::rpc::Binder);
    explicit RemoteDiagMgr(ipc::rpc::Binder);
    ~RemoteDiagMgr() override;
    ExecutionResult Execute(const ExecutionRequest&) override;
    ExecutionResult ContinueReceive(const ReceiveRequest&) override;
    ExecutionResult Cancel(const ControlRequest&) override;
    ExecutionResult Close(const ControlRequest&) override;
    void Stop();

  private:
    friend class RemoteDiagInputMgr;
    void HandlePeerDisconnected(const PeerDisconnectedEvent&);
    struct Impl;
    std::unique_ptr<Impl> impl_;
    Looper main_looper_;
    std::unique_ptr<RemoteDiagInputMgr> input_mgr_;
    std::thread main_thread_;
};
} // namespace tcu::remotediag::service
