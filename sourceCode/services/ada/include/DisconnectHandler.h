#pragma once

#include "Handler.h"
#include "ProtocolMessage.h"
#include <mutex>
#include <set>

namespace tcu::ada::service {
class ADAMgr;

class DisconnectHandler final : public Handler {
  public:
    DisconnectHandler(Looper& looper, ADAMgr& owner);
    void post(ipc::EndpointId peer);

  private:
    void handleMessage(const Message&) override;

    ADAMgr& owner_;
    std::mutex mutex_;
    std::set<ipc::EndpointId> peers_;
    bool overflow_ = false;
};
} // namespace tcu::ada::service
