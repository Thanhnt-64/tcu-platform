#pragma once

#include "IADAMgr.h"
#include "Looper.h"
#include <memory>
#include <mutex>
#include <thread>

namespace tcu::ada::service {
class ADAInputMgr;
struct PeerDisconnectedEvent;
struct ConfigurationChangedEvent;
class ADAMgr final : public IADAMgr {
  public:
    static std::shared_ptr<ADAMgr> create(ipc::rpc::Binder);
    explicit ADAMgr(ipc::rpc::Binder);
    ~ADAMgr() override;
    ADAMgr(const ADAMgr&) = delete;
    ADAMgr& operator=(const ADAMgr&) = delete;
    ADAMgr(ADAMgr&&) = delete;
    ADAMgr& operator=(ADAMgr&&) = delete;
    void Run();
    Result Execute(const Request&) override;
  private:
    friend class ADAInputMgr;
    void HandlePeerDisconnected(const PeerDisconnectedEvent&);
    void HandleConfigurationChanged(const ConfigurationChangedEvent&);
    void Stop();
    ipc::rpc::Binder binder_;
    Looper main_looper_;
    std::unique_ptr<ADAInputMgr> input_mgr_;
    std::once_flag stop_once_;
    std::thread main_thread_;
};
} // namespace tcu::ada::service
