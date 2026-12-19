#pragma once
#include "CallerContext.h"
#include "IPowerMgr.h"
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
    PowerSnapshot Snapshot(support::Deadline now);
    std::uint64_t EventRevision() const;
    ContextResult Read(const ReadRequest&, const ipccontext::Peer&, support::Deadline);
    HoldsResult List(const ReadRequest&, const ipccontext::Peer&, support::Deadline);
    HoldResult Acquire(const HoldRequest&, const ipccontext::Peer&, support::Deadline);
    HoldResult Renew(const HoldRequest&, const ipccontext::Peer&, support::Deadline);
    HoldResult Release(const HoldRequest&, const ipccontext::Peer&, support::Deadline);
    Ack Input(const InputUpdate&, const ipccontext::Peer&, support::Deadline, bool resync);
    Ack GateInput(const GateUpdate&, const ipccontext::Peer&, support::Deadline, bool resync);
    Ack DisconnectInput(const ReadRequest&, const ipccontext::Peer&, support::Deadline, bool gate);
    void PeerDisconnected(ipc::EndpointId, support::Deadline);
    void Stop(support::Deadline);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
Status CheckCall(const CallContext&, const ipccontext::Peer&, support::Deadline);
bool HasCallerSession(const ipccontext::Peer&);
} // namespace tcu::power::service
