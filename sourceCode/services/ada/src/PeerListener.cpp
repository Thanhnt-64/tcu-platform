#include "PeerListener.h"

namespace tcu::ada::service {
void PeerListener::onDisconnected(ipc::EndpointId peer) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!stopped_)
        handler_.post(peer);
}

void PeerListener::deactivate() {
    // A Binder callback may still hold a shared reference to this listener.
    std::lock_guard<std::mutex> lock(mutex_);
    stopped_ = true;
}
} // namespace tcu::ada::service
