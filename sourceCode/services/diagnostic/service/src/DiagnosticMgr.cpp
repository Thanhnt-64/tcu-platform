#include "DiagnosticMgr.h"
#include "support/CallerContext.h"
#include <cstdlib>

namespace tcu::diagnostic::service {
DiagnosticMgr::DiagnosticMgr(ipc::rpc::Binder&)
    : state_(std::getenv("TCU_DIAG_STATE_DIR") ? std::getenv("TCU_DIAG_STATE_DIR") : "") {
}
DiagnosticMgr::~DiagnosticMgr() {
    Stop();
}
std::shared_ptr<DiagnosticMgr> DiagnosticMgr::create(ipc::rpc::Binder& binder) {

    return std::make_shared<DiagnosticMgr>(binder);
}
ExecutionResult DiagnosticMgr::Execute(const ExecutionRequest& request) {
    return state_.Execute(request);
}
CapabilitiesResult DiagnosticMgr::GetCapabilities(const RequestContext& request) {
    return state_.GetCapabilities(request);
}
StateResult DiagnosticMgr::GetState(const RequestContext& request) {
    return state_.GetState(request);
}
Result DiagnosticMgr::SetLiveFixture(const SetLiveFixtureRequest& request) {
    return state_.SetLiveFixture(request);
}
Result DiagnosticMgr::ReplaceDtcDataset(const ReplaceDtcDatasetRequest& request) {
    return state_.ReplaceDtcDataset(request);
}
Result DiagnosticMgr::ResetFixture(const ResetFixtureRequest& request) {
    return state_.ResetFixture(request);
}
Result DiagnosticMgr::ConfigureFaults(const ConfigureFaultsRequest& request) {
    return state_.ConfigureFaults(request);
}
void DiagnosticMgr::Stop() {
    state_.Stop();
}
} // namespace tcu::diagnostic::service
