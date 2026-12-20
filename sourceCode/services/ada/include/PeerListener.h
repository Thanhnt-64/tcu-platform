#pragma once

#include "DisconnectHandler.h"
#include <mutex>

namespace tcu::ada::service {
class PeerListener final {
  public:
    explicit PeerListener(DisconnectHandler& handler) : handler_(handler) {
    }

    void onDisconnected(ipc::EndpointId peer);
    void deactivate();

  private:
    DisconnectHandler& handler_;
    std::mutex mutex_;
    bool stopped_ = false;
};
} // namespace tcu::ada::service
