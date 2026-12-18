#pragma once

#include "Handler.h"
#include "ProtocolMessage.h"
#include <mutex>
#include <set>

namespace tcu::remotediag::service {
class RemoteDiagMgr;
struct PeerDisconnectedEvent {
    ipc::EndpointId peer;
};
// External peer loss is coalesced on MainLooper. Synchronous service replies
// stay on their calling worker and never become synthetic input events.
class RemoteDiagInputMgr final : public Handler {
  public:
    RemoteDiagInputMgr(Looper&, RemoteDiagMgr&);
    void OnPeerDisconnected(const PeerDisconnectedEvent&);
    void Deactivate();

  private:
    void handleMessage(const Message&) override;
    RemoteDiagMgr& owner_;
    std::mutex mutex_;
    std::set<ipc::EndpointId> peers_;
    bool scheduled_ = false, overflow_ = false, stopped_ = false;
};
} // namespace tcu::remotediag::service
