#include "IRemoteDiagMgr.h"
#include "BinaryCodec.h"
#include "BinderAuth.h"
#include <stdexcept>

namespace tcu::remotediag {
namespace {
using support::Reader;
using support::Writer;
void Write(Writer&, const Branch&);
Branch ReadBranch(Reader&);
void Write(Writer&, const Source&);
Source ReadSource(Reader&);
void Write(Writer&, const ExecutionRequest&);
ExecutionRequest ReadExecutionRequest(Reader&);
void Write(Writer&, const ReceiveRequest&);
ReceiveRequest ReadReceiveRequest(Reader&);
void Write(Writer&, const ControlRequest&);
ControlRequest ReadControlRequest(Reader&);
void Write(Writer&, const RawResponse&);
RawResponse ReadRawResponse(Reader&);
void Write(Writer&, const PartialData&);
PartialData ReadPartialData(Reader&);
void Write(Writer&, const TransportError&);
TransportError ReadTransportError(Reader&);
void Write(Writer&, const DispatchOutcome&);
DispatchOutcome ReadDispatchOutcome(Reader&);
void Write(Writer&, const ExecutionResult&);
ExecutionResult ReadExecutionResult(Reader&);
void Write(Writer& out, const Branch& value) {
    out.U16(value.bus_id);
    out.Text(value.network_id, 64);
    out.Text(value.lease_token, 128);
    out.U16(value.target_id);
    out.U16(value.group_id);
}
Branch ReadBranch(Reader& in) {
    Branch value;
    value.bus_id = in.U16();
    value.network_id = in.Text(64);
    value.lease_token = in.Text(128);
    value.target_id = in.U16();
    value.group_id = in.U16();
    return value;
}
void Write(Writer& out, const Source& value) {
    out.U16(value.bus_id);
    out.U16(value.responder_id);
}
Source ReadSource(Reader& in) {
    Source value;
    value.bus_id = in.U16();
    value.responder_id = in.U16();
    return value;
}
void Write(Writer& out, const ExecutionRequest& value) {
    out.Text(value.request_id, 64);
    if (static_cast<unsigned>(value.route) > 2)
        throw std::invalid_argument("Unknown enum value");
    out.U8(static_cast<std::uint8_t>(value.route));
    if (static_cast<unsigned>(value.addressing) > 2)
        throw std::invalid_argument("Unknown enum value");
    out.U8(static_cast<std::uint8_t>(value.addressing));
    out.Blob(value.uds_request, 4095);
    out.I64(value.caller_deadline);
    out.I64(value.receive_deadline);
    if (static_cast<unsigned>(value.timer_start) > 1)
        throw std::invalid_argument("Unknown enum value");
    out.U8(static_cast<std::uint8_t>(value.timer_start));
    out.U32(value.receive_window_ms);
    out.U32(value.tx_budget_ms);
    out.U32(value.lifetime_ms);
    out.U32(value.max_result_bytes);
    out.U32(value.max_pdus);
    out.Text(value.expected_mcu_boot_id, 64);
    out.U32(value.expected_profile_revision);
    out.Count(value.branches.size(), 2);
    for (const auto& item : value.branches) {
        Write(out, item);
    }
    out.Count(value.allowed_sources.size(), 8);
    for (const auto& item : value.allowed_sources) {
        Write(out, item);
    }
}
ExecutionRequest ReadExecutionRequest(Reader& in) {
    ExecutionRequest value;
    value.request_id = in.Text(64);
    const auto route = in.U8();
    if (route > 2)
        throw std::invalid_argument("Unknown enum value");
    value.route = static_cast<Route>(route);
    const auto addressing = in.U8();
    if (addressing > 2)
        throw std::invalid_argument("Unknown enum value");
    value.addressing = static_cast<Addressing>(addressing);
    value.uds_request = in.Blob(4095);
    value.caller_deadline = in.I64();
    value.receive_deadline = in.I64();
    const auto timer_start = in.U8();
    if (timer_start > 1)
        throw std::invalid_argument("Unknown enum value");
    value.timer_start = static_cast<TimerStart>(timer_start);
    value.receive_window_ms = in.U32();
    value.tx_budget_ms = in.U32();
    value.lifetime_ms = in.U32();
    value.max_result_bytes = in.U32();
    value.max_pdus = in.U32();
    value.expected_mcu_boot_id = in.Text(64);
    value.expected_profile_revision = in.U32();
    const auto branchesCount = in.Count(2);
    for (std::size_t i = 0; i < branchesCount; ++i) {
        value.branches.push_back(ReadBranch(in));
    }
    const auto allowed_sourcesCount = in.Count(8);
    for (std::size_t i = 0; i < allowed_sourcesCount; ++i) {
        value.allowed_sources.push_back(ReadSource(in));
    }
    return value;
}
void Write(Writer& out, const ReceiveRequest& value) {
    out.Text(value.request_id, 64);
    out.Text(value.context_id, 64);
    out.I64(value.caller_deadline);
    out.I64(value.receive_deadline);
}
ReceiveRequest ReadReceiveRequest(Reader& in) {
    ReceiveRequest value;
    value.request_id = in.Text(64);
    value.context_id = in.Text(64);
    value.caller_deadline = in.I64();
    value.receive_deadline = in.I64();
    return value;
}
void Write(Writer& out, const ControlRequest& value) {
    out.Text(value.request_id, 64);
    out.Text(value.context_id, 64);
    out.I64(value.caller_deadline);
}
ControlRequest ReadControlRequest(Reader& in) {
    ControlRequest value;
    value.request_id = in.Text(64);
    value.context_id = in.Text(64);
    value.caller_deadline = in.I64();
    return value;
}
void Write(Writer& out, const RawResponse& value) {
    out.U16(value.bus_id);
    out.U16(value.responder_id);
    out.U32(value.response_id);
    out.Blob(value.uds, 4095);
    out.U64(value.rx_monotonic_ns);
}
RawResponse ReadRawResponse(Reader& in) {
    RawResponse value;
    value.bus_id = in.U16();
    value.responder_id = in.U16();
    value.response_id = in.U32();
    value.uds = in.Blob(4095);
    value.rx_monotonic_ns = in.U64();
    return value;
}
void Write(Writer& out, const PartialData& value) {
    out.U16(value.bus_id);
    out.U16(value.responder_id);
    out.U32(value.response_id);
    out.U32(value.expected_length);
    out.U32(value.received_length);
    out.Blob(value.prefix, 4095);
    if (static_cast<unsigned>(value.cause) > 20)
        throw std::invalid_argument("Unknown enum value");
    out.U8(static_cast<std::uint8_t>(value.cause));
}
PartialData ReadPartialData(Reader& in) {
    PartialData value;
    value.bus_id = in.U16();
    value.responder_id = in.U16();
    value.response_id = in.U32();
    value.expected_length = in.U32();
    value.received_length = in.U32();
    value.prefix = in.Blob(4095);
    const auto cause = in.U8();
    if (cause > 20)
        throw std::invalid_argument("Unknown enum value");
    value.cause = static_cast<Error>(cause);
    return value;
}
void Write(Writer& out, const TransportError& value) {
    out.U16(value.bus_id);
    out.U16(value.responder_id);
    out.U16(value.code);
    out.U64(value.rx_monotonic_ns);
}
TransportError ReadTransportError(Reader& in) {
    TransportError value;
    value.bus_id = in.U16();
    value.responder_id = in.U16();
    value.code = in.U16();
    value.rx_monotonic_ns = in.U64();
    return value;
}
void Write(Writer& out, const DispatchOutcome& value) {
    out.U16(value.bus_id);
    out.U16(value.code);
    out.U64(value.tx_monotonic_ns);
    out.Bool(value.uncertain);
    out.Text(value.error, 64);
    out.Text(value.detail, 256);
    out.Text(value.status, 64);
}
DispatchOutcome ReadDispatchOutcome(Reader& in) {
    DispatchOutcome value;
    value.bus_id = in.U16();
    value.code = in.U16();
    value.tx_monotonic_ns = in.U64();
    value.uncertain = in.Bool();
    value.error = in.Text(64);
    value.detail = in.Text(256);
    value.status = in.Text(64);
    return value;
}
void Write(Writer& out, const ExecutionResult& value) {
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
    out.Text(value.context_id, 64);
    out.Bool(value.terminal);
    out.I64(value.receive_deadline);
    out.Count(value.dispatch_outcomes.size(), 2);
    for (const auto& item : value.dispatch_outcomes) {
        Write(out, item);
    }
    out.Count(value.transport_errors.size(), 8);
    for (const auto& item : value.transport_errors) {
        Write(out, item);
    }
    out.Text(value.cleanup_error, 256);
    out.U16(value.mcu_code);
    out.Text(value.mcu_error, 64);
    out.Bool(value.suppressed);
    out.Count(value.did_lengths.size(), 8);
    for (const auto& item : value.did_lengths) {
        out.U16(item.first);
        out.U16(item.second);
    }
}
ExecutionResult ReadExecutionResult(Reader& in) {
    ExecutionResult value;
    value.request_id = in.Text(64);
    const auto error = in.U8();
    if (error > 20)
        throw std::invalid_argument("Unknown enum value");
    value.error = static_cast<Error>(error);
    value.detail = in.Text(256);
    const auto responsesCount = in.Count(6);
    for (std::size_t i = 0; i < responsesCount; ++i) {
        value.responses.push_back(ReadRawResponse(in));
    }
    const auto partial_dataCount = in.Count(6);
    for (std::size_t i = 0; i < partial_dataCount; ++i) {
        value.partial_data.push_back(ReadPartialData(in));
    }
    value.context_id = in.Text(64);
    value.terminal = in.Bool();
    value.receive_deadline = in.I64();
    const auto dispatch_outcomesCount = in.Count(2);
    for (std::size_t i = 0; i < dispatch_outcomesCount; ++i) {
        value.dispatch_outcomes.push_back(ReadDispatchOutcome(in));
    }
    const auto transport_errorsCount = in.Count(8);
    for (std::size_t i = 0; i < transport_errorsCount; ++i) {
        value.transport_errors.push_back(ReadTransportError(in));
    }
    value.cleanup_error = in.Text(256);
    value.mcu_code = in.U16();
    value.mcu_error = in.Text(64);
    value.suppressed = in.Bool();
    const auto count = in.Count(8);
    for (std::size_t i = 0; i < count; ++i) {
        const auto did = in.U16();
        const auto length = in.U16();
        if (!value.did_lengths.emplace(did, length).second)
            throw std::invalid_argument("Duplicate DID metadata");
    }
    return value;
}
} // namespace
IRemoteDiagMgr::~IRemoteDiagMgr() = default;
const char* ToString(Error error) {
    static constexpr const char* names[] = {"OK",
                                            "INVALID_ARGUMENT",
                                            "ACCESS_DENIED",
                                            "UNAVAILABLE",
                                            "BUSY",
                                            "RESOURCE_EXHAUSTED",
                                            "UNKNOWN_CONTEXT",
                                            "CONTEXT_CLOSED",
                                            "API_DEADLINE_EXCEEDED",
                                            "DISPATCH_UNCERTAIN",
                                            "MCU_ERROR",
                                            "INTEGRITY_ERROR",
                                            "RESPONSE_TIMEOUT",
                                            "NO_DATA",
                                            "END_OF_STREAM",
                                            "INTERRUPTED",
                                            "TRANSPORT_ERROR",
                                            "CANCELLED",
                                            "BACKEND_UNAVAILABLE",
                                            "REMOTE_ERROR",
                                            "DIAGNOSTIC_ERROR"};
    const auto index = static_cast<unsigned>(error);
    return index < sizeof(names) / sizeof(names[0]) ? names[index] : "UNKNOWN_ERROR";
}
ExecutionResult RemoteDiagProxy::Execute(const ExecutionRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              RemoteDiagApi::id,
                                              RemoteDiagApi::name,
                                              static_cast<ipc::OperationId>(Operation::Execute),
                                              request.caller_deadline,
                                              body.bytes);
    const auto wire =
        transact(Operation::Execute, call.wire, support::Remaining(request.caller_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported service payload schema");
    auto result = ReadExecutionResult(in);
    in.Finish();
    if (result.request_id != request.request_id)
        throw std::invalid_argument("Reply request identity mismatch");
    return result;
}
ExecutionResult RemoteDiagProxy::ContinueReceive(const ReceiveRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call =
        security::EncodeRequest(remote().localIdentity(),
                                remote().address().endpoint,
                                RemoteDiagApi::id,
                                RemoteDiagApi::name,
                                static_cast<ipc::OperationId>(Operation::ContinueReceive),
                                request.caller_deadline,
                                body.bytes);
    const auto wire = transact(
        Operation::ContinueReceive, call.wire, support::Remaining(request.caller_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported service payload schema");
    auto result = ReadExecutionResult(in);
    in.Finish();
    if (result.request_id != request.request_id)
        throw std::invalid_argument("Reply request identity mismatch");
    return result;
}
ExecutionResult RemoteDiagProxy::Cancel(const ControlRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              RemoteDiagApi::id,
                                              RemoteDiagApi::name,
                                              static_cast<ipc::OperationId>(Operation::Cancel),
                                              request.caller_deadline,
                                              body.bytes);
    const auto wire =
        transact(Operation::Cancel, call.wire, support::Remaining(request.caller_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported service payload schema");
    auto result = ReadExecutionResult(in);
    in.Finish();
    if (result.request_id != request.request_id)
        throw std::invalid_argument("Reply request identity mismatch");
    return result;
}
ExecutionResult RemoteDiagProxy::Close(const ControlRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              RemoteDiagApi::id,
                                              RemoteDiagApi::name,
                                              static_cast<ipc::OperationId>(Operation::Close),
                                              request.caller_deadline,
                                              body.bytes);
    const auto wire =
        transact(Operation::Close, call.wire, support::Remaining(request.caller_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported service payload schema");
    auto result = ReadExecutionResult(in);
    in.Finish();
    if (result.request_id != request.request_id)
        throw std::invalid_argument("Reply request identity mismatch");
    return result;
}
ipc::rpc::Reply RemoteDiagStub::onTransact(ipc::OperationId operation, const ipc::Bytes& wire) {
    try {
        const auto call = security::DecodeRequest(context(), RemoteDiagApi::name, operation, wire);
        security::CallingPeerScope caller(call.caller);
        Reader in(call.payload);
        if (in.U16() != 1)
            throw std::invalid_argument("Unsupported service payload schema");
        Writer out;
        out.U16(1);
        switch (static_cast<Operation>(operation)) {
        case Operation::Execute: {
            const auto request = ReadExecutionRequest(in);
            in.Finish();
            Write(out, service_->Execute(request));
            break;
        }
        case Operation::ContinueReceive: {
            const auto request = ReadReceiveRequest(in);
            in.Finish();
            Write(out, service_->ContinueReceive(request));
            break;
        }
        case Operation::Cancel: {
            const auto request = ReadControlRequest(in);
            in.Finish();
            Write(out, service_->Cancel(request));
            break;
        }
        case Operation::Close: {
            const auto request = ReadControlRequest(in);
            in.Finish();
            Write(out, service_->Close(request));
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
} // namespace tcu::remotediag
