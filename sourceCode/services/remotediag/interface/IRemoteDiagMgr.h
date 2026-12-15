#pragma once

#include "Binder.h"
#include <cstddef>
#include <cstdint>
#include <string>

namespace tcu::remotediag {

// IPC review profile v1, not the final ADA/MCU diagnostic contract.
inline constexpr std::size_t maxIdentityBytes = 64;
inline constexpr std::size_t maxUdsBytes = 4095;
inline constexpr std::size_t maxDetailBytes = 160;
enum class Route : std::uint8_t { Unspecified = 0, Local = 1, External = 2 };
enum class Addressing : std::uint8_t { Unspecified = 0, Physical = 1, Functional = 2 };
enum class Error : std::uint8_t { NotImplemented = 1, InvalidArgument = 2 };

struct ExecutionRequest {
    std::string request_id;
    Route route = Route::Unspecified;
    Addressing addressing = Addressing::Unspecified;
    std::string target;
    ipc::Bytes uds_request;
};
struct ReceiveRequest { std::string request_id; std::string context_id; };
struct CancelRequest { std::string request_id; std::string context_id; };
struct ExecutionResult {
    std::string request_id;
    Error error = Error::NotImplemented;
    std::string detail;
};
using CancelResult = ExecutionResult;

class IRemoteDiagMgr {
  public:
    virtual ~IRemoteDiagMgr();
    virtual ExecutionResult Execute(const ExecutionRequest&) = 0;
    // Keep the existing backend context; never retransmit the main UDS request.
    virtual ExecutionResult ContinueReceive(const ReceiveRequest&) = 0;
    // Cancellation cannot undo an ECU side effect already performed.
    virtual CancelResult Cancel(const CancelRequest&) = 0;
};

enum class Operation : ipc::OperationId { Execute = 1, ContinueReceive = 2, Cancel = 3 };

class RemoteDiagProxy final : public ipc::rpc::ServiceProxy<IRemoteDiagMgr> {
  public:
    using ServiceProxy::ServiceProxy;
    ExecutionResult Execute(const ExecutionRequest&) override;
    ExecutionResult ContinueReceive(const ReceiveRequest&) override;
    CancelResult Cancel(const CancelRequest&) override;
};

class RemoteDiagStub final : public ipc::rpc::ServiceStub<IRemoteDiagMgr> {
  public:
    using ServiceStub::ServiceStub;
  private:
    ipc::rpc::Reply onTransact(ipc::OperationId, const ipc::Bytes&) override;
};

struct RemoteDiagApi {
    // Draft allocations; avoid the upstream demo IDs 1 and 2.
    static constexpr ipc::ServiceId id = 0x1001;
    static constexpr const char* name = "tcu.remotediag";
    using Interface = IRemoteDiagMgr;
    using Proxy = RemoteDiagProxy;
    using Stub = RemoteDiagStub;
};

} // namespace tcu::remotediag
