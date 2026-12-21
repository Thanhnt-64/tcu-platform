#pragma once

#include "Types.h"
#include <memory>
#include <string>

namespace tcu::diagnostic::service {
// Internal debug profile, no authentication/role parameter. This private
// boundary also permits pure DTO state-machine tests without a fake transport.
class DiagnosticState {
  public:
    explicit DiagnosticState(const std::string& state_directory);
    ~DiagnosticState();
    DiagnosticState(const DiagnosticState&) = delete;
    DiagnosticState& operator=(const DiagnosticState&) = delete;
    ExecutionResult Execute(const ExecutionRequest&);
    CapabilitiesResult GetCapabilities(const RequestContext&);
    StateResult GetState(const RequestContext&);
    Result SetLiveFixture(const SetLiveFixtureRequest&);
    Result ReplaceDtcDataset(const ReplaceDtcDatasetRequest&);
    Result ResetFixture(const ResetFixtureRequest&);
    Result ConfigureFaults(const ConfigureFaultsRequest&);
    void Stop();

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::diagnostic::service
