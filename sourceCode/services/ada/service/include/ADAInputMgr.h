#pragma once

#include "Handler.h"
#include "ProtocolMessage.h"
#include <cstddef>
#include <cstdint>
#include <mutex>

namespace tcu::ada::service {
class ADAMgr;
struct PeerDisconnectedEvent { ipc::EndpointId peer; };
struct ConfigurationChangedEvent { std::uint64_t revision; };

// Subscribed external notifications only; synchronous RPC/MCU replies do not
// go through this Handler. The owning service supplies its MainLooper.
class ADAInputMgr final : public Handler {
  public:
    ADAInputMgr(Looper&, ADAMgr& owner);
    ~ADAInputMgr() override;
    ADAInputMgr(const ADAInputMgr&) = delete;
    ADAInputMgr& operator=(const ADAInputMgr&) = delete;
    void OnPeerDisconnected(const PeerDisconnectedEvent&);
    void OnConfigurationChanged(const ConfigurationChangedEvent&);
    void Deactivate();
  private:
    enum { PeerDisconnected = 1, ConfigurationChanged = 2 };
    void Post(int what, std::uint64_t value);
    void handleMessage(const Message&) override;
    ADAMgr& owner_;
    std::mutex mutex_;
    std::size_t pending_ = 0;
    bool stopped_ = false;
    static constexpr std::size_t maxPending = 64; // Draft event-count budget.
};
} // namespace tcu::ada::service
