#pragma once

#include "Binder.h"
#include "Types.h"

namespace tcu::diagnostic {
class IDiagnosticMgr {
  public:
    virtual ~IDiagnosticMgr() = default;
    virtual ExecutionResult Execute(const ExecutionRequest&) = 0;
    virtual CapabilitiesResult GetCapabilities(const RequestContext&) = 0;
    virtual StateResult GetState(const RequestContext&) = 0;
    virtual Result SetLiveFixture(const SetLiveFixtureRequest&) = 0;
    virtual Result ReplaceDtcDataset(const ReplaceDtcDatasetRequest&) = 0;
    virtual Result ResetFixture(const ResetFixtureRequest&) = 0;
    virtual Result ConfigureFaults(const ConfigureFaultsRequest&) = 0;
};
enum class Operation : ipc::OperationId {
    Execute = 1,
    GetCapabilities = 2,
    GetState = 3,
    SetLiveFixture = 4,
    ReplaceDtcDataset = 5,
    ResetFixture = 6,
    ConfigureFaults = 7
};
class DiagnosticProxy final : public ipc::rpc::ServiceProxy<IDiagnosticMgr> {
  public:
    using ServiceProxy::ServiceProxy;
    ExecutionResult Execute(const ExecutionRequest&) override;
    CapabilitiesResult GetCapabilities(const RequestContext&) override;
    StateResult GetState(const RequestContext&) override;
    Result SetLiveFixture(const SetLiveFixtureRequest&) override;
    Result ReplaceDtcDataset(const ReplaceDtcDatasetRequest&) override;
    Result ResetFixture(const ResetFixtureRequest&) override;
    Result ConfigureFaults(const ConfigureFaultsRequest&) override;
};
class DiagnosticStub final : public ipc::rpc::ServiceStub<IDiagnosticMgr> {
  public:
    using ServiceStub::ServiceStub;

  private:
    ipc::rpc::Reply onTransact(ipc::OperationId, const ipc::Bytes&) override;
};
struct DiagnosticApi {
    static constexpr ipc::ServiceId id = 0x1301;
    static constexpr const char* name = "tcu.diagnostic";
    using Interface = IDiagnosticMgr;
    using Proxy = DiagnosticProxy;
    using Stub = DiagnosticStub;
};
} // namespace tcu::diagnostic
