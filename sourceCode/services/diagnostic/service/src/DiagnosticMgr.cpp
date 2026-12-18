#include "DiagnosticMgr.h"
#include "support/BinderAuth.h"
#include <cstdlib>

namespace tcu::diagnostic::service {
DiagnosticMgr::DiagnosticMgr(ipc::rpc::Binder&)
    : state_(std::getenv("TCU_DIAG_STATE_DIR") ? std::getenv("TCU_DIAG_STATE_DIR") : "") {
}
DiagnosticMgr::~DiagnosticMgr() {
    Stop();
}
std::shared_ptr<DiagnosticMgr> DiagnosticMgr::create(ipc::rpc::Binder& binder) {
    (void)security::InstanceId(); // Validate trusted configuration before publication.

    return std::make_shared<DiagnosticMgr>(binder);
}
ExecutionResult DiagnosticMgr::Execute(const ExecutionRequest& request) {
    return state_.Execute(request, security::CurrentCaller().role);
}
CapabilitiesResult DiagnosticMgr::GetCapabilities(const RequestContext& request) {
    return state_.GetCapabilities(request, security::CurrentCaller().role);
}
StateResult DiagnosticMgr::GetState(const RequestContext& request) {
    return state_.GetState(request, security::CurrentCaller().role);
}
Result DiagnosticMgr::SetLiveFixture(const SetLiveFixtureRequest& request) {
    return state_.SetLiveFixture(request, security::CurrentCaller().role);
}
Result DiagnosticMgr::ReplaceDtcDataset(const ReplaceDtcDatasetRequest& request) {
    return state_.ReplaceDtcDataset(request, security::CurrentCaller().role);
}
Result DiagnosticMgr::ResetFixture(const ResetFixtureRequest& request) {
    return state_.ResetFixture(request, security::CurrentCaller().role);
}
Result DiagnosticMgr::ConfigureFaults(const ConfigureFaultsRequest& request) {
    return state_.ConfigureFaults(request, security::CurrentCaller().role);
}
void DiagnosticMgr::Stop() {
    state_.Stop();
}
} // namespace tcu::diagnostic::service
