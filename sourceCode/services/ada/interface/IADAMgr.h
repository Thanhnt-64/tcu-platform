#pragma once

#include "Binder.h"
#include <cstddef>
#include <cstdint>
#include <string>

namespace tcu::ada {
// Draft tester-facing error-path profile; no bus/route/session fields required.
inline constexpr std::size_t maxIdentityBytes = 64;
inline constexpr std::size_t maxUdsBytes = 4095;
inline constexpr std::size_t maxDetailBytes = 160;
enum class Addressing : std::uint8_t { Unspecified = 0, Physical = 1, Functional = 2 };
enum class Error : std::uint8_t {
    NotImplemented = 1, InvalidRequest = 2, UnknownTarget = 3, UnsupportedOperation = 4,
    RemoteUnavailable = 5, RemoteTimeout = 6, RemoteRejected = 7, InvalidResponse = 8
};
struct Request {
    std::string request_id;
    Addressing addressing = Addressing::Unspecified;
    std::string target;
    ipc::Bytes uds_request;
};
struct Result {
    std::string request_id;
    Error error = Error::NotImplemented;
    std::string detail;
};
class IADAMgr {
  public:
    virtual ~IADAMgr();
    // One synchronous final result. This review profile has no success/raw
    // response representation until the RemoteDiag backend contract supports it.
    virtual Result Execute(const Request&) = 0;
};
enum class Operation : ipc::OperationId { Execute = 1 };
class ADAProxy final : public ipc::rpc::ServiceProxy<IADAMgr> {
  public:
    using ServiceProxy::ServiceProxy;
    Result Execute(const Request&) override;
};
class ADAStub final : public ipc::rpc::ServiceStub<IADAMgr> {
  public:
    using ServiceStub::ServiceStub;
  private:
    ipc::rpc::Reply onTransact(ipc::OperationId, const ipc::Bytes&) override;
};
struct ADAApi {
    static constexpr ipc::ServiceId id = 0x1101;
    static constexpr const char* name = "tcu.ada";
    using Interface = IADAMgr;
    using Proxy = ADAProxy;
    using Stub = ADAStub;
};
} // namespace tcu::ada
