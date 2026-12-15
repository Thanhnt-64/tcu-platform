#include "RemoteDiagMgr.h"
#include "RemoteDiagInputMgr.h"
#include "Log.h"
#include <iostream>

namespace tcu::remotediag::service {
namespace {
ExecutionResult MissingBackend(const std::string& request_id) {
    return {request_id, Error::NotImplemented, "Draft only: Diagnostic/MCU backend is not connected"};
}
ExecutionResult Invalid(const std::string& request_id) {
    return {request_id, Error::InvalidArgument, "Missing or invalid execution/context fields"};
}
bool ValidIdentity(const std::string& value) {
    return !value.empty() && value.size() <= maxIdentityBytes;
}
} // namespace

std::shared_ptr<RemoteDiagMgr> RemoteDiagMgr::create(ipc::rpc::Binder binder) {
    auto service = std::make_shared<RemoteDiagMgr>(binder);
    binder.onDisconnect([weak = std::weak_ptr<RemoteDiagMgr>(service)](ipc::EndpointId peer) {
        if (auto owner = weak.lock())
            owner->input_mgr_->OnPeerDisconnected({peer});
    });
    return service;
}
RemoteDiagMgr::RemoteDiagMgr(ipc::rpc::Binder binder)
    : binder_(binder), input_mgr_(std::make_unique<RemoteDiagInputMgr>(main_looper_, *this)),
      main_thread_([this] { main_looper_.loop(); }) {}
RemoteDiagMgr::~RemoteDiagMgr() {
    Stop();
}
void RemoteDiagMgr::Run() {
    // READY means the review API is published; no diagnostic backend is ready.
    std::cout << "READY remotediag draft" << std::endl;
    binder_.waitForSignal();
    Stop(); // Join on the owner thread before Process starts tearing down IPC.
}
void RemoteDiagMgr::Stop() {
    std::call_once(stop_once_, [this] {
        input_mgr_->Deactivate(); // No callback can post a target reference after this barrier.
        main_looper_.quit();
        main_thread_.join();     // Drain messages before destroying InputMgr/Handler.
    });
}
ExecutionResult RemoteDiagMgr::Execute(const ExecutionRequest& request) {
    if (!ValidIdentity(request.request_id) || !ValidIdentity(request.target) ||
        (request.route != Route::Local && request.route != Route::External) ||
        (request.addressing != Addressing::Physical && request.addressing != Addressing::Functional) ||
        request.uds_request.empty() || request.uds_request.size() > maxUdsBytes)
        return Invalid(request.request_id);
    // No route discovery, PN, ISO-TP, timer policy or ECU request is invented.
    IPC_LOG_INFO_AS("RemoteDiagMgr", "Execute received; no backend dispatch");
    return MissingBackend(request.request_id);
}
ExecutionResult RemoteDiagMgr::ContinueReceive(const ReceiveRequest& request) {
    if (!ValidIdentity(request.request_id) || !ValidIdentity(request.context_id))
        return Invalid(request.request_id);
    return MissingBackend(request.request_id);
}
CancelResult RemoteDiagMgr::Cancel(const CancelRequest& request) {
    if (!ValidIdentity(request.request_id) || !ValidIdentity(request.context_id))
        return Invalid(request.request_id);
    return MissingBackend(request.request_id); // No claim of cancellation/rollback success.
}
void RemoteDiagMgr::HandlePeerDisconnected(const PeerDisconnectedEvent& event) {
    // A disconnected peer may be a tester; it is not automatically an MCU failure.
    IPC_LOG_INFO_AS("RemoteDiagMgr", "Peer disconnected on MainLooper peer=" << event.peer);
}
void RemoteDiagMgr::HandleConfigurationChanged(const ConfigurationChangedEvent& event) {
    // Config subscription and active-profile adoption are a later increment.
    IPC_LOG_INFO_AS("RemoteDiagMgr", "Config notice on MainLooper revision=" << event.revision);
}
} // namespace tcu::remotediag::service

// Temporary review executable, kept here to preserve the requested six-file
// source scope. Split the composition root when agreeing the final template.
#ifdef TCU_REMOTEDIAG_SERVICE_MAIN
#include "Application.h"
int main(int argc, char** argv) {
    return ipc::rpc::runService<tcu::remotediag::RemoteDiagApi,
                               tcu::remotediag::service::RemoteDiagMgr>(
        argc, argv, "remotediag", tcu::remotediag::RemoteDiagApi::name,
        [](tcu::remotediag::service::RemoteDiagMgr& service) { service.Run(); });
}
#endif
