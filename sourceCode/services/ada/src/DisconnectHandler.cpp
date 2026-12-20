#include "DisconnectHandler.h"
#include "ADAMgr.h"

namespace tcu::ada::service {
DisconnectHandler::DisconnectHandler(Looper& looper, ADAMgr& owner)
    : Handler(looper), owner_(owner) {
}

void DisconnectHandler::post(ipc::EndpointId peer) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (peers_.size() == 64 && !peers_.count(peer)) {
        overflow_ = true;
        return;
    }
    if (peers_.insert(peer).second && peers_.size() == 1)
        sendMessage(1);
}

void DisconnectHandler::handleMessage(const Message&) {
    std::set<ipc::EndpointId> peers;
    bool overflow;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        peers.swap(peers_);
        overflow = overflow_;
        overflow_ = false;
    }
    // If a disconnect could not be recorded, invalidate all current owners.
    if (overflow) {
        owner_.onPeerDisconnected(0);
        return;
    }
    for (const auto peer : peers)
        owner_.onPeerDisconnected(peer);
}
} // namespace tcu::ada::service
