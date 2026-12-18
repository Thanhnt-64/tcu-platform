#include "ADAMgr.h"
#include "ADAInputMgr.h"
#include "IRemoteDiagMgr.h"
#include "Log.h"
#include <iostream>
#include <optional>

namespace tcu::ada::service {
namespace {
Result Fail(const Request& request, Error error, const char* detail) {
    return {request.request_id, error, detail};
}
std::optional<Result> Validate(const Request& request) {
    if (request.request_id.empty() || request.request_id.size() > maxIdentityBytes ||
        request.target.empty() || request.target.size() > maxIdentityBytes ||
        request.uds_request.empty() || request.uds_request.size() > maxUdsBytes ||
        (request.addressing != Addressing::Physical && request.addressing != Addressing::Functional))
        return Fail(request, Error::InvalidRequest, "Missing or invalid tester request fields");
    if (request.target != "CURRENT_TCU")
        return Fail(request, Error::UnknownTarget, "Logical target is absent from the draft target catalog");
    if (request.addressing == Addressing::Functional)
        return Fail(request, Error::NotImplemented, "Functional operation policy is not implemented");
    if (request.uds_request[0] != 0x22)
        return Fail(request, Error::UnsupportedOperation, "Draft supports only ReadDataByIdentifier");
    if (request.uds_request.size() < 3 || request.uds_request.size() % 2 == 0)
        return Fail(request, Error::InvalidRequest, "ReadDataByIdentifier requires complete two-byte DIDs");
    if (request.uds_request.size() != 3)
        return Fail(request, Error::NotImplemented, "Multiple-DID execution is outside the draft profile");
    if (request.uds_request[1] != 0xf1 || request.uds_request[2] != 0x90)
        return Fail(request, Error::UnsupportedOperation, "Draft supports only DID F190");
    return std::nullopt;
}
} // namespace
std::shared_ptr<ADAMgr> ADAMgr::create(ipc::rpc::Binder binder) {
    auto service = std::make_shared<ADAMgr>(binder);
    binder.onDisconnect([weak = std::weak_ptr<ADAMgr>(service)](ipc::EndpointId peer) {
        if (auto owner = weak.lock())
            owner->input_mgr_->OnPeerDisconnected({peer});
    });
    return service;
}
ADAMgr::ADAMgr(ipc::rpc::Binder binder)
    : binder_(binder), input_mgr_(std::make_unique<ADAInputMgr>(main_looper_, *this)),
      main_thread_([this] { main_looper_.loop(); }) {}
ADAMgr::~ADAMgr() { Stop(); }
void ADAMgr::Run() {
    std::cout << "READY ada draft" << std::endl;
    binder_.waitForSignal();
    Stop();
}
void ADAMgr::Stop() {
    std::call_once(stop_once_, [this] {
        input_mgr_->Deactivate();
        main_looper_.quit();
        main_thread_.join();
    });
}
Result ADAMgr::Execute(const Request& request) {
    if (auto error = Validate(request))
        return *error; // Validation failures never resolve/call RemoteDiag.
    try {
        // Resolve for this invocation; do not retain a provider address across
        // its restart and do not retry a diagnostic mutation on RPC failure.
        auto remote = binder_.getService<tcu::remotediag::RemoteDiagApi>();
        tcu::remotediag::ExecutionRequest execution{
            request.request_id, tcu::remotediag::Route::Local,
            tcu::remotediag::Addressing::Physical, request.target, request.uds_request};
        IPC_LOG_INFO_AS("ADAMgr", "Forward Execute to RemoteDiag once");
        const auto result = remote.Execute(execution);
        switch (result.error) {
        case tcu::remotediag::Error::NotImplemented:
            return Fail(request, Error::NotImplemented, "RemoteDiag has no Diagnostic/MCU backend yet");
        case tcu::remotediag::Error::InvalidArgument:
            return Fail(request, Error::RemoteRejected, "RemoteDiag rejected the resolved execution envelope");
        }
        return Fail(request, Error::InvalidResponse, "Unsupported RemoteDiag result");
    } catch (const ipc::rpc::Error& error) {
        if (error.code() == ipc::rpc::ErrorCode::Timeout)
            return Fail(request, Error::RemoteTimeout, "RemoteDiag RPC deadline expired; no automatic retry");
        return Fail(request, Error::RemoteUnavailable, "RemoteDiag resolve/call failed; no automatic retry");
    } catch (const std::invalid_argument&) {
        return Fail(request, Error::InvalidResponse, "Invalid RemoteDiag reply envelope");
    }
}
void ADAMgr::HandlePeerDisconnected(const PeerDisconnectedEvent& event) {
    IPC_LOG_INFO_AS("ADAMgr", "Peer disconnected on MainLooper peer=" << event.peer);
}
void ADAMgr::HandleConfigurationChanged(const ConfigurationChangedEvent& event) {
    IPC_LOG_INFO_AS("ADAMgr", "Config notice on MainLooper revision=" << event.revision);
}
} // namespace tcu::ada::service

#ifdef TCU_ADA_SERVICE_MAIN
#include "Application.h"
int main(int argc, char** argv) {
    return ipc::rpc::runService<tcu::ada::ADAApi, tcu::ada::service::ADAMgr>(
        argc, argv, "ada", tcu::ada::ADAApi::name,
        [](tcu::ada::service::ADAMgr& service) { service.Run(); });
}
#endif
