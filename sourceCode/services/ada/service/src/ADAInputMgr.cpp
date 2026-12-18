#include "ADAInputMgr.h"
#include "ADAMgr.h"

namespace tcu::ada::service {
ADAInputMgr::ADAInputMgr(Looper& looper, ADAMgr& owner) : Handler(looper), owner_(owner) {
}
void ADAInputMgr::OnPeerDisconnected(const PeerDisconnectedEvent& event) {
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
void ADAInputMgr::Deactivate() {
    std::lock_guard<std::mutex> lock(mutex_);
    stopped_ = true;
}
void ADAInputMgr::handleMessage(const Message&) {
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
} // namespace tcu::ada::service
