#pragma once
#include "IVehicleDataMgr.h"
#include "Looper.h"
#include <memory>
#include <thread>
namespace tcu::vehicle::service {
class VehicleDataInputMgr;
class VehicleDataFixtureBridge;
class VehicleDataMgr final : public IVehicleDataMgr,
                             public std::enable_shared_from_this<VehicleDataMgr> {
  public:
    explicit VehicleDataMgr(ipc::rpc::Binder);
    static std::shared_ptr<VehicleDataMgr> create(ipc::rpc::Binder);
    ~VehicleDataMgr() override;
    void Stop();
    void PublishFixture(unsigned short driver_port);
    SnapshotResult ReadSnapshot(const ReadRequest&) override;
    SignalResult ReadSignal(const SignalRequest&) override;
    SnapshotResult GetStatus(const ReadRequest&) override;
    Observation ObserveState(const ObserveRequest&) override;
    Ack ActivateObservation(const ObservationControl&) override;
    Ack Unobserve(const ObservationControl&) override;
    ObservationHealth CheckObservation(const ObservationControl&) override;

  private:
    friend class VehicleDataInputMgr;
    friend class VehicleDataFixtureBridge;
    void HandlePeerDisconnected(ipc::EndpointId);
    Ack FixtureSetSource(const SourceUpdate&);
    Ack FixtureInjectFrame(const FrameRequest&);
    struct Impl;
    std::unique_ptr<Impl> impl_;
    Looper main_looper_;
    std::unique_ptr<VehicleDataInputMgr> input_mgr_;
    std::thread main_thread_;
};
} // namespace tcu::vehicle::service
