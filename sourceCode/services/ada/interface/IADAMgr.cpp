#include "IADAMgr.h"
#include "services/Deadline.h"
#include "services/Fields.h"
#include <stdexcept>

namespace tcu::ada {
namespace {
void Write(ipc::Bytes&, const Request&);
Request ReadRequest(fields::View&);
void Write(ipc::Bytes&, const Response&);
Response ReadResponse(fields::View&);
void Write(ipc::Bytes&, const PartialData&);
PartialData ReadPartialData(fields::View&);
void Write(ipc::Bytes&, const Result&);
Result ReadResult(fields::View&);
void Write(ipc::Bytes&, const StatsRequest&);
StatsRequest ReadStatsRequest(fields::View&);
void Write(ipc::Bytes&, const Stats&);
Stats ReadStats(fields::View&);
void Write(ipc::Bytes& out, const Request& value) {
    fields::Text(out, value.request_id, 64);
    if (static_cast<unsigned>(value.addressing) > 2)
        throw std::invalid_argument("Unknown enum value");
    fields::U8(out, static_cast<std::uint8_t>(value.addressing));
    fields::Text(out, value.target, 64);
    fields::Blob(out, value.uds_request, 4095);
    fields::I64(out, value.call_deadline);
}
Request ReadRequest(fields::View& in) {
    Request value;
    value.request_id = fields::Text(in, 64);
    const auto addressing = fields::U8(in);
    if (addressing > 2)
        throw std::invalid_argument("Unknown enum value");
    value.addressing = static_cast<Addressing>(addressing);
    value.target = fields::Text(in, 64);
    value.uds_request = fields::Blob(in, 4095);
    value.call_deadline = fields::I64(in);
    return value;
}
void Write(ipc::Bytes& out, const Response& value) {
    fields::Text(out, value.source_ecu, 64);
    fields::U16(out, value.bus_id);
    fields::U16(out, value.responder_id);
    fields::Blob(out, value.uds, 4095);
    if (static_cast<unsigned>(value.response_kind) > 3)
        throw std::invalid_argument("Unknown enum value");
    fields::U8(out, static_cast<std::uint8_t>(value.response_kind));
    fields::Text(out, value.validation_error, 256);
}
Response ReadResponse(fields::View& in) {
    Response value;
    value.source_ecu = fields::Text(in, 64);
    value.bus_id = fields::U16(in);
    value.responder_id = fields::U16(in);
    value.uds = fields::Blob(in, 4095);
    const auto response_kind = fields::U8(in);
    if (response_kind > 3)
        throw std::invalid_argument("Unknown enum value");
    value.response_kind = static_cast<ResponseKind>(response_kind);
    value.validation_error = fields::Text(in, 256);
    return value;
}
void Write(ipc::Bytes& out, const PartialData& value) {
    fields::U16(out, value.bus_id);
    fields::U16(out, value.responder_id);
    fields::U32(out, value.response_id);
    fields::U32(out, value.expected_length);
    fields::U32(out, value.received_length);
    fields::Blob(out, value.prefix, 4095);
    fields::Text(out, value.cause, 64);
}
PartialData ReadPartialData(fields::View& in) {
    PartialData value;
    value.bus_id = fields::U16(in);
    value.responder_id = fields::U16(in);
    value.response_id = fields::U32(in);
    value.expected_length = fields::U32(in);
    value.received_length = fields::U32(in);
    value.prefix = fields::Blob(in, 4095);
    value.cause = fields::Text(in, 64);
    return value;
}
void Write(ipc::Bytes& out, const Result& value) {
    fields::Text(out, value.request_id, 64);
    if (static_cast<unsigned>(value.error) > 20)
        throw std::invalid_argument("Unknown enum value");
    fields::U8(out, static_cast<std::uint8_t>(value.error));
    fields::Text(out, value.detail, 256);
    fields::Count(out, value.responses.size(), 6);
    for (const auto& item : value.responses) {
        Write(out, item);
    }
    fields::Count(out, value.partial_data.size(), 6);
    for (const auto& item : value.partial_data) {
        Write(out, item);
    }
    fields::Bool(out, value.suppressed);
    fields::Text(out, value.cleanup_error, 256);
}
Result ReadResult(fields::View& in) {
    Result value;
    value.request_id = fields::Text(in, 64);
    const auto error = fields::U8(in);
    if (error > 20)
        throw std::invalid_argument("Unknown enum value");
    value.error = static_cast<Error>(error);
    value.detail = fields::Text(in, 256);
    const auto responsesCount = fields::Count(in, 6);
    for (std::size_t i = 0; i < responsesCount; ++i) {
        value.responses.push_back(ReadResponse(in));
    }
    const auto partial_dataCount = fields::Count(in, 6);
    for (std::size_t i = 0; i < partial_dataCount; ++i) {
        value.partial_data.push_back(ReadPartialData(in));
    }
    value.suppressed = fields::Bool(in);
    value.cleanup_error = fields::Text(in, 256);
    return value;
}
void Write(ipc::Bytes& out, const StatsRequest& value) {
    fields::I64(out, value.call_deadline);
}
StatsRequest ReadStatsRequest(fields::View& in) {
    StatsRequest value;
    value.call_deadline = fields::I64(in);
    return value;
}
void Write(ipc::Bytes& out, const Stats& value) {
    if (static_cast<unsigned>(value.error) > 20)
        throw std::invalid_argument("Unknown enum value");
    fields::U8(out, static_cast<std::uint8_t>(value.error));
    fields::Bool(out, value.active);
    fields::U32(out, value.queued);
    fields::U64(out, value.dispatch_count);
}
Stats ReadStats(fields::View& in) {
    Stats value;
    const auto error = fields::U8(in);
    if (error > 20)
        throw std::invalid_argument("Unknown enum value");
    value.error = static_cast<Error>(error);
    value.active = fields::Bool(in);
    value.queued = fields::U32(in);
    value.dispatch_count = fields::U64(in);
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
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire =
        transact(Operation::Execute, std::move(body), timing::Remaining(request.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported service payload schema");
    auto result = ReadResult(in);
    fields::Finish(in);
    if (result.request_id != request.request_id)
        throw std::invalid_argument("Reply request identity mismatch");
    return result;
}
Stats ADAProxy::GetStats(const StatsRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire =
        transact(Operation::GetStats, std::move(body), timing::Remaining(request.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported service payload schema");
    auto result = ReadStats(in);
    fields::Finish(in);
    return result;
}
ipc::rpc::Reply ADAStub::onTransact(ipc::OperationId operation, const ipc::Bytes& wire) {
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported service payload schema");
    ipc::Bytes out;
    fields::U16(out, 2);
    switch (static_cast<Operation>(operation)) {
    case Operation::Execute: {
        const auto request = ReadRequest(in);
        fields::Finish(in);
        Write(out, service_->Execute(request));
        break;
    }
    case Operation::GetStats: {
        const auto request = ReadStatsRequest(in);
        fields::Finish(in);
        Write(out, service_->GetStats(request));
        break;
    }
    default:
        return {ipc::Status::NotFound, {}};
    }
    return {ipc::Status::Ok, std::move(out)};
}
} // namespace tcu::ada
