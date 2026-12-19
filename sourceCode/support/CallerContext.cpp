#include "CallerContext.h"
#include "Error.h"
#include <optional>
namespace tcu::ipccontext {
namespace {
thread_local std::optional<Peer> caller;
void Bound(const ipc::Bytes& bytes) {
    if (bytes.size() > 64000)
        throw PayloadError("Native payload exceeds bound");
}
} // namespace
std::string InstanceId(ipc::EndpointId endpoint) {
    if (!endpoint)
        throw std::logic_error("Native endpoint is not registered");
    return "endpoint-" + std::to_string(endpoint);
}
CallingPeerScope::CallingPeerScope(const Peer& value) {
    had_previous_ = caller.has_value();
    if (caller)
        previous_ = *caller;
    caller = value;
}
CallingPeerScope::~CallingPeerScope() {
    if (had_previous_)
        caller = std::move(previous_);
    else
        caller.reset();
}
Peer CurrentCaller() {
    if (!caller)
        throw std::logic_error("No native Binder invocation context");
    return *caller;
}
OutboundCall PrepareCall(support::Deadline end, const ipc::Bytes& body) {
    Bound(body);
    if (end <= support::NowNs())
        throw ipc::rpc::Error(ipc::rpc::ErrorCode::Timeout, "Call deadline expired");
    ipc::Bytes wire{0, 2};
    wire.insert(wire.end(), body.begin(), body.end());
    Bound(wire);
    return {std::move(wire)};
}
ipc::Bytes ReadReply(const ipc::Bytes& body) {
    Bound(body);
    if (body.size() < 2 || body[0] != 0 || body[1] != 2)
        throw PayloadError("Native payload schema mismatch");
    return {body.begin() + 2, body.end()};
}
ReceivedCall ReadCall(const ipc::rpc::Context& context, const ipc::Bytes& body) {
    Bound(body);
    if (body.size() < 2 || body[0] != 0 || body[1] != 2)
        throw PayloadError("Native payload schema mismatch");
    return {{body.begin() + 2, body.end()}, {InstanceId(context.caller), context.caller}};
}
ipc::Bytes WriteReply(const ipc::Bytes& body) {
    Bound(body);
    ipc::Bytes wire{0, 2};
    wire.insert(wire.end(), body.begin(), body.end());
    Bound(wire);
    return wire;
}
} // namespace tcu::ipccontext
