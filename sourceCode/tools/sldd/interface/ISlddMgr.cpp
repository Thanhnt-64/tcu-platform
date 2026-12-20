#include "ISlddMgr.h"
#include "services/Deadline.h"
#include "services/Fields.h"
namespace tcu::sldd {
namespace {
void WriteRequest(ipc::Bytes& out, const Request& r) {
    fields::U16(out, 2);
    fields::Text(out, r.request_id);
    fields::I64(out, r.deadline);
    fields::Text(out, r.command);
    fields::Count(out, r.arguments.size(), 8);
    std::size_t size = 0;
    for (const auto& arg : r.arguments) {
        size += arg.size();
        if (size > 12000)
            throw std::invalid_argument("SLDD arguments exceed aggregate bound");
        fields::Text(out, arg, 8190);
    }
}
Request ReadRequest(const ipc::Bytes& bytes) {
    auto in = fields::Read(bytes);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("SLDD schema mismatch");
    Request r;
    r.request_id = fields::Text(in);
    r.deadline = fields::I64(in);
    r.command = fields::Text(in);
    const auto count = fields::Count(in, 8);
    std::size_t total = 0;
    for (std::size_t i = 0; i < count; ++i) {
        auto arg = fields::Text(in, 8190);
        total += arg.size();
        if (total > 12000)
            throw std::invalid_argument("SLDD arguments exceed aggregate bound");
        r.arguments.push_back(std::move(arg));
    }
    fields::Finish(in);
    return r;
}
void WriteError(ipc::Bytes& out, Error error) {
    if (static_cast<unsigned>(error) >= 12)
        throw std::invalid_argument("Unknown SLDD error");
    fields::U8(out, static_cast<std::uint8_t>(error));
}
Error ReadError(fields::View& in) {
    const auto value = fields::U8(in);
    if (value >= 12)
        throw std::invalid_argument("Unknown SLDD error");
    return static_cast<Error>(value);
}
void Write(ipc::Bytes& out, const Result& r) {
    fields::U16(out, 2);
    fields::Text(out, r.request_id);
    WriteError(out, r.error);
    fields::Text(out, r.service_error);
    fields::Text(out, r.output, maxOutput);
    fields::Bool(out, r.output_truncated);
}
void Write(ipc::Bytes& out, const CommandList& list) {
    fields::U16(out, 2);
    fields::Text(out, list.request_id);
    WriteError(out, list.error);
    fields::Count(out, list.commands.size(), 16);
    for (const auto& entry : list.commands) {
        fields::Text(out, entry.name);
        fields::Text(out, entry.help, 256);
    }
}
ipc::Bytes Body(const Request& r) {
    ipc::Bytes out;
    WriteRequest(out, r);
    return out;
}
} // namespace
const char* ToString(Error error) {
    static const char* names[] = {"OK",
                                  "INVALID_REQUEST",
                                  "UNKNOWN_COMMAND",
                                  "INVALID_ARGUMENTS",
                                  "ACCESS_DENIED",
                                  "SERVICE_UNAVAILABLE",
                                  "DEADLINE_EXCEEDED",
                                  "SERVICE_ERROR",
                                  "OUTPUT_LIMIT",
                                  "BUSY",
                                  "STOPPING",
                                  "INTERNAL_ERROR"};
    const auto index = static_cast<unsigned>(error);
    return index < 12 ? names[index] : "UNKNOWN_ERROR";
}
ISlddMgr::~ISlddMgr() = default;
CommandList SlddProxy::ListCommands(const Request& r) {
    const auto payload = transact(1, Body(r), timing::Remaining(r.deadline));
    auto in = fields::Read(payload);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("SLDD schema mismatch");
    CommandList result;
    result.request_id = fields::Text(in);
    result.error = ReadError(in);
    const auto count = fields::Count(in, 16);
    for (std::size_t i = 0; i < count; ++i)
        result.commands.push_back({fields::Text(in), fields::Text(in, 256)});
    fields::Finish(in);
    if (result.request_id != r.request_id)
        throw std::invalid_argument("SLDD reply identity mismatch");
    return result;
}
Result SlddProxy::ExecuteCommand(const Request& r) {
    const auto payload = transact(2, Body(r), timing::Remaining(r.deadline));
    auto in = fields::Read(payload);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("SLDD schema mismatch");
    Result result;
    result.request_id = fields::Text(in);
    result.error = ReadError(in);
    result.service_error = fields::Text(in);
    result.output = fields::Text(in, maxOutput);
    result.output_truncated = fields::Bool(in);
    fields::Finish(in);
    if (result.request_id != r.request_id)
        throw std::invalid_argument("SLDD reply identity mismatch");
    return result;
}
ipc::rpc::Reply SlddStub::onTransact(ipc::OperationId op, const ipc::Bytes& wire) {
    if (wire.size() > 16384)
        return {ipc::Status::InvalidRequest, {}};
    const auto request = ReadRequest(wire);
    ipc::Bytes out;
    if (op == 1)
        Write(out, service_->ListCommands(request));
    else if (op == 2)
        Write(out, service_->ExecuteCommand(request));
    else
        return {ipc::Status::NotFound, {}};
    return {ipc::Status::Ok, std::move(out)};
}
} // namespace tcu::sldd
