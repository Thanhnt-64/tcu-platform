#pragma once
#include "Handler.h"
#include "ProtocolMessage.h"
#include <mutex>
#include <set>
namespace tcu::connectivity::service {
class ConnectivityMgr;
class ConnectivityInputMgr final : public Handler {
  public:
    ConnectivityInputMgr(Looper&, ConnectivityMgr&);
    void OnPeerDisconnected(ipc::EndpointId);
    void Deactivate();

  private:
    void handleMessage(const Message&) override;
    ConnectivityMgr& owner_;
    std::mutex mutex_;
    std::set<ipc::EndpointId> pending_;
    bool scheduled_ = false, overflow_ = false, stopped_ = false;
};
} // namespace tcu::connectivity::service
