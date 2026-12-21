#pragma once

#include "DiagnosticState.h"
#include "IDiagnosticMgr.h"
#include <memory>

namespace tcu::diagnostic::service {
class DiagnosticMgr final : public IDiagnosticMgr {
  public:
    explicit DiagnosticMgr(ipc::rpc::Binder&);
    ~DiagnosticMgr() override;
    static std::shared_ptr<DiagnosticMgr> create(ipc::rpc::Binder&);
    ExecutionResult Execute(const ExecutionRequest&) override;
    CapabilitiesResult GetCapabilities(const RequestContext&) override;
    StateResult GetState(const RequestContext&) override;
    Result SetLiveFixture(const SetLiveFixtureRequest&) override;
    Result ReplaceDtcDataset(const ReplaceDtcDatasetRequest&) override;
    Result ResetFixture(const ResetFixtureRequest&) override;
    Result ConfigureFaults(const ConfigureFaultsRequest&) override;
    void Stop();

  private:
    DiagnosticState state_;
};
} // namespace tcu::diagnostic::service
