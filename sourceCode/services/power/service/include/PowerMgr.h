#pragma once
#include "IPowerMgr.h"
#include "Looper.h"
#include <memory>
#include <thread>
namespace tcu::power::service {
class PowerInputMgr;
class PowerFixtureBridge;
class PowerMgr final : public IPowerMgr, public std::enable_shared_from_this<PowerMgr> {
  public:
    explicit PowerMgr(ipc::rpc::Binder);
    static std::shared_ptr<PowerMgr> create(ipc::rpc::Binder);
    ~PowerMgr() override;
    void Stop();
    void PublishFixture(unsigned short driver_port);
    ContextResult GetPowerContext(const ReadRequest&) override;
    HoldsResult ListHolds(const ReadRequest&) override;
    HoldResult AcquireHold(const HoldRequest&) override;
    HoldResult RenewHold(const HoldRequest&) override;
    HoldResult ReleaseHold(const HoldRequest&) override;
    Observation ObservePowerContext(const ObserveRequest&) override;
    Ack ActivateObservation(const ObservationControl&) override;
    Ack Unobserve(const ObservationControl&) override;
    ObservationHealth CheckObservation(const ObservationControl&) override;

  private:
    friend class PowerInputMgr;
    friend class PowerFixtureBridge;
    void HandlePeerDisconnected(ipc::EndpointId);
    Ack FixtureResyncInput(const InputUpdate&);
    Ack FixturePushInput(const InputUpdate&);
    Ack FixtureInputDisconnected(const ReadRequest&);
    Ack FixtureResyncGate(const GateUpdate&);
    Ack FixturePushGate(const GateUpdate&);
    Ack FixtureGateDisconnected(const ReadRequest&);
    struct Impl;
    std::unique_ptr<Impl> impl_;
    Looper main_looper_;
    std::unique_ptr<PowerInputMgr> input_mgr_;
    std::thread main_thread_;
};
} // namespace tcu::power::service
