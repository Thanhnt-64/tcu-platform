#pragma once
#include "CallerContext.h"
#include "IConnectivityMgr.h"
#include "NetworkAdapter.h"
#include <memory>
namespace tcu::connectivity::service {
Status CheckCall(const CallContext&, const ipccontext::Peer&, support::Deadline);
class ConnectivityState {
  public:
    ConnectivityState(std::string boot, std::string generation);
    ~ConnectivityState();
    NetworkSnapshot Snapshot(support::Deadline);
    std::uint64_t EventRevision() const;
    StatusResult Read(const ReadRequest&, const ipccontext::Peer&, support::Deadline);
    Ack PreferenceChange(const PreferenceRequest&, const ipccontext::Peer&, support::Deadline);
    OverrideResult SetOverride(const OverrideRequest&, const ipccontext::Peer&, support::Deadline);
    OverrideResult
    ClearOverride(const OverrideRequest&, const ipccontext::Peer&, support::Deadline);
    OverrideResult QueryOverride(const OverrideQuery&, const ipccontext::Peer&, support::Deadline);
    Ack GateInput(const GateUpdate&, const ipccontext::Peer&, support::Deadline, bool resync);
    Ack GateDisconnected(const ReadRequest&, const ipccontext::Peer&, support::Deadline);
    Ack FixtureSetPath(const FixturePath&, const ipccontext::Peer&, support::Deadline);
    Ack FixtureCompleteRound(const FixtureRound&, const ipccontext::Peer&, support::Deadline);
    void ObservePath(const PathObservation&, support::Deadline);
    bool CompleteRound(const FixtureRound&, support::Deadline);
    void BackendMode(bool linux_backend);
    void Inspection(const NetworkInspection&, support::Deadline);
    std::optional<RouteDecision> NextRoute(support::Deadline);
    bool DecisionCurrent(const RouteDecision&, support::Deadline);
    void RouteCompleted(const RouteDecision&, const RouteOutcome&, support::Deadline published);
    void PeerDisconnected(ipc::EndpointId, support::Deadline);
    void ControlUnavailable(support::Deadline);
    void Stop(support::Deadline);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::connectivity::service
