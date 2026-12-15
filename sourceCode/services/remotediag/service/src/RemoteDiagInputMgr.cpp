#include "RemoteDiagInputMgr.h"
#include "RemoteDiagMgr.h"
#include "Log.h"
#include <charconv>
#include <string>

namespace tcu::remotediag::service {
RemoteDiagInputMgr::RemoteDiagInputMgr(Looper& looper, RemoteDiagMgr& owner)
    : Handler(looper), owner_(owner) {}
RemoteDiagInputMgr::~RemoteDiagInputMgr() = default;
void RemoteDiagInputMgr::OnPeerDisconnected(const PeerDisconnectedEvent& event) {
    Post(PeerDisconnected, event.peer);
}
void RemoteDiagInputMgr::OnConfigurationChanged(const ConfigurationChangedEvent& event) {
    Post(ConfigurationChanged, event.revision);
}
void RemoteDiagInputMgr::Deactivate() {
    std::lock_guard<std::mutex> lock(mutex_);
    stopped_ = true;
}
void RemoteDiagInputMgr::Post(int what, std::uint64_t value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (stopped_)
        return;
    if (pending_ >= maxPending) {
        IPC_LOG_WARN_AS("RemoteDiagInputMgr", "Draft input event queue full; notification dropped");
        return;
    }
    ++pending_;
    try {
        sendMessage(what, std::to_string(value));
    } catch (...) {
        --pending_;
        IPC_LOG_ERROR_AS("RemoteDiagInputMgr", "Unable to enqueue external notification");
    }
}
void RemoteDiagInputMgr::handleMessage(const Message& message) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        --pending_;
    }
    std::uint64_t value = 0;
    const auto* begin = message.payload.data();
    const auto* end = begin + message.payload.size();
    const auto parsed = std::from_chars(begin, end, value);
    if (parsed.ec != std::errc{} || parsed.ptr != end) {
        IPC_LOG_ERROR_AS("RemoteDiagInputMgr", "Invalid internal event payload");
        return;
    }
    switch (message.what) {
    case PeerDisconnected: owner_.HandlePeerDisconnected({value}); break;
    case ConfigurationChanged: owner_.HandleConfigurationChanged({value}); break;
    default: IPC_LOG_WARN_AS("RemoteDiagInputMgr", "Unknown internal event"); break;
    }
}
} // namespace tcu::remotediag::service
