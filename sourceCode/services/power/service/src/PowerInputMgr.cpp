#include "PowerInputMgr.h"
#include "PowerMgr.h"
namespace tcu::power::service {
PowerInputMgr::PowerInputMgr(Looper& looper, PowerMgr& owner) : Handler(looper), owner_(owner) {
}
void PowerInputMgr::OnPeerDisconnected(ipc::EndpointId peer) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (stopped_)
        return;
    if (pending_.size() < 64)
        pending_.insert(peer);
    else
        overflow_ = true;
    if (!scheduled_) {
        scheduled_ = true;
        sendMessage(1);
    }
}
void PowerInputMgr::Deactivate() {
    std::lock_guard<std::mutex> lock(mutex_);
    stopped_ = true;
}
void PowerInputMgr::handleMessage(const Message&) {
    std::set<ipc::EndpointId> peers;
    bool overflow;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        peers.swap(pending_);
        overflow = overflow_;
        overflow_ = false;
        scheduled_ = false;
    }
    if (overflow)
        owner_.HandlePeerDisconnected(0);
    else
        for (const auto peer : peers)
            owner_.HandlePeerDisconnected(peer);
}
} // namespace tcu::power::service
