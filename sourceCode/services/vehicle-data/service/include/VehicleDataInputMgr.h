#pragma once
#include "Handler.h"
#include "ProtocolMessage.h"
#include <mutex>
#include <set>
namespace tcu::vehicle::service {
class VehicleDataMgr;
class VehicleDataInputMgr final : public Handler {
  public:
    VehicleDataInputMgr(Looper&, VehicleDataMgr&);
    void OnPeerDisconnected(ipc::EndpointId);
    void Deactivate();

  private:
    void handleMessage(const Message&) override;
    VehicleDataMgr& owner_;
    std::mutex mutex_;
    std::set<ipc::EndpointId> pending_;
    bool scheduled_ = false, overflow_ = false, stopped_ = false;
};
} // namespace tcu::vehicle::service
