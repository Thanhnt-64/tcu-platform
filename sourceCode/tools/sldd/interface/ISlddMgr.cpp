#include "ISlddMgr.h"
#include "BinaryCodec.h"
#include "CallerContext.h"
namespace tcu::sldd {
namespace {
using support::Reader;
using support::Writer;
void WriteRequest(Writer& out, const Request& r) {
    out.U16(2);
    out.Text(r.request_id);
    out.I64(r.deadline);
    out.Text(r.command);
    out.Count(r.arguments.size(), 8);
    std::size_t size = 0;
    for (const auto& arg : r.arguments) {
        size += arg.size();
        if (size > 12000)
            throw std::invalid_argument("SLDD arguments exceed aggregate bound");
        out.Text(arg, 8190);
    }
}
Request ReadRequest(const ipc::Bytes& bytes) {
    Reader in(bytes);
    if (in.U16() != 2)
        throw std::invalid_argument("SLDD schema mismatch");
    Request r;
    r.request_id = in.Text();
    r.deadline = in.I64();
    r.command = in.Text();
    const auto count = in.Count(8);
    std::size_t total = 0;
    for (std::size_t i = 0; i < count; ++i) {
        auto arg = in.Text(8190);
        total += arg.size();
        if (total > 12000)
            throw std::invalid_argument("SLDD arguments exceed aggregate bound");
        r.arguments.push_back(std::move(arg));
    }
    in.Finish();
    return r;
}
void WriteError(Writer& out, Error error) {
    if (static_cast<unsigned>(error) >= 12)
        throw std::invalid_argument("Unknown SLDD error");
    out.U8(static_cast<std::uint8_t>(error));
}
Error ReadError(Reader& in) {
    const auto value = in.U8();
    if (value >= 12)
        throw std::invalid_argument("Unknown SLDD error");
    return static_cast<Error>(value);
}
void Write(Writer& out, const Result& r) {
    out.U16(2);
    out.Text(r.request_id);
    WriteError(out, r.error);
    out.Text(r.service_error);
    out.Text(r.output, maxOutput);
    out.Bool(r.output_truncated);
}
void Write(Writer& out, const CommandList& list) {
    out.U16(2);
    out.Text(list.request_id);
    WriteError(out, list.error);
    out.Count(list.commands.size(), 16);
    for (const auto& entry : list.commands) {
        out.Text(entry.name);
        out.Text(entry.help, 256);
    }
}
ipc::Bytes Body(const Request& r) {
    Writer out;
    WriteRequest(out, r);
    return std::move(out.bytes);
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
    const auto call = ipccontext::PrepareCall(r.deadline, Body(r));
    const auto payload =
        ipccontext::ReadReply(transact(1, call.wire, support::Remaining(r.deadline)));
    Reader in(payload);
    if (in.U16() != 2)
        throw std::invalid_argument("SLDD schema mismatch");
    CommandList result;
    result.request_id = in.Text();
    result.error = ReadError(in);
    const auto count = in.Count(16);
    for (std::size_t i = 0; i < count; ++i)
        result.commands.push_back({in.Text(), in.Text(256)});
    in.Finish();
    if (result.request_id != r.request_id)
        throw std::invalid_argument("SLDD reply identity mismatch");
    return result;
}
Result SlddProxy::ExecuteCommand(const Request& r) {
    const auto call = ipccontext::PrepareCall(r.deadline, Body(r));
    const auto payload =
        ipccontext::ReadReply(transact(2, call.wire, support::Remaining(r.deadline)));
    Reader in(payload);
    if (in.U16() != 2)
        throw std::invalid_argument("SLDD schema mismatch");
    Result result;
    result.request_id = in.Text();
    result.error = ReadError(in);
    result.service_error = in.Text();
    result.output = in.Text(maxOutput);
    result.output_truncated = in.Bool();
    in.Finish();
    if (result.request_id != r.request_id)
        throw std::invalid_argument("SLDD reply identity mismatch");
    return result;
}
ipc::rpc::Reply SlddStub::onTransact(ipc::OperationId op, const ipc::Bytes& wire) {
    try {
        if (wire.size() > 16384)
            return {ipc::Status::InvalidRequest, {}};
        const auto call = ipccontext::ReadCall(context(), wire);
        ipccontext::CallingPeerScope scope(call.caller);
        const auto request = ReadRequest(call.payload);
        Writer out;
        if (op == 1)
            Write(out, service_->ListCommands(request));
        else if (op == 2)
            Write(out, service_->ExecuteCommand(request));
        else
            return {ipc::Status::NotFound, {}};
        return {ipc::Status::Ok, ipccontext::WriteReply(out.bytes)};
    } catch (const ipccontext::PayloadError&) {
        return {ipc::Status::InvalidRequest, {}};
    } catch (const std::invalid_argument&) {
        return {ipc::Status::InvalidRequest, {}};
    }
}
} // namespace tcu::sldd
