#pragma once
#include "IService.h"
#include "Utilities.h"
#include <stdexcept>
#include <string>
namespace tcu::ipccontext {
struct Peer {
    std::string instance;
    ipc::EndpointId endpoint = 0;
};
class PayloadError : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};
struct OutboundCall {
    ipc::Bytes wire;
};
struct ReceivedCall {
    ipc::Bytes payload;
    Peer caller;
};
class CallingPeerScope {
  public:
    explicit CallingPeerScope(const Peer&);
    ~CallingPeerScope();
    CallingPeerScope(const CallingPeerScope&) = delete;
    CallingPeerScope& operator=(const CallingPeerScope&) = delete;

  private:
    Peer previous_;
    bool had_previous_ = false;
};
Peer CurrentCaller();
std::string InstanceId(ipc::EndpointId);
// Only bounded payload encoding and native invocation context. Routing,
// correlation, executors and connection lifecycle remain in binderSocket.
OutboundCall PrepareCall(support::Deadline, const ipc::Bytes&);
ipc::Bytes ReadReply(const ipc::Bytes&);
ReceivedCall ReadCall(const ipc::rpc::Context&, const ipc::Bytes&);
ipc::Bytes WriteReply(const ipc::Bytes&);
} // namespace tcu::ipccontext
