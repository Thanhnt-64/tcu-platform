#pragma once
#include <nlohmann/json.hpp>
#include <memory>
#include <string>
namespace tcu::diagnostic::service {
// Private business boundary. The manager supplies the authenticated Runtime
// role; tests may exercise the state machine without replacing wire transport.
class DiagnosticState {
  public:
    using Json = nlohmann::json;
    explicit DiagnosticState(const std::string& state_directory);
    ~DiagnosticState();
    DiagnosticState(const DiagnosticState&) = delete;
    DiagnosticState& operator=(const DiagnosticState&) = delete;
    Json Handle(const Json& request, const std::string& authenticated_role);
    void Stop();
  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::diagnostic::service
