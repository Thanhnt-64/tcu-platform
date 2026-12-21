#pragma once
#include "IPowerMgr.h"
#include "ProtocolMessage.h"
#include "services/Deadline.h"
#include <memory>
namespace tcu::power::service {
// Pure business state. The manager supplies the verified native caller and
// monotonic observation time; tests can exercise exact clock boundaries.
class PowerState {
  public:
    PowerState(std::string boot, std::string generation);
    ~PowerState();
    PowerState(const PowerState&) = delete;
    PowerState& operator=(const PowerState&) = delete;
    PowerSnapshot Snapshot(timing::Deadline now);
    std::uint64_t EventRevision() const;
    ContextResult Read(const ReadRequest&, ipc::EndpointId, timing::Deadline);
    HoldsResult List(const ReadRequest&, ipc::EndpointId, timing::Deadline);
    HoldResult Acquire(const HoldRequest&, ipc::EndpointId, timing::Deadline);
    HoldResult Renew(const HoldRequest&, ipc::EndpointId, timing::Deadline);
    HoldResult Release(const HoldRequest&, ipc::EndpointId, timing::Deadline);
    Ack Input(const InputUpdate&, ipc::EndpointId, timing::Deadline, bool resync);
    Ack GateInput(const GateUpdate&, ipc::EndpointId, timing::Deadline, bool resync);
    Ack DisconnectInput(const ReadRequest&, ipc::EndpointId, timing::Deadline, bool gate);
    void PeerDisconnected(ipc::EndpointId, timing::Deadline);
    void Stop(timing::Deadline);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
Status CheckCall(const CallContext&, ipc::EndpointId, timing::Deadline);
bool HasCallerSession(ipc::EndpointId);
} // namespace tcu::power::service
