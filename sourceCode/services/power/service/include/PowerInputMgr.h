#pragma once
#include "Handler.h"
#include "ProtocolMessage.h"
#include <mutex>
#include <set>
namespace tcu::power::service {
class PowerMgr;
class PowerInputMgr final : public Handler {
  public:
    PowerInputMgr(Looper&, PowerMgr&);
    void OnPeerDisconnected(ipc::EndpointId);
    void Deactivate();

  private:
    void handleMessage(const Message&) override;
    PowerMgr& owner_;
    std::mutex mutex_;
    std::set<ipc::EndpointId> pending_;
    bool scheduled_ = false, overflow_ = false, stopped_ = false;
};
} // namespace tcu::power::service
