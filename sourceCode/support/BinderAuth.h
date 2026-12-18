#pragma once

#include "IService.h"
#include "Utilities.h"
#include <array>
#include <stdexcept>
#include <string>

namespace tcu::security {
// Authentication is a payload concern, not an RPC runtime. Native typed
// ServiceProxy/ServiceStub call these helpers in their own binding .cpp files.
struct Peer {
    std::string role;
    std::string instance;
    ipc::EndpointId endpoint = 0;
};
class AuthenticationError : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};
struct OutboundCall {
    ipc::Bytes wire;
    std::string actor;
    std::string nonce;
    std::array<std::uint8_t, 32> proof{};
};
struct VerifiedCall {
    ipc::Bytes payload;
    Peer caller;
    std::string actor;
    std::string nonce;
    std::array<std::uint8_t, 32> proof{};
};
class CallingPeerScope {
  public:
    explicit CallingPeerScope(const Peer& peer);
    ~CallingPeerScope();
    CallingPeerScope(const CallingPeerScope&) = delete;
    CallingPeerScope& operator=(const CallingPeerScope&) = delete;

  private:
    Peer previous_;
    bool hadPrevious_ = false;
};
Peer CurrentCaller();
const std::string& InstanceId();
OutboundCall EncodeRequest(ipc::EndpointId caller,
                           ipc::EndpointId callee,
                           ipc::ServiceId service,
                           const std::string& name,
                           ipc::OperationId operation,
                           support::Deadline deadline,
                           const ipc::Bytes& body);
ipc::Bytes DecodeReply(const OutboundCall& call, const ipc::Bytes& wire);
VerifiedCall DecodeRequest(const ipc::rpc::Context& context,
                           const std::string& name,
                           ipc::OperationId operation,
                           const ipc::Bytes& wire);
ipc::Bytes EncodeReply(const VerifiedCall& call, const ipc::Bytes& body);
} // namespace tcu::security
