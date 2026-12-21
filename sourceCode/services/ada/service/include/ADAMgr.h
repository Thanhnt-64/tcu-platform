#pragma once

#include "IADAMgr.h"
#include "Looper.h"
#include <memory>
#include <thread>

namespace tcu::ada::service {
class ADAInputMgr;
struct PeerDisconnectedEvent;
class ADAMgr final : public IADAMgr {
  public:
    static std::shared_ptr<ADAMgr> create(ipc::rpc::Binder);
    explicit ADAMgr(ipc::rpc::Binder);
    ~ADAMgr() override;
    Result Execute(const Request&) override;
    Stats GetStats(const StatsRequest&) override;
    void Stop();

  private:
    friend class ADAInputMgr;
    void HandlePeerDisconnected(const PeerDisconnectedEvent&);
    struct Impl;
    std::unique_ptr<Impl> impl_;
    Looper main_looper_;
    std::unique_ptr<ADAInputMgr> input_mgr_;
    std::thread main_thread_;
};
} // namespace tcu::ada::service
