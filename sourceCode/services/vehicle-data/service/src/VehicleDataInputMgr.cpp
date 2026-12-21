#include "VehicleDataInputMgr.h"
#include "VehicleDataMgr.h"
namespace tcu::vehicle::service {
VehicleDataInputMgr::VehicleDataInputMgr(Looper& looper, VehicleDataMgr& owner)
    : Handler(looper), owner_(owner) {
}
void VehicleDataInputMgr::OnPeerDisconnected(ipc::EndpointId peer) {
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
void VehicleDataInputMgr::Deactivate() {
    std::lock_guard<std::mutex> lock(mutex_);
    stopped_ = true;
}
void VehicleDataInputMgr::handleMessage(const Message&) {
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
} // namespace tcu::vehicle::service
