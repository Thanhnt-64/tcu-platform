#include "IADAMgr.h"
#include "BinaryCodec.h"
#include "BinderAuth.h"
#include <stdexcept>

namespace tcu::ada {
namespace {
using support::Reader;
using support::Writer;
void Write(Writer&, const Request&);
Request ReadRequest(Reader&);
void Write(Writer&, const Response&);
Response ReadResponse(Reader&);
void Write(Writer&, const PartialData&);
PartialData ReadPartialData(Reader&);
void Write(Writer&, const Result&);
Result ReadResult(Reader&);
void Write(Writer&, const StatsRequest&);
StatsRequest ReadStatsRequest(Reader&);
void Write(Writer&, const Stats&);
Stats ReadStats(Reader&);
void Write(Writer& out, const Request& value) {
    out.Text(value.request_id, 64);
    if (static_cast<unsigned>(value.addressing) > 2)
        throw std::invalid_argument("Unknown enum value");
    out.U8(static_cast<std::uint8_t>(value.addressing));
    out.Text(value.target, 64);
    out.Blob(value.uds_request, 4095);
    out.I64(value.call_deadline);
}
Request ReadRequest(Reader& in) {
    Request value;
    value.request_id = in.Text(64);
    const auto addressing = in.U8();
    if (addressing > 2)
        throw std::invalid_argument("Unknown enum value");
    value.addressing = static_cast<Addressing>(addressing);
    value.target = in.Text(64);
    value.uds_request = in.Blob(4095);
    value.call_deadline = in.I64();
    return value;
}
void Write(Writer& out, const Response& value) {
    out.Text(value.source_ecu, 64);
    out.U16(value.bus_id);
    out.U16(value.responder_id);
    out.Blob(value.uds, 4095);
    if (static_cast<unsigned>(value.response_kind) > 3)
        throw std::invalid_argument("Unknown enum value");
    out.U8(static_cast<std::uint8_t>(value.response_kind));
    out.Text(value.validation_error, 256);
}
Response ReadResponse(Reader& in) {
    Response value;
    value.source_ecu = in.Text(64);
    value.bus_id = in.U16();
    value.responder_id = in.U16();
    value.uds = in.Blob(4095);
    const auto response_kind = in.U8();
    if (response_kind > 3)
        throw std::invalid_argument("Unknown enum value");
    value.response_kind = static_cast<ResponseKind>(response_kind);
    value.validation_error = in.Text(256);
    return value;
}
void Write(Writer& out, const PartialData& value) {
    out.U16(value.bus_id);
    out.U16(value.responder_id);
    out.U32(value.response_id);
    out.U32(value.expected_length);
    out.U32(value.received_length);
    out.Blob(value.prefix, 4095);
    out.Text(value.cause, 64);
}
PartialData ReadPartialData(Reader& in) {
    PartialData value;
    value.bus_id = in.U16();
    value.responder_id = in.U16();
    value.response_id = in.U32();
    value.expected_length = in.U32();
    value.received_length = in.U32();
    value.prefix = in.Blob(4095);
    value.cause = in.Text(64);
    return value;
}
void Write(Writer& out, const Result& value) {
    out.Text(value.request_id, 64);
    if (static_cast<unsigned>(value.error) > 20)
        throw std::invalid_argument("Unknown enum value");
    out.U8(static_cast<std::uint8_t>(value.error));
    out.Text(value.detail, 256);
    out.Count(value.responses.size(), 6);
    for (const auto& item : value.responses) {
        Write(out, item);
    }
    out.Count(value.partial_data.size(), 6);
    for (const auto& item : value.partial_data) {
        Write(out, item);
    }
    out.Bool(value.suppressed);
    out.Text(value.cleanup_error, 256);
}
Result ReadResult(Reader& in) {
    Result value;
    value.request_id = in.Text(64);
    const auto error = in.U8();
    if (error > 20)
        throw std::invalid_argument("Unknown enum value");
    value.error = static_cast<Error>(error);
    value.detail = in.Text(256);
    const auto responsesCount = in.Count(6);
    for (std::size_t i = 0; i < responsesCount; ++i) {
        value.responses.push_back(ReadResponse(in));
    }
    const auto partial_dataCount = in.Count(6);
    for (std::size_t i = 0; i < partial_dataCount; ++i) {
        value.partial_data.push_back(ReadPartialData(in));
    }
    value.suppressed = in.Bool();
    value.cleanup_error = in.Text(256);
    return value;
}
void Write(Writer& out, const StatsRequest& value) {
    out.I64(value.call_deadline);
}
StatsRequest ReadStatsRequest(Reader& in) {
    StatsRequest value;
    value.call_deadline = in.I64();
    return value;
}
void Write(Writer& out, const Stats& value) {
    if (static_cast<unsigned>(value.error) > 20)
        throw std::invalid_argument("Unknown enum value");
    out.U8(static_cast<std::uint8_t>(value.error));
    out.Bool(value.active);
    out.U32(value.queued);
    out.U64(value.dispatch_count);
}
Stats ReadStats(Reader& in) {
    Stats value;
    const auto error = in.U8();
    if (error > 20)
        throw std::invalid_argument("Unknown enum value");
    value.error = static_cast<Error>(error);
    value.active = in.Bool();
    value.queued = in.U32();
    value.dispatch_count = in.U64();
    return value;
}
} // namespace
IADAMgr::~IADAMgr() = default;
const char* ToString(Error error) {
    static constexpr const char* names[] = {"OK",
                                            "INVALID_REQUEST",
                                            "UNKNOWN_TARGET",
                                            "UNSUPPORTED_OPERATION",
                                            "ACCESS_DENIED",
                                            "RESPONSE_TIMEOUT",
                                            "INVALID_RESPONSE",
                                            "CANCELLED",
                                            "CONFIGURATION_ERROR",
                                            "NETWORK_PREPARATION_FAILED",
                                            "SESSION_PREPARATION_FAILED",
                                            "BACKEND_UNAVAILABLE",
                                            "RESOURCE_EXHAUSTED",
                                            "REMOTE_ERROR",
                                            "ECU_NEGATIVE_RESPONSE",
                                            "PARTIAL_RESPONSE",
                                            "CLEANUP_FAILED",
                                            "REQUEST_ID_CONFLICT",
                                            "QUEUE_FULL",
                                            "QUEUE_TIMEOUT",
                                            "INTERRUPTED"};
    const auto index = static_cast<unsigned>(error);
    return index < sizeof(names) / sizeof(names[0]) ? names[index] : "UNKNOWN_ERROR";
}
Result ADAProxy::Execute(const Request& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              ADAApi::id,
                                              ADAApi::name,
                                              static_cast<ipc::OperationId>(Operation::Execute),
                                              request.call_deadline,
                                              body.bytes);
    const auto wire =
        transact(Operation::Execute, call.wire, support::Remaining(request.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported service payload schema");
    auto result = ReadResult(in);
    in.Finish();
    if (result.request_id != request.request_id)
        throw std::invalid_argument("Reply request identity mismatch");
    return result;
}
Stats ADAProxy::GetStats(const StatsRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              ADAApi::id,
                                              ADAApi::name,
                                              static_cast<ipc::OperationId>(Operation::GetStats),
                                              request.call_deadline,
                                              body.bytes);
    const auto wire =
        transact(Operation::GetStats, call.wire, support::Remaining(request.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported service payload schema");
    auto result = ReadStats(in);
    in.Finish();
    return result;
}
ipc::rpc::Reply ADAStub::onTransact(ipc::OperationId operation, const ipc::Bytes& wire) {
    try {
        const auto call = security::DecodeRequest(context(), ADAApi::name, operation, wire);
        security::CallingPeerScope caller(call.caller);
        Reader in(call.payload);
        if (in.U16() != 1)
            throw std::invalid_argument("Unsupported service payload schema");
        Writer out;
        out.U16(1);
        switch (static_cast<Operation>(operation)) {
        case Operation::Execute: {
            const auto request = ReadRequest(in);
            in.Finish();
            Write(out, service_->Execute(request));
            break;
        }
        case Operation::GetStats: {
            const auto request = ReadStatsRequest(in);
            in.Finish();
            Write(out, service_->GetStats(request));
            break;
        }
        default:
            return {ipc::Status::NotFound, {}};
        }
        return {ipc::Status::Ok, security::EncodeReply(call, out.bytes)};

    } catch (const security::AuthenticationError&) {
        return {ipc::Status::PermissionDenied, {}};
    }
}
} // namespace tcu::ada
