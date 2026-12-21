#include "RemoteDiagInputMgr.h"
#include "RemoteDiagMgr.h"

namespace tcu::remotediag::service {
RemoteDiagInputMgr::RemoteDiagInputMgr(Looper& looper, RemoteDiagMgr& owner)
    : Handler(looper), owner_(owner) {
}
void RemoteDiagInputMgr::OnPeerDisconnected(const PeerDisconnectedEvent& event) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (stopped_)
        return;
    if (peers_.size() < 64)
        peers_.insert(event.peer);
    else
        overflow_ = true;
    if (!scheduled_) {
        sendMessage(1);
        scheduled_ = true;
    }
}
void RemoteDiagInputMgr::Deactivate() {
    std::lock_guard<std::mutex> lock(mutex_);
    stopped_ = true;
}
void RemoteDiagInputMgr::handleMessage(const Message&) {
    std::set<ipc::EndpointId> peers;
    bool overflow;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        peers.swap(peers_);
        overflow = overflow_;
        overflow_ = false;
        scheduled_ = false;
    }
    // A saturated notification queue must not conceal a lost owner. Zero asks
    // the business manager to invalidate all current peer ownership safely.
    if (overflow)
        owner_.HandlePeerDisconnected({0});
    else
        for (const auto peer : peers)
            owner_.HandlePeerDisconnected({peer});
}
} // namespace tcu::remotediag::service
