#pragma once
#include "Binder.h"
#include "Types.h"
namespace tcu::vehicle {
class IVehicleDataMgr {
  public:
    virtual ~IVehicleDataMgr();
    virtual SnapshotResult ReadSnapshot(const ReadRequest&) = 0;
    virtual SignalResult ReadSignal(const SignalRequest&) = 0;
    virtual SnapshotResult GetStatus(const ReadRequest&) = 0;
    virtual Observation ObserveState(const ObserveRequest&) = 0;
    virtual Ack ActivateObservation(const ObservationControl&) = 0;
    virtual Ack Unobserve(const ObservationControl&) = 0;
    virtual ObservationHealth CheckObservation(const ObservationControl&) = 0;
};
class VehicleDataMgrProxy final : public ipc::rpc::ServiceProxy<IVehicleDataMgr> {
  public:
    using ServiceProxy::ServiceProxy;
    ipc::EndpointId Endpoint() const {
        return remote().address().endpoint;
    }
    SnapshotResult ReadSnapshot(const ReadRequest&) override;
    SignalResult ReadSignal(const SignalRequest&) override;
    SnapshotResult GetStatus(const ReadRequest&) override;
    Observation ObserveState(const ObserveRequest&) override;
    Ack ActivateObservation(const ObservationControl&) override;
    Ack Unobserve(const ObservationControl&) override;
    ObservationHealth CheckObservation(const ObservationControl&) override;
};
class VehicleDataMgrStub final : public ipc::rpc::ServiceStub<IVehicleDataMgr> {
  public:
    using ServiceStub::ServiceStub;

  private:
    ipc::rpc::Reply onTransact(ipc::OperationId, const ipc::Bytes&) override;
};
struct VehicleDataMgrApi {
    static constexpr ipc::ServiceId id = 0x1601;
    static constexpr const char* name = "tcu.vehicle";
    using Interface = IVehicleDataMgr;
    using Proxy = VehicleDataMgrProxy;
    using Stub = VehicleDataMgrStub;
};
class IVehicleDataFixture {
  public:
    virtual ~IVehicleDataFixture();
    virtual Ack SetSource(const SourceUpdate&) = 0;
    virtual Ack InjectFrame(const FrameRequest&) = 0;
};
class VehicleDataFixtureProxy final : public ipc::rpc::ServiceProxy<IVehicleDataFixture> {
  public:
    using ServiceProxy::ServiceProxy;
    ipc::EndpointId Endpoint() const {
        return remote().address().endpoint;
    }
    Ack SetSource(const SourceUpdate&) override;
    Ack InjectFrame(const FrameRequest&) override;
};
class VehicleDataFixtureStub final : public ipc::rpc::ServiceStub<IVehicleDataFixture> {
  public:
    using ServiceStub::ServiceStub;

  private:
    ipc::rpc::Reply onTransact(ipc::OperationId, const ipc::Bytes&) override;
};
struct VehicleDataFixtureApi {
    static constexpr ipc::ServiceId id = 0x1602;
    static constexpr const char* name = "tcu.vehicle.fixture";
    using Interface = IVehicleDataFixture;
    using Proxy = VehicleDataFixtureProxy;
    using Stub = VehicleDataFixtureStub;
};
class IVehicleDataListener {
  public:
    virtual ~IVehicleDataListener();
    virtual Ack OnChanged(const Change&) = 0;
};
class VehicleDataListenerProxy final : public ipc::rpc::ServiceProxy<IVehicleDataListener> {
  public:
    using ServiceProxy::ServiceProxy;
    ipc::EndpointId Endpoint() const {
        return remote().address().endpoint;
    }
    Ack OnChanged(const Change&) override;
};
class VehicleDataListenerStub final : public ipc::rpc::ServiceStub<IVehicleDataListener> {
  public:
    using ServiceStub::ServiceStub;

  private:
    ipc::rpc::Reply onTransact(ipc::OperationId, const ipc::Bytes&) override;
};
struct VehicleDataListenerApi {
    static constexpr ipc::ServiceId id = 0x1603;
    static constexpr const char* name = "tcu.vehicle.listener";
    using Interface = IVehicleDataListener;
    using Proxy = VehicleDataListenerProxy;
    using Stub = VehicleDataListenerStub;
};
ipc::Bytes EncodeSnapshot(const VehicleSnapshot&);
VehicleSnapshot DecodeSnapshot(const ipc::Bytes&);
} // namespace tcu::vehicle
