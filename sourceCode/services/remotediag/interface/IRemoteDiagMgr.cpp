#include "IRemoteDiagMgr.h"
#include "Log.h"
#include <stdexcept>
#include <utility>

namespace tcu::remotediag {
namespace {
constexpr std::uint8_t schemaVersion = 1;
constexpr std::size_t maxWireBytes = 1 + 3 * (2 + maxIdentityBytes) + maxUdsBytes;

// Length-prefixed byte strings, u16 lengths in network byte order. These are
// service payload codecs only; framing/routing/correlation stay in binderSocket.
class Writer {
  public:
    ipc::Bytes bytes{schemaVersion};
    void Byte(std::uint8_t value) { bytes.push_back(value); }
    void Field(const ipc::Bytes& value, std::size_t limit) {
        if (value.size() > limit)
            throw std::invalid_argument("RemoteDiag field too long");
        Byte(static_cast<std::uint8_t>(value.size() >> 8));
        Byte(static_cast<std::uint8_t>(value.size()));
        bytes.insert(bytes.end(), value.begin(), value.end());
    }
    void Text(const std::string& value, std::size_t limit = maxIdentityBytes) {
        if (value.size() > limit)
            throw std::invalid_argument("RemoteDiag text too long");
        Field(ipc::Bytes(value.begin(), value.end()), limit);
    }
};
class Reader {
  public:
    explicit Reader(const ipc::Bytes& bytes) : bytes_(bytes) {
        if (bytes.size() > maxWireBytes || Byte() != schemaVersion)
            throw std::invalid_argument("RemoteDiag schema/size mismatch");
    }
    std::uint8_t Byte() {
        if (position_ == bytes_.size())
            throw std::invalid_argument("RemoteDiag truncated payload");
        return bytes_[position_++];
    }
    ipc::Bytes Field(std::size_t limit) {
        const auto high = Byte();
        const std::size_t count = (static_cast<std::size_t>(high) << 8) | Byte();
        if (count > limit || count > bytes_.size() - position_)
            throw std::invalid_argument("RemoteDiag invalid field length");
        const auto begin = bytes_.begin() + static_cast<std::ptrdiff_t>(position_);
        position_ += count;
        return ipc::Bytes(begin, begin + static_cast<std::ptrdiff_t>(count));
    }
    std::string Text(std::size_t limit = maxIdentityBytes) {
        const auto value = Field(limit);
        return std::string(value.begin(), value.end());
    }
    void Finish() const {
        if (position_ != bytes_.size())
            throw std::invalid_argument("RemoteDiag trailing payload");
    }
  private:
    const ipc::Bytes& bytes_;
    std::size_t position_ = 0;
};

ipc::Bytes Encode(const ExecutionRequest& request) {
    if (static_cast<unsigned>(request.route) > 2 ||
        static_cast<unsigned>(request.addressing) > 2)
        throw std::invalid_argument("RemoteDiag unknown route/addressing");
    Writer out;
    out.Text(request.request_id);
    out.Byte(static_cast<std::uint8_t>(request.route));
    out.Byte(static_cast<std::uint8_t>(request.addressing));
    out.Text(request.target);
    out.Field(request.uds_request, maxUdsBytes);
    return std::move(out.bytes);
}
ExecutionRequest DecodeExecution(const ipc::Bytes& payload) {
    Reader in(payload);
    ExecutionRequest request;
    request.request_id = in.Text();
    const auto route = in.Byte();
    const auto addressing = in.Byte();
    if (route > 2 || addressing > 2)
        throw std::invalid_argument("RemoteDiag unknown route/addressing");
    request.route = static_cast<Route>(route);
    request.addressing = static_cast<Addressing>(addressing);
    request.target = in.Text();
    request.uds_request = in.Field(maxUdsBytes);
    in.Finish();
    return request;
}
template<class Request>
ipc::Bytes EncodeContext(const Request& request) {
    Writer out;
    out.Text(request.request_id);
    out.Text(request.context_id);
    return std::move(out.bytes);
}
template<class Request>
Request DecodeContext(const ipc::Bytes& payload) {
    Reader in(payload);
    Request request;
    request.request_id = in.Text();
    request.context_id = in.Text();
    in.Finish();
    return request;
}
ipc::Bytes EncodeResult(const ExecutionResult& result) {
    Writer out;
    out.Text(result.request_id);
    out.Byte(static_cast<std::uint8_t>(result.error));
    out.Text(result.detail, maxDetailBytes);
    return std::move(out.bytes);
}
ExecutionResult DecodeResult(const ipc::Bytes& payload, const std::string& request_id) {
    Reader in(payload);
    ExecutionResult result;
    result.request_id = in.Text();
    const auto error = in.Byte();
    if (error != static_cast<unsigned>(Error::NotImplemented) &&
        error != static_cast<unsigned>(Error::InvalidArgument))
        throw std::invalid_argument("RemoteDiag unknown result code");
    result.error = static_cast<Error>(error);
    result.detail = in.Text(maxDetailBytes);
    in.Finish();
    if (result.request_id != request_id)
        throw std::invalid_argument("RemoteDiag result request mismatch");
    return result;
}
} // namespace

IRemoteDiagMgr::~IRemoteDiagMgr() = default;

ExecutionResult RemoteDiagProxy::Execute(const ExecutionRequest& request) {
    return DecodeResult(transact(Operation::Execute, Encode(request)), request.request_id);
}
ExecutionResult RemoteDiagProxy::ContinueReceive(const ReceiveRequest& request) {
    return DecodeResult(transact(Operation::ContinueReceive, EncodeContext(request)), request.request_id);
}
CancelResult RemoteDiagProxy::Cancel(const CancelRequest& request) {
    return DecodeResult(transact(Operation::Cancel, EncodeContext(request)), request.request_id);
}
ipc::rpc::Reply RemoteDiagStub::onTransact(ipc::OperationId operation, const ipc::Bytes& payload) {
    // Capture while the framework's synchronous CallingContext is alive.
    // This endpoint identity is correlation metadata, not production authorization.
    const auto caller = ipc::rpc::Binder::callingPeer();
    IPC_LOG_DEBUG_AS("RemoteDiagStub", "caller=" << caller << " operation=" << operation);
    switch (static_cast<Operation>(operation)) {
    case Operation::Execute:
        return {ipc::Status::Ok, EncodeResult(service_->Execute(DecodeExecution(payload)))};
    case Operation::ContinueReceive:
        return {ipc::Status::Ok,
                EncodeResult(service_->ContinueReceive(DecodeContext<ReceiveRequest>(payload)))};
    case Operation::Cancel:
        return {ipc::Status::Ok, EncodeResult(service_->Cancel(DecodeContext<CancelRequest>(payload)))};
    default:
        return {ipc::Status::NotFound, {}};
    }
}
} // namespace tcu::remotediag
