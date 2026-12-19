#pragma once
#include "CallerContext.h"
#include "IVehicleDataMgr.h"
#include <memory>
namespace tcu::vehicle::service {
Status CheckCall(const CallContext&, const ipccontext::Peer&, support::Deadline);
class VehicleDataState {
  public:
    VehicleDataState(std::string boot, std::string generation);
    ~VehicleDataState();
    VehicleSnapshot Snapshot(support::Deadline);
    std::uint64_t EventRevision() const;
    SnapshotResult Read(const ReadRequest&, const ipccontext::Peer&, support::Deadline);
    SignalResult Signal(const SignalRequest&, const ipccontext::Peer&, support::Deadline);
    Ack Source(const SourceUpdate&, const ipccontext::Peer&, support::Deadline);
    Ack Frame(const FrameRequest&,
              const ipccontext::Peer&,
              support::Deadline ingress,
              support::Deadline now);
    bool AcceptPower(const tcu::power::PowerSnapshot&, support::Deadline observed);
    void PowerUnavailable(const std::string&, support::Deadline);
    bool NeedsPowerRefresh(support::Deadline) const;
    void PeerDisconnected(ipc::EndpointId, support::Deadline);
    void Stop(support::Deadline);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::vehicle::service
