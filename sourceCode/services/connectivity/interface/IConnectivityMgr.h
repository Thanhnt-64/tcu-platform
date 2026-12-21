#pragma once
#include "Binder.h"
#include "Types.h"
namespace tcu::connectivity {
class IConnectivityMgr {
  public:
    virtual ~IConnectivityMgr();
    virtual StatusResult GetNetworkStatus(const ReadRequest&) = 0;
    virtual Ack SetPreference(const PreferenceRequest&) = 0;
    virtual OverrideResult SetTestOverride(const OverrideRequest&) = 0;
    virtual OverrideResult ClearTestOverride(const OverrideRequest&) = 0;
    virtual OverrideResult GetOverrideResult(const OverrideQuery&) = 0;
    virtual Observation ObservePathChange(const ObserveRequest&) = 0;
    virtual Ack ActivateObservation(const ObservationControl&) = 0;
    virtual Ack Unobserve(const ObservationControl&) = 0;
    virtual ObservationHealth CheckObservation(const ObservationControl&) = 0;
};
class ConnectivityMgrProxy final : public ipc::rpc::ServiceProxy<IConnectivityMgr> {
  public:
    using ServiceProxy::ServiceProxy;
    ipc::EndpointId Endpoint() const {
        return remote().address().endpoint;
    }
    StatusResult GetNetworkStatus(const ReadRequest&) override;
    Ack SetPreference(const PreferenceRequest&) override;
    OverrideResult SetTestOverride(const OverrideRequest&) override;
    OverrideResult ClearTestOverride(const OverrideRequest&) override;
    OverrideResult GetOverrideResult(const OverrideQuery&) override;
    Observation ObservePathChange(const ObserveRequest&) override;
    Ack ActivateObservation(const ObservationControl&) override;
    Ack Unobserve(const ObservationControl&) override;
    ObservationHealth CheckObservation(const ObservationControl&) override;
};
class ConnectivityMgrStub final : public ipc::rpc::ServiceStub<IConnectivityMgr> {
  public:
    using ServiceStub::ServiceStub;

  private:
    ipc::rpc::Reply onTransact(ipc::OperationId, const ipc::Bytes&) override;
};
struct ConnectivityMgrApi {
    static constexpr ipc::ServiceId id = 0x1501;
    static constexpr const char* name = "tcu.connectivity";
    using Interface = IConnectivityMgr;
    using Proxy = ConnectivityMgrProxy;
    using Stub = ConnectivityMgrStub;
};
class IConnectivityFixture {
  public:
    virtual ~IConnectivityFixture();
    virtual Ack SetPath(const FixturePath&) = 0;
    virtual Ack CompleteRound(const FixtureRound&) = 0;
    virtual Ack ResyncGate(const GateUpdate&) = 0;
    virtual Ack PushGate(const GateUpdate&) = 0;
    virtual Ack GateDisconnected(const ReadRequest&) = 0;
};
class ConnectivityFixtureProxy final : public ipc::rpc::ServiceProxy<IConnectivityFixture> {
  public:
    using ServiceProxy::ServiceProxy;
    ipc::EndpointId Endpoint() const {
        return remote().address().endpoint;
    }
    Ack SetPath(const FixturePath&) override;
    Ack CompleteRound(const FixtureRound&) override;
    Ack ResyncGate(const GateUpdate&) override;
    Ack PushGate(const GateUpdate&) override;
    Ack GateDisconnected(const ReadRequest&) override;
};
class ConnectivityFixtureStub final : public ipc::rpc::ServiceStub<IConnectivityFixture> {
  public:
    using ServiceStub::ServiceStub;

  private:
    ipc::rpc::Reply onTransact(ipc::OperationId, const ipc::Bytes&) override;
};
struct ConnectivityFixtureApi {
    static constexpr ipc::ServiceId id = 0x1502;
    static constexpr const char* name = "tcu.connectivity.fixture";
    using Interface = IConnectivityFixture;
    using Proxy = ConnectivityFixtureProxy;
    using Stub = ConnectivityFixtureStub;
};
class IConnectivityListener {
  public:
    virtual ~IConnectivityListener();
    virtual Ack OnChanged(const Change&) = 0;
};
class ConnectivityListenerProxy final : public ipc::rpc::ServiceProxy<IConnectivityListener> {
  public:
    using ServiceProxy::ServiceProxy;
    ipc::EndpointId Endpoint() const {
        return remote().address().endpoint;
    }
    Ack OnChanged(const Change&) override;
};
class ConnectivityListenerStub final : public ipc::rpc::ServiceStub<IConnectivityListener> {
  public:
    using ServiceStub::ServiceStub;

  private:
    ipc::rpc::Reply onTransact(ipc::OperationId, const ipc::Bytes&) override;
};
struct ConnectivityListenerApi {
    static constexpr ipc::ServiceId id = 0x1503;
    static constexpr const char* name = "tcu.connectivity.listener";
    using Interface = IConnectivityListener;
    using Proxy = ConnectivityListenerProxy;
    using Stub = ConnectivityListenerStub;
};
ipc::Bytes EncodeSnapshot(const NetworkSnapshot&);
NetworkSnapshot DecodeSnapshot(const ipc::Bytes&);
} // namespace tcu::connectivity
