#include "IADAMgr.h"
#include "Log.h"
#include <stdexcept>
#include <utility>

namespace tcu::ada {
namespace {
constexpr std::uint8_t schemaVersion = 1;
constexpr std::size_t maxWireBytes = 1 + 2 * (2 + maxIdentityBytes) + 1 + 2 + maxUdsBytes;
class Writer {
  public:
    ipc::Bytes bytes{schemaVersion};
    void Byte(std::uint8_t value) { bytes.push_back(value); }
    void Field(const ipc::Bytes& value, std::size_t limit) {
        if (value.size() > limit)
            throw std::invalid_argument("ADA field too long");
        Byte(static_cast<std::uint8_t>(value.size() >> 8));
        Byte(static_cast<std::uint8_t>(value.size()));
        bytes.insert(bytes.end(), value.begin(), value.end());
    }
    void Text(const std::string& value, std::size_t limit = maxIdentityBytes) {
        if (value.size() > limit)
            throw std::invalid_argument("ADA text too long");
        Field(ipc::Bytes(value.begin(), value.end()), limit);
    }
};
class Reader {
  public:
    explicit Reader(const ipc::Bytes& bytes) : bytes_(bytes) {
        if (bytes.size() > maxWireBytes || Byte() != schemaVersion)
            throw std::invalid_argument("ADA schema/size mismatch");
    }
    std::uint8_t Byte() {
        if (position_ == bytes_.size())
            throw std::invalid_argument("ADA truncated payload");
        return bytes_[position_++];
    }
    ipc::Bytes Field(std::size_t limit) {
        const auto high = Byte();
        const std::size_t count = (static_cast<std::size_t>(high) << 8) | Byte();
        if (count > limit || count > bytes_.size() - position_)
            throw std::invalid_argument("ADA invalid field length");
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
            throw std::invalid_argument("ADA trailing payload");
    }
  private:
    const ipc::Bytes& bytes_;
    std::size_t position_ = 0;
};
ipc::Bytes EncodeRequest(const Request& request) {
    if (static_cast<unsigned>(request.addressing) > 2)
        throw std::invalid_argument("ADA unknown addressing");
    Writer out;
    out.Text(request.request_id);
    out.Byte(static_cast<std::uint8_t>(request.addressing));
    out.Text(request.target);
    out.Field(request.uds_request, maxUdsBytes);
    return std::move(out.bytes);
}
Request DecodeRequest(const ipc::Bytes& payload) {
    Reader in(payload);
    Request request;
    request.request_id = in.Text();
    const auto addressing = in.Byte();
    if (addressing > 2)
        throw std::invalid_argument("ADA unknown addressing");
    request.addressing = static_cast<Addressing>(addressing);
    request.target = in.Text();
    request.uds_request = in.Field(maxUdsBytes);
    in.Finish();
    return request;
}
ipc::Bytes EncodeResult(const Result& result) {
    Writer out;
    out.Text(result.request_id);
    out.Byte(static_cast<std::uint8_t>(result.error));
    out.Text(result.detail, maxDetailBytes);
    return std::move(out.bytes);
}
Result DecodeResult(const ipc::Bytes& payload, const std::string& request_id) {
    Reader in(payload);
    Result result;
    result.request_id = in.Text();
    const auto error = in.Byte();
    if (error < 1 || error > 8)
        throw std::invalid_argument("ADA unknown result code");
    result.error = static_cast<Error>(error);
    result.detail = in.Text(maxDetailBytes);
    in.Finish();
    if (result.request_id != request_id)
        throw std::invalid_argument("ADA result request mismatch");
    return result;
}
} // namespace
IADAMgr::~IADAMgr() = default;
Result ADAProxy::Execute(const Request& request) {
    return DecodeResult(transact(Operation::Execute, EncodeRequest(request)), request.request_id);
}
ipc::rpc::Reply ADAStub::onTransact(ipc::OperationId operation, const ipc::Bytes& payload) {
    // Trusted Driver endpoint metadata for trace only, not service authorization.
    const auto caller = ipc::rpc::Binder::callingPeer();
    IPC_LOG_DEBUG_AS("ADAStub", "caller=" << caller << " operation=" << operation);
    if (operation != static_cast<ipc::OperationId>(Operation::Execute))
        return {ipc::Status::NotFound, {}};
    return {ipc::Status::Ok, EncodeResult(service_->Execute(DecodeRequest(payload)))};
}
} // namespace tcu::ada
