#pragma once
#include "IConnectivityMgr.h"
#include "Looper.h"
#include <memory>
#include <thread>
namespace tcu::connectivity::service {
class ConnectivityInputMgr;
class ConnectivityFixtureBridge;
class ConnectivityMgr final : public IConnectivityMgr,
                              public std::enable_shared_from_this<ConnectivityMgr> {
  public:
    explicit ConnectivityMgr(ipc::rpc::Binder);
    static std::shared_ptr<ConnectivityMgr> create(ipc::rpc::Binder);
    ~ConnectivityMgr() override;
    void Stop();
    void PublishFixture(unsigned short driver_port);
    StatusResult GetNetworkStatus(const ReadRequest&) override;
    Ack SetPreference(const PreferenceRequest&) override;
    OverrideResult SetTestOverride(const OverrideRequest&) override;
    OverrideResult ClearTestOverride(const OverrideRequest&) override;
    OverrideResult GetOverrideResult(const OverrideQuery&) override;
    Observation ObservePathChange(const ObserveRequest&) override;
    Ack ActivateObservation(const ObservationControl&) override;
    Ack Unobserve(const ObservationControl&) override;
    ObservationHealth CheckObservation(const ObservationControl&) override;

  private:
    friend class ConnectivityInputMgr;
    friend class ConnectivityFixtureBridge;
    void HandlePeerDisconnected(ipc::EndpointId);
    Ack FixtureSetPath(const FixturePath&);
    Ack FixtureCompleteRound(const FixtureRound&);
    Ack FixtureResyncGate(const GateUpdate&);
    Ack FixturePushGate(const GateUpdate&);
    Ack FixtureGateDisconnected(const ReadRequest&);
    struct Impl;
    std::unique_ptr<Impl> impl_;
    Looper main_looper_;
    std::unique_ptr<ConnectivityInputMgr> input_mgr_;
    std::thread main_thread_;
};
} // namespace tcu::connectivity::service
