#include "ADAInputMgr.h"
#include "ADAMgr.h"
#include "Log.h"
#include <charconv>
#include <string>

namespace tcu::ada::service {
ADAInputMgr::ADAInputMgr(Looper& looper, ADAMgr& owner)
    : Handler(looper), owner_(owner) {}
ADAInputMgr::~ADAInputMgr() = default;
void ADAInputMgr::OnPeerDisconnected(const PeerDisconnectedEvent& event) {
    Post(PeerDisconnected, event.peer);
}
void ADAInputMgr::OnConfigurationChanged(const ConfigurationChangedEvent& event) {
    Post(ConfigurationChanged, event.revision);
}
void ADAInputMgr::Deactivate() {
    std::lock_guard<std::mutex> lock(mutex_);
    stopped_ = true;
}
void ADAInputMgr::Post(int what, std::uint64_t value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (stopped_)
        return;
    if (pending_ >= maxPending) {
        IPC_LOG_WARN_AS("ADAInputMgr", "Draft input event queue full; notification dropped");
        return;
    }
    ++pending_;
    try {
        sendMessage(what, std::to_string(value));
    } catch (...) {
        --pending_;
        IPC_LOG_ERROR_AS("ADAInputMgr", "Unable to enqueue external notification");
    }
}
void ADAInputMgr::handleMessage(const Message& message) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        --pending_;
    }
    std::uint64_t value = 0;
    const auto* begin = message.payload.data();
    const auto* end = begin + message.payload.size();
    const auto parsed = std::from_chars(begin, end, value);
    if (parsed.ec != std::errc{} || parsed.ptr != end) {
        IPC_LOG_ERROR_AS("ADAInputMgr", "Invalid internal event payload");
        return;
    }
    switch (message.what) {
    case PeerDisconnected: owner_.HandlePeerDisconnected({value}); break;
    case ConfigurationChanged: owner_.HandleConfigurationChanged({value}); break;
    default: IPC_LOG_WARN_AS("ADAInputMgr", "Unknown internal event"); break;
    }
}
} // namespace tcu::ada::service
