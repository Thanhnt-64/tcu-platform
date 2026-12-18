#pragma once

#include "Types.h"
#include <memory>
#include <string>

namespace tcu::diagnostic::service {
// The native manager supplies the verified authentication role. This private
// boundary also permits pure DTO state-machine tests without a fake transport.
class DiagnosticState {
  public:
    explicit DiagnosticState(const std::string& state_directory);
    ~DiagnosticState();
    DiagnosticState(const DiagnosticState&) = delete;
    DiagnosticState& operator=(const DiagnosticState&) = delete;
    ExecutionResult Execute(const ExecutionRequest&, const std::string& role);
    CapabilitiesResult GetCapabilities(const RequestContext&, const std::string& role);
    StateResult GetState(const RequestContext&, const std::string& role);
    Result SetLiveFixture(const SetLiveFixtureRequest&, const std::string& role);
    Result ReplaceDtcDataset(const ReplaceDtcDatasetRequest&, const std::string& role);
    Result ResetFixture(const ResetFixtureRequest&, const std::string& role);
    Result ConfigureFaults(const ConfigureFaultsRequest&, const std::string& role);
    void Stop();

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::diagnostic::service
