#include "IRemoteDiagMgr.h"
#include "services/Deadline.h"
#include "services/Fields.h"
#include <stdexcept>

namespace tcu::remotediag {
namespace {
void Write(ipc::Bytes&, const Branch&);
Branch ReadBranch(fields::View&);
void Write(ipc::Bytes&, const Source&);
Source ReadSource(fields::View&);
void Write(ipc::Bytes&, const ExecutionRequest&);
ExecutionRequest ReadExecutionRequest(fields::View&);
void Write(ipc::Bytes&, const ReceiveRequest&);
ReceiveRequest ReadReceiveRequest(fields::View&);
void Write(ipc::Bytes&, const ControlRequest&);
ControlRequest ReadControlRequest(fields::View&);
void Write(ipc::Bytes&, const RawResponse&);
RawResponse ReadRawResponse(fields::View&);
void Write(ipc::Bytes&, const PartialData&);
PartialData ReadPartialData(fields::View&);
void Write(ipc::Bytes&, const TransportError&);
TransportError ReadTransportError(fields::View&);
void Write(ipc::Bytes&, const DispatchOutcome&);
DispatchOutcome ReadDispatchOutcome(fields::View&);
void Write(ipc::Bytes&, const ExecutionResult&);
ExecutionResult ReadExecutionResult(fields::View&);
void Write(ipc::Bytes& out, const Branch& value) {
    fields::U16(out, value.bus_id);
    fields::Text(out, value.network_id, 64);
    fields::Text(out, value.lease_token, 128);
    fields::U16(out, value.target_id);
    fields::U16(out, value.group_id);
}
Branch ReadBranch(fields::View& in) {
    Branch value;
    value.bus_id = fields::U16(in);
    value.network_id = fields::Text(in, 64);
    value.lease_token = fields::Text(in, 128);
    value.target_id = fields::U16(in);
    value.group_id = fields::U16(in);
    return value;
}
void Write(ipc::Bytes& out, const Source& value) {
    fields::U16(out, value.bus_id);
    fields::U16(out, value.responder_id);
}
Source ReadSource(fields::View& in) {
    Source value;
    value.bus_id = fields::U16(in);
    value.responder_id = fields::U16(in);
    return value;
}
void Write(ipc::Bytes& out, const ExecutionRequest& value) {
    fields::Text(out, value.request_id, 64);
    if (static_cast<unsigned>(value.route) > 2)
        throw std::invalid_argument("Unknown enum value");
    fields::U8(out, static_cast<std::uint8_t>(value.route));
    if (static_cast<unsigned>(value.addressing) > 2)
        throw std::invalid_argument("Unknown enum value");
    fields::U8(out, static_cast<std::uint8_t>(value.addressing));
    fields::Blob(out, value.uds_request, 4095);
    fields::I64(out, value.caller_deadline);
    fields::I64(out, value.receive_deadline);
    if (static_cast<unsigned>(value.timer_start) > 1)
        throw std::invalid_argument("Unknown enum value");
    fields::U8(out, static_cast<std::uint8_t>(value.timer_start));
    fields::U32(out, value.receive_window_ms);
    fields::U32(out, value.tx_budget_ms);
    fields::U32(out, value.lifetime_ms);
    fields::U32(out, value.max_result_bytes);
    fields::U32(out, value.max_pdus);
    fields::Text(out, value.expected_mcu_boot_id, 64);
    fields::U32(out, value.expected_profile_revision);
    fields::Count(out, value.branches.size(), 2);
    for (const auto& item : value.branches) {
        Write(out, item);
    }
    fields::Count(out, value.allowed_sources.size(), 8);
    for (const auto& item : value.allowed_sources) {
        Write(out, item);
    }
}
ExecutionRequest ReadExecutionRequest(fields::View& in) {
    ExecutionRequest value;
    value.request_id = fields::Text(in, 64);
    const auto route = fields::U8(in);
    if (route > 2)
        throw std::invalid_argument("Unknown enum value");
    value.route = static_cast<Route>(route);
    const auto addressing = fields::U8(in);
    if (addressing > 2)
        throw std::invalid_argument("Unknown enum value");
    value.addressing = static_cast<Addressing>(addressing);
    value.uds_request = fields::Blob(in, 4095);
    value.caller_deadline = fields::I64(in);
    value.receive_deadline = fields::I64(in);
    const auto timer_start = fields::U8(in);
    if (timer_start > 1)
        throw std::invalid_argument("Unknown enum value");
    value.timer_start = static_cast<TimerStart>(timer_start);
    value.receive_window_ms = fields::U32(in);
    value.tx_budget_ms = fields::U32(in);
    value.lifetime_ms = fields::U32(in);
    value.max_result_bytes = fields::U32(in);
    value.max_pdus = fields::U32(in);
    value.expected_mcu_boot_id = fields::Text(in, 64);
    value.expected_profile_revision = fields::U32(in);
    const auto branchesCount = fields::Count(in, 2);
    for (std::size_t i = 0; i < branchesCount; ++i) {
        value.branches.push_back(ReadBranch(in));
    }
    const auto allowed_sourcesCount = fields::Count(in, 8);
    for (std::size_t i = 0; i < allowed_sourcesCount; ++i) {
        value.allowed_sources.push_back(ReadSource(in));
    }
    return value;
}
void Write(ipc::Bytes& out, const ReceiveRequest& value) {
    fields::Text(out, value.request_id, 64);
    fields::Text(out, value.context_id, 64);
    fields::I64(out, value.caller_deadline);
    fields::I64(out, value.receive_deadline);
}
ReceiveRequest ReadReceiveRequest(fields::View& in) {
    ReceiveRequest value;
    value.request_id = fields::Text(in, 64);
    value.context_id = fields::Text(in, 64);
    value.caller_deadline = fields::I64(in);
    value.receive_deadline = fields::I64(in);
    return value;
}
void Write(ipc::Bytes& out, const ControlRequest& value) {
    fields::Text(out, value.request_id, 64);
    fields::Text(out, value.context_id, 64);
    fields::I64(out, value.caller_deadline);
}
ControlRequest ReadControlRequest(fields::View& in) {
    ControlRequest value;
    value.request_id = fields::Text(in, 64);
    value.context_id = fields::Text(in, 64);
    value.caller_deadline = fields::I64(in);
    return value;
}
void Write(ipc::Bytes& out, const RawResponse& value) {
    fields::U16(out, value.bus_id);
    fields::U16(out, value.responder_id);
    fields::U32(out, value.response_id);
    fields::Blob(out, value.uds, 4095);
    fields::U64(out, value.rx_monotonic_ns);
}
RawResponse ReadRawResponse(fields::View& in) {
    RawResponse value;
    value.bus_id = fields::U16(in);
    value.responder_id = fields::U16(in);
    value.response_id = fields::U32(in);
    value.uds = fields::Blob(in, 4095);
    value.rx_monotonic_ns = fields::U64(in);
    return value;
}
void Write(ipc::Bytes& out, const PartialData& value) {
    fields::U16(out, value.bus_id);
    fields::U16(out, value.responder_id);
    fields::U32(out, value.response_id);
    fields::U32(out, value.expected_length);
    fields::U32(out, value.received_length);
    fields::Blob(out, value.prefix, 4095);
    if (static_cast<unsigned>(value.cause) > 20)
        throw std::invalid_argument("Unknown enum value");
    fields::U8(out, static_cast<std::uint8_t>(value.cause));
}
PartialData ReadPartialData(fields::View& in) {
    PartialData value;
    value.bus_id = fields::U16(in);
    value.responder_id = fields::U16(in);
    value.response_id = fields::U32(in);
    value.expected_length = fields::U32(in);
    value.received_length = fields::U32(in);
    value.prefix = fields::Blob(in, 4095);
    const auto cause = fields::U8(in);
    if (cause > 20)
        throw std::invalid_argument("Unknown enum value");
    value.cause = static_cast<Error>(cause);
    return value;
}
void Write(ipc::Bytes& out, const TransportError& value) {
    fields::U16(out, value.bus_id);
    fields::U16(out, value.responder_id);
    fields::U16(out, value.code);
    fields::U64(out, value.rx_monotonic_ns);
}
TransportError ReadTransportError(fields::View& in) {
    TransportError value;
    value.bus_id = fields::U16(in);
    value.responder_id = fields::U16(in);
    value.code = fields::U16(in);
    value.rx_monotonic_ns = fields::U64(in);
    return value;
}
void Write(ipc::Bytes& out, const DispatchOutcome& value) {
    fields::U16(out, value.bus_id);
    fields::U16(out, value.code);
    fields::U64(out, value.tx_monotonic_ns);
    fields::Bool(out, value.uncertain);
    fields::Text(out, value.error, 64);
    fields::Text(out, value.detail, 256);
    fields::Text(out, value.status, 64);
}
DispatchOutcome ReadDispatchOutcome(fields::View& in) {
    DispatchOutcome value;
    value.bus_id = fields::U16(in);
    value.code = fields::U16(in);
    value.tx_monotonic_ns = fields::U64(in);
    value.uncertain = fields::Bool(in);
    value.error = fields::Text(in, 64);
    value.detail = fields::Text(in, 256);
    value.status = fields::Text(in, 64);
    return value;
}
void Write(ipc::Bytes& out, const ExecutionResult& value) {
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
    fields::Text(out, value.context_id, 64);
    fields::Bool(out, value.terminal);
    fields::I64(out, value.receive_deadline);
    fields::Count(out, value.dispatch_outcomes.size(), 2);
    for (const auto& item : value.dispatch_outcomes) {
        Write(out, item);
    }
    fields::Count(out, value.transport_errors.size(), 8);
    for (const auto& item : value.transport_errors) {
        Write(out, item);
    }
    fields::Text(out, value.cleanup_error, 256);
    fields::U16(out, value.mcu_code);
    fields::Text(out, value.mcu_error, 64);
    fields::Bool(out, value.suppressed);
    fields::Count(out, value.did_lengths.size(), 8);
    for (const auto& item : value.did_lengths) {
        fields::U16(out, item.first);
        fields::U16(out, item.second);
    }
}
ExecutionResult ReadExecutionResult(fields::View& in) {
    ExecutionResult value;
    value.request_id = fields::Text(in, 64);
    const auto error = fields::U8(in);
    if (error > 20)
        throw std::invalid_argument("Unknown enum value");
    value.error = static_cast<Error>(error);
    value.detail = fields::Text(in, 256);
    const auto responsesCount = fields::Count(in, 6);
    for (std::size_t i = 0; i < responsesCount; ++i) {
        value.responses.push_back(ReadRawResponse(in));
    }
    const auto partial_dataCount = fields::Count(in, 6);
    for (std::size_t i = 0; i < partial_dataCount; ++i) {
        value.partial_data.push_back(ReadPartialData(in));
    }
    value.context_id = fields::Text(in, 64);
    value.terminal = fields::Bool(in);
    value.receive_deadline = fields::I64(in);
    const auto dispatch_outcomesCount = fields::Count(in, 2);
    for (std::size_t i = 0; i < dispatch_outcomesCount; ++i) {
        value.dispatch_outcomes.push_back(ReadDispatchOutcome(in));
    }
    const auto transport_errorsCount = fields::Count(in, 8);
    for (std::size_t i = 0; i < transport_errorsCount; ++i) {
        value.transport_errors.push_back(ReadTransportError(in));
    }
    value.cleanup_error = fields::Text(in, 256);
    value.mcu_code = fields::U16(in);
    value.mcu_error = fields::Text(in, 64);
    value.suppressed = fields::Bool(in);
    const auto count = fields::Count(in, 8);
    for (std::size_t i = 0; i < count; ++i) {
        const auto did = fields::U16(in);
        const auto length = fields::U16(in);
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
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire =
        transact(Operation::Execute, std::move(body), timing::Remaining(request.caller_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported service payload schema");
    auto result = ReadExecutionResult(in);
    fields::Finish(in);
    if (result.request_id != request.request_id)
        throw std::invalid_argument("Reply request identity mismatch");
    return result;
}
ExecutionResult RemoteDiagProxy::ContinueReceive(const ReceiveRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(
        Operation::ContinueReceive, std::move(body), timing::Remaining(request.caller_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported service payload schema");
    auto result = ReadExecutionResult(in);
    fields::Finish(in);
    if (result.request_id != request.request_id)
        throw std::invalid_argument("Reply request identity mismatch");
    return result;
}
ExecutionResult RemoteDiagProxy::Cancel(const ControlRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire =
        transact(Operation::Cancel, std::move(body), timing::Remaining(request.caller_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported service payload schema");
    auto result = ReadExecutionResult(in);
    fields::Finish(in);
    if (result.request_id != request.request_id)
        throw std::invalid_argument("Reply request identity mismatch");
    return result;
}
ExecutionResult RemoteDiagProxy::Close(const ControlRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire =
        transact(Operation::Close, std::move(body), timing::Remaining(request.caller_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported service payload schema");
    auto result = ReadExecutionResult(in);
    fields::Finish(in);
    if (result.request_id != request.request_id)
        throw std::invalid_argument("Reply request identity mismatch");
    return result;
}
ipc::rpc::Reply RemoteDiagStub::onTransact(ipc::OperationId operation, const ipc::Bytes& wire) {
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported service payload schema");
    ipc::Bytes out;
    fields::U16(out, 2);
    switch (static_cast<Operation>(operation)) {
    case Operation::Execute: {
        const auto request = ReadExecutionRequest(in);
        fields::Finish(in);
        Write(out, service_->Execute(request));
        break;
    }
    case Operation::ContinueReceive: {
        const auto request = ReadReceiveRequest(in);
        fields::Finish(in);
        Write(out, service_->ContinueReceive(request));
        break;
    }
    case Operation::Cancel: {
        const auto request = ReadControlRequest(in);
        fields::Finish(in);
        Write(out, service_->Cancel(request));
        break;
    }
    case Operation::Close: {
        const auto request = ReadControlRequest(in);
        fields::Finish(in);
        Write(out, service_->Close(request));
        break;
    }
    default:
        return {ipc::Status::NotFound, {}};
    }
    return {ipc::Status::Ok, std::move(out)};
}
} // namespace tcu::remotediag
