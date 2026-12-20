#pragma once

#include "IMCUMgr.h"
#include "RequestPlan.h"
#include <atomic>
#include <condition_variable>
#include <mutex>

namespace tcu::ada::service {
// One admitted tester request, including session preparation and bounded cleanup.
class DiagnosticTransaction final {
  public:
    static constexpr timing::Deadline cleanupReserve = 650 * 1000000;

    DiagnosticTransaction(ipc::rpc::Binder binder, ipc::EndpointId peer, const std::string& id);
    Result
    run(RequestPlan& plan, timing::Deadline deadline, std::atomic<std::uint64_t>& dispatched);
    void cancel();

    const ipc::EndpointId owner;
    const std::string requestId;

  private:
    void checkTime(timing::Deadline deadline) const;
    void wait(timing::Deadline deadline, unsigned milliseconds);
    mcu::McuCall makeCall(timing::Deadline deadline, unsigned ceilingMs, bool cleanup = false);
    mcu::MCUProxy mcuService(const mcu::McuCall& call);
    remotediag::RemoteDiagProxy remoteService(timing::Deadline deadline, bool cleanup = false);
    template <class T> void validate(const mcu::McuCall& call, const mcu::Reply<T>& reply) const;
    void maintainSession(const RequestPlan& plan, timing::Deadline workEnd);
    void acquireNetworks(RequestPlan& plan, timing::Deadline deadline);
    void closeContext(timing::Deadline deadline, bool cancel);
    void cleanup(timing::Deadline deadline, bool cancel);
    Result collect(const RequestPlan& plan,
                   const ipc::Bytes& uds,
                   const std::string& remoteId,
                   timing::Deadline deadline,
                   unsigned windowMs);

    ipc::rpc::Binder binder_;
    std::mutex mutex_;
    std::condition_variable changed_;
    std::atomic<bool> cancelled_{false};
    bool sessionFinished_ = false;
    std::string remoteRequest_;

    std::string boot_;
    std::uint32_t revision_ = 1;
    std::vector<mcu::ReleaseNetworkArgs> grants_;
    std::string context_;
    std::string contextRequest_;
    std::string cleanupError_;
    bool guardDue_ = false;
};
} // namespace tcu::ada::service
