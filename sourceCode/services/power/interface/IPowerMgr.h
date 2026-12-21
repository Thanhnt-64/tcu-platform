#pragma once
#include "Binder.h"
#include "Types.h"
namespace tcu::power {
class IPowerMgr {
  public:
    virtual ~IPowerMgr();
    virtual ContextResult GetPowerContext(const ReadRequest&) = 0;
    virtual HoldsResult ListHolds(const ReadRequest&) = 0;
    virtual HoldResult AcquireHold(const HoldRequest&) = 0;
    virtual HoldResult RenewHold(const HoldRequest&) = 0;
    virtual HoldResult ReleaseHold(const HoldRequest&) = 0;
    virtual Observation ObservePowerContext(const ObserveRequest&) = 0;
    virtual Ack ActivateObservation(const ObservationControl&) = 0;
    virtual Ack Unobserve(const ObservationControl&) = 0;
    virtual ObservationHealth CheckObservation(const ObservationControl&) = 0;
};
class PowerMgrProxy final : public ipc::rpc::ServiceProxy<IPowerMgr> {
  public:
    using ServiceProxy::ServiceProxy;
    ipc::EndpointId Endpoint() const {
        return remote().address().endpoint;
    }
    ContextResult GetPowerContext(const ReadRequest&) override;
    HoldsResult ListHolds(const ReadRequest&) override;
    HoldResult AcquireHold(const HoldRequest&) override;
    HoldResult RenewHold(const HoldRequest&) override;
    HoldResult ReleaseHold(const HoldRequest&) override;
    Observation ObservePowerContext(const ObserveRequest&) override;
    Ack ActivateObservation(const ObservationControl&) override;
    Ack Unobserve(const ObservationControl&) override;
    ObservationHealth CheckObservation(const ObservationControl&) override;
};
class PowerMgrStub final : public ipc::rpc::ServiceStub<IPowerMgr> {
  public:
    using ServiceStub::ServiceStub;

  private:
    ipc::rpc::Reply onTransact(ipc::OperationId, const ipc::Bytes&) override;
};
struct PowerMgrApi {
    static constexpr ipc::ServiceId id = 0x1401;
    static constexpr const char* name = "tcu.power";
    using Interface = IPowerMgr;
    using Proxy = PowerMgrProxy;
    using Stub = PowerMgrStub;
};
class IPowerFixture {
  public:
    virtual ~IPowerFixture();
    virtual Ack ResyncInput(const InputUpdate&) = 0;
    virtual Ack PushInput(const InputUpdate&) = 0;
    virtual Ack InputDisconnected(const ReadRequest&) = 0;
    virtual Ack ResyncGate(const GateUpdate&) = 0;
    virtual Ack PushGate(const GateUpdate&) = 0;
    virtual Ack GateDisconnected(const ReadRequest&) = 0;
};
class PowerFixtureProxy final : public ipc::rpc::ServiceProxy<IPowerFixture> {
  public:
    using ServiceProxy::ServiceProxy;
    ipc::EndpointId Endpoint() const {
        return remote().address().endpoint;
    }
    Ack ResyncInput(const InputUpdate&) override;
    Ack PushInput(const InputUpdate&) override;
    Ack InputDisconnected(const ReadRequest&) override;
    Ack ResyncGate(const GateUpdate&) override;
    Ack PushGate(const GateUpdate&) override;
    Ack GateDisconnected(const ReadRequest&) override;
};
class PowerFixtureStub final : public ipc::rpc::ServiceStub<IPowerFixture> {
  public:
    using ServiceStub::ServiceStub;

  private:
    ipc::rpc::Reply onTransact(ipc::OperationId, const ipc::Bytes&) override;
};
struct PowerFixtureApi {
    static constexpr ipc::ServiceId id = 0x1402;
    static constexpr const char* name = "tcu.power.fixture";
    using Interface = IPowerFixture;
    using Proxy = PowerFixtureProxy;
    using Stub = PowerFixtureStub;
};
class IPowerListener {
  public:
    virtual ~IPowerListener();
    virtual Ack OnChanged(const Change&) = 0;
};
class PowerListenerProxy final : public ipc::rpc::ServiceProxy<IPowerListener> {
  public:
    using ServiceProxy::ServiceProxy;
    ipc::EndpointId Endpoint() const {
        return remote().address().endpoint;
    }
    Ack OnChanged(const Change&) override;
};
class PowerListenerStub final : public ipc::rpc::ServiceStub<IPowerListener> {
  public:
    using ServiceStub::ServiceStub;

  private:
    ipc::rpc::Reply onTransact(ipc::OperationId, const ipc::Bytes&) override;
};
struct PowerListenerApi {
    static constexpr ipc::ServiceId id = 0x1403;
    static constexpr const char* name = "tcu.power.listener";
    using Interface = IPowerListener;
    using Proxy = PowerListenerProxy;
    using Stub = PowerListenerStub;
};
ipc::Bytes EncodeSnapshot(const PowerSnapshot&);
PowerSnapshot DecodeSnapshot(const ipc::Bytes&);
} // namespace tcu::power
