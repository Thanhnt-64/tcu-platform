#pragma once

#include "IRemoteDiagMgr.h"
#include "Looper.h"
#include <memory>
#include <mutex>
#include <thread>

namespace tcu::remotediag::service {
class RemoteDiagInputMgr;
struct PeerDisconnectedEvent;
struct ConfigurationChangedEvent;

class RemoteDiagMgr final : public IRemoteDiagMgr {
  public:
    static std::shared_ptr<RemoteDiagMgr> create(ipc::rpc::Binder);
    explicit RemoteDiagMgr(ipc::rpc::Binder);
    ~RemoteDiagMgr() override;
    RemoteDiagMgr(const RemoteDiagMgr&) = delete;
    RemoteDiagMgr& operator=(const RemoteDiagMgr&) = delete;
    RemoteDiagMgr(RemoteDiagMgr&&) = delete;
    RemoteDiagMgr& operator=(RemoteDiagMgr&&) = delete;

    // Owner-thread review bootstrap, called after publish by runService.
    void Run();

    // Called on binderSocket's service executor, not MainLooper.
    ExecutionResult Execute(const ExecutionRequest&) override;
    ExecutionResult ContinueReceive(const ReceiveRequest&) override;
    CancelResult Cancel(const CancelRequest&) override;

  private:
    friend class RemoteDiagInputMgr;
    void HandlePeerDisconnected(const PeerDisconnectedEvent&);
    void HandleConfigurationChanged(const ConfigurationChangedEvent&);
    void Stop();
    ipc::rpc::Binder binder_;
    Looper main_looper_;
    std::unique_ptr<RemoteDiagInputMgr> input_mgr_;
    std::once_flag stop_once_;
    // Last member: start only after all Handler targets exist.
    std::thread main_thread_;
};
} // namespace tcu::remotediag::service
