#pragma once
#include "IVehicleDataMgr.h"
#include "ProtocolMessage.h"
#include "services/Deadline.h"
#include <memory>
namespace tcu::vehicle::service {
Status CheckCall(const CallContext&, ipc::EndpointId, timing::Deadline);
class VehicleDataState {
  public:
    VehicleDataState(std::string boot, std::string generation);
    ~VehicleDataState();
    VehicleSnapshot Snapshot(timing::Deadline);
    std::uint64_t EventRevision() const;
    SnapshotResult Read(const ReadRequest&, ipc::EndpointId, timing::Deadline);
    SignalResult Signal(const SignalRequest&, ipc::EndpointId, timing::Deadline);
    Ack Source(const SourceUpdate&, ipc::EndpointId, timing::Deadline);
    Ack Frame(const FrameRequest&, ipc::EndpointId, timing::Deadline ingress, timing::Deadline now);
    bool AcceptPower(const tcu::power::PowerSnapshot&, timing::Deadline observed);
    void PowerUnavailable(const std::string&, timing::Deadline);
    bool NeedsPowerRefresh(timing::Deadline) const;
    void PeerDisconnected(ipc::EndpointId, timing::Deadline);
    void Stop(timing::Deadline);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::vehicle::service
