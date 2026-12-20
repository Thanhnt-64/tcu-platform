#pragma once
#include "IConnectivityMgr.h"
#include "NetworkAdapter.h"
#include "ProtocolMessage.h"
#include "services/Deadline.h"
#include <memory>
namespace tcu::connectivity::service {
Status CheckCall(const CallContext&, ipc::EndpointId, timing::Deadline);
class ConnectivityState {
  public:
    ConnectivityState(std::string boot, std::string generation);
    ~ConnectivityState();
    NetworkSnapshot Snapshot(timing::Deadline);
    std::uint64_t EventRevision() const;
    StatusResult Read(const ReadRequest&, ipc::EndpointId, timing::Deadline);
    Ack PreferenceChange(const PreferenceRequest&, ipc::EndpointId, timing::Deadline);
    OverrideResult SetOverride(const OverrideRequest&, ipc::EndpointId, timing::Deadline);
    OverrideResult ClearOverride(const OverrideRequest&, ipc::EndpointId, timing::Deadline);
    OverrideResult QueryOverride(const OverrideQuery&, ipc::EndpointId, timing::Deadline);
    Ack GateInput(const GateUpdate&, ipc::EndpointId, timing::Deadline, bool resync);
    Ack GateDisconnected(const ReadRequest&, ipc::EndpointId, timing::Deadline);
    Ack FixtureSetPath(const FixturePath&, ipc::EndpointId, timing::Deadline);
    Ack FixtureCompleteRound(const FixtureRound&, ipc::EndpointId, timing::Deadline);
    void ObservePath(const PathObservation&, timing::Deadline);
    bool CompleteRound(const FixtureRound&, timing::Deadline);
    void BackendMode(bool linux_backend);
    void Inspection(const NetworkInspection&, timing::Deadline);
    std::optional<RouteDecision> NextRoute(timing::Deadline);
    bool DecisionCurrent(const RouteDecision&, timing::Deadline);
    void RouteCompleted(const RouteDecision&, const RouteOutcome&, timing::Deadline published);
    void PeerDisconnected(ipc::EndpointId, timing::Deadline);
    void ControlUnavailable(timing::Deadline);
    void Stop(timing::Deadline);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::connectivity::service
