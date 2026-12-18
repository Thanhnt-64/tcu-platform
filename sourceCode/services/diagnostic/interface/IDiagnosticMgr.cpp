#include "IDiagnosticMgr.h"
#include "support/BinaryCodec.h"
#include "support/BinderAuth.h"
#include <stdexcept>
#include <utility>

namespace tcu::diagnostic {
namespace {
using support::Reader;
using support::Writer;
void Put(Writer& out, const RequestContext& value) {
    out.U16(value.api_major);
    out.Text(value.request_id);
    out.I64(value.call_deadline_mono_ns);
}
void Get(Reader& in, RequestContext& value) {
    value.api_major = in.U16();
    value.request_id = in.Text();
    value.call_deadline_mono_ns = in.I64();
}
void Put(Writer& out, const Dataset& value) {
    out.U16(value.schema_version);
    out.U16(value.catalog_version);
    out.U64(value.revision);
    out.Count(value.dtcs.size(), 3);
    for (const auto& dtc : value.dtcs) {
        out.U32(dtc.code);
        out.U8(dtc.status);
        out.Count(dtc.captures.size(), 4);
        for (const auto& capture : dtc.captures) {
            out.U8(capture.number);
            out.U16(capture.catalog_version);
            out.U64(capture.fixture_revision);
            for (auto byte : capture.supply_voltage)
                out.U8(byte);
            for (auto byte : capture.boot_counter)
                out.U8(byte);
        }
    }
}
void Get(Reader& in, Dataset& value) {
    value.schema_version = in.U16();
    value.catalog_version = in.U16();
    value.revision = in.U64();
    const auto count = in.Count(3);
    for (std::size_t i = 0; i < count; ++i) {
        Dtc dtc;
        dtc.code = in.U32();
        dtc.status = in.U8();
        const auto captures = in.Count(4);
        for (std::size_t j = 0; j < captures; ++j) {
            Capture capture;
            capture.number = in.U8();
            capture.catalog_version = in.U16();
            capture.fixture_revision = in.U64();
            for (auto& byte : capture.supply_voltage)
                byte = in.U8();
            for (auto& byte : capture.boot_counter)
                byte = in.U8();
            dtc.captures.push_back(capture);
        }
        value.dtcs.push_back(std::move(dtc));
    }
}
void Put(Writer& out, const ExecutionRequest& value) {
    Put(out, static_cast<const RequestContext&>(value));
    out.Text(value.target);
    out.U8(static_cast<std::uint8_t>(value.addressing));
    out.Blob(value.uds_request, 64);
}
void Get(Reader& in, ExecutionRequest& value) {
    Get(in, static_cast<RequestContext&>(value));
    value.target = in.Text();
    value.addressing = static_cast<Addressing>(in.U8());
    value.uds_request = in.Blob(64);
}
void Put(Writer& out, const SetLiveFixtureRequest& value) {
    Put(out, static_cast<const RequestContext&>(value));
    out.U64(value.expected_live_revision);
    out.U16(value.supply_voltage_mv);
    out.U32(value.boot_counter);
    out.U8(static_cast<std::uint8_t>(value.quality));
}
void Get(Reader& in, SetLiveFixtureRequest& value) {
    Get(in, static_cast<RequestContext&>(value));
    value.expected_live_revision = in.U64();
    value.supply_voltage_mv = in.U16();
    value.boot_counter = in.U32();
    value.quality = static_cast<Quality>(in.U8());
}
void Put(Writer& out, const ReplaceDtcDatasetRequest& value) {
    Put(out, static_cast<const RequestContext&>(value));
    out.U64(value.expected_revision);
    Put(out, value.dataset);
}
void Get(Reader& in, ReplaceDtcDatasetRequest& value) {
    Get(in, static_cast<RequestContext&>(value));
    value.expected_revision = in.U64();
    Get(in, value.dataset);
}
void Put(Writer& out, const ResetFixtureRequest& value) {
    Put(out, static_cast<const ReplaceDtcDatasetRequest&>(value));
    out.Bool(value.confirm_reinitialize);
}
void Get(Reader& in, ResetFixtureRequest& value) {
    Get(in, static_cast<ReplaceDtcDatasetRequest&>(value));
    value.confirm_reinitialize = in.Bool();
}
void Put(Writer& out, const ConfigureFaultsRequest& value) {
    Put(out, static_cast<const RequestContext&>(value));
    out.Bool(value.fail_next_commit);
}
void Get(Reader& in, ConfigureFaultsRequest& value) {
    Get(in, static_cast<RequestContext&>(value));
    value.fail_next_commit = in.Bool();
}
void Put(Writer& out, const Result& value) {
    out.U16(value.api_major);
    out.Text(value.request_id);
    out.U8(static_cast<std::uint8_t>(value.error));
    out.Text(value.detail, 256);
    out.Text(value.source);
    out.U64(value.fixture_revision);
    out.U64(value.live_revision);
    out.Count(value.did_lengths.size(), 8);
    for (auto length : value.did_lengths) {
        out.U16(length.did);
        out.U16(length.length);
    }
}
void Get(Reader& in, Result& value) {
    value.api_major = in.U16();
    value.request_id = in.Text();
    const auto error = in.U8();
    if (error > static_cast<std::uint8_t>(Error::OutcomeUncertain))
        throw std::invalid_argument("Diagnostic unknown error");
    value.error = static_cast<Error>(error);
    value.detail = in.Text(256);
    value.source = in.Text();
    value.fixture_revision = in.U64();
    value.live_revision = in.U64();
    const auto count = in.Count(8);
    for (std::size_t i = 0; i < count; ++i) {
        DidLength length;
        length.did = in.U16();
        length.length = in.U16();
        value.did_lengths.push_back(length);
    }
}
void Put(Writer& out, const ExecutionResult& value) {
    Put(out, static_cast<const Result&>(value));
    out.Blob(value.uds_response, 128);
    out.Bool(value.suppressed);
}
void Get(Reader& in, ExecutionResult& value) {
    Get(in, static_cast<Result&>(value));
    value.uds_response = in.Blob(128);
    value.suppressed = in.Bool();
    if (value.suppressed && !value.uds_response.empty())
        throw std::invalid_argument("Diagnostic suppressed payload");
}
void Put(Writer& out, const CapabilitiesResult& value) {
    Put(out, static_cast<const Result&>(value));
    out.Bool(value.ready);
    out.Text(value.reason, 256);
    out.Text(value.recovery_backup, 128);
    out.Text(value.profile_id);
    const auto& limit = value.limits;
    for (auto field : {limit.request_bytes,
                       limit.response_bytes,
                       limit.did_occurrences,
                       limit.dynamic_slots,
                       limit.dynamic_bytes,
                       limit.dynamic_ranges,
                       limit.captures_per_dtc,
                       limit.store_payload_bytes,
                       limit.store_file_bytes,
                       limit.recovery_files})
        out.U32(field);
    out.U64(value.live.revision);
    out.U16(value.live.supply_voltage_mv);
    out.U32(value.live.boot_counter);
    out.U8(static_cast<std::uint8_t>(value.live.quality));
}
void Get(Reader& in, CapabilitiesResult& value) {
    Get(in, static_cast<Result&>(value));
    value.ready = in.Bool();
    value.reason = in.Text(256);
    value.recovery_backup = in.Text(128);
    value.profile_id = in.Text();
    auto& limit = value.limits;
    for (auto* field : {&limit.request_bytes,
                        &limit.response_bytes,
                        &limit.did_occurrences,
                        &limit.dynamic_slots,
                        &limit.dynamic_bytes,
                        &limit.dynamic_ranges,
                        &limit.captures_per_dtc,
                        &limit.store_payload_bytes,
                        &limit.store_file_bytes,
                        &limit.recovery_files})
        *field = in.U32();
    value.live.revision = in.U64();
    value.live.supply_voltage_mv = in.U16();
    value.live.boot_counter = in.U32();
    const auto quality = in.U8();
    if (quality != 1 && quality != 2)
        throw std::invalid_argument("Diagnostic unknown quality");
    value.live.quality = static_cast<Quality>(quality);
}
void Put(Writer& out, const StateResult& value) {
    Put(out, static_cast<const CapabilitiesResult&>(value));
    Put(out, value.dataset);
}
void Get(Reader& in, StateResult& value) {
    Get(in, static_cast<CapabilitiesResult&>(value));
    Get(in, value.dataset);
}
template <class T> ipc::Bytes Encode(const T& value) {
    Writer out;
    out.U8(1);
    Put(out, value);
    return std::move(out.bytes);
}
template <class T> T Decode(const ipc::Bytes& payload) {
    if (payload.size() > 16384)
        throw std::invalid_argument("Diagnostic payload exceeds bound");
    Reader in(payload);
    if (in.U8() != 1)
        throw std::invalid_argument("Diagnostic payload schema mismatch");
    T value;
    Get(in, value);
    in.Finish();
    return value;
}
} // namespace
namespace codec {
ipc::Bytes EncodeDataset(const Dataset& value) {
    return Encode(value);
}
Dataset DecodeDataset(const ipc::Bytes& bytes) {
    return Decode<Dataset>(bytes);
}
} // namespace codec

ExecutionResult DiagnosticProxy::Execute(const ExecutionRequest& request) {
    const auto operation = static_cast<ipc::OperationId>(Operation::Execute);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              DiagnosticApi::id,
                                              DiagnosticApi::name,
                                              operation,
                                              request.call_deadline_mono_ns,
                                              Encode(request));
    auto result = Decode<ExecutionResult>(security::DecodeReply(
        call, transact(operation, call.wire, support::Remaining(request.call_deadline_mono_ns))));
    if (result.request_id != request.request_id || result.api_major != 1 ||
        result.source != "CURRENT_TCU")
        throw std::invalid_argument("Diagnostic reply context mismatch");
    return result;
}
CapabilitiesResult DiagnosticProxy::GetCapabilities(const RequestContext& request) {
    const auto operation = static_cast<ipc::OperationId>(Operation::GetCapabilities);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              DiagnosticApi::id,
                                              DiagnosticApi::name,
                                              operation,
                                              request.call_deadline_mono_ns,
                                              Encode(request));
    auto result = Decode<CapabilitiesResult>(security::DecodeReply(
        call, transact(operation, call.wire, support::Remaining(request.call_deadline_mono_ns))));
    if (result.request_id != request.request_id || result.api_major != 1 ||
        result.source != "CURRENT_TCU")
        throw std::invalid_argument("Diagnostic reply context mismatch");
    return result;
}
StateResult DiagnosticProxy::GetState(const RequestContext& request) {
    const auto operation = static_cast<ipc::OperationId>(Operation::GetState);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              DiagnosticApi::id,
                                              DiagnosticApi::name,
                                              operation,
                                              request.call_deadline_mono_ns,
                                              Encode(request));
    auto result = Decode<StateResult>(security::DecodeReply(
        call, transact(operation, call.wire, support::Remaining(request.call_deadline_mono_ns))));
    if (result.request_id != request.request_id || result.api_major != 1 ||
        result.source != "CURRENT_TCU")
        throw std::invalid_argument("Diagnostic reply context mismatch");
    return result;
}
Result DiagnosticProxy::SetLiveFixture(const SetLiveFixtureRequest& request) {
    const auto operation = static_cast<ipc::OperationId>(Operation::SetLiveFixture);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              DiagnosticApi::id,
                                              DiagnosticApi::name,
                                              operation,
                                              request.call_deadline_mono_ns,
                                              Encode(request));
    auto result = Decode<Result>(security::DecodeReply(
        call, transact(operation, call.wire, support::Remaining(request.call_deadline_mono_ns))));
    if (result.request_id != request.request_id || result.api_major != 1 ||
        result.source != "CURRENT_TCU")
        throw std::invalid_argument("Diagnostic reply context mismatch");
    return result;
}
Result DiagnosticProxy::ReplaceDtcDataset(const ReplaceDtcDatasetRequest& request) {
    const auto operation = static_cast<ipc::OperationId>(Operation::ReplaceDtcDataset);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              DiagnosticApi::id,
                                              DiagnosticApi::name,
                                              operation,
                                              request.call_deadline_mono_ns,
                                              Encode(request));
    auto result = Decode<Result>(security::DecodeReply(
        call, transact(operation, call.wire, support::Remaining(request.call_deadline_mono_ns))));
    if (result.request_id != request.request_id || result.api_major != 1 ||
        result.source != "CURRENT_TCU")
        throw std::invalid_argument("Diagnostic reply context mismatch");
    return result;
}
Result DiagnosticProxy::ResetFixture(const ResetFixtureRequest& request) {
    const auto operation = static_cast<ipc::OperationId>(Operation::ResetFixture);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              DiagnosticApi::id,
                                              DiagnosticApi::name,
                                              operation,
                                              request.call_deadline_mono_ns,
                                              Encode(request));
    auto result = Decode<Result>(security::DecodeReply(
        call, transact(operation, call.wire, support::Remaining(request.call_deadline_mono_ns))));
    if (result.request_id != request.request_id || result.api_major != 1 ||
        result.source != "CURRENT_TCU")
        throw std::invalid_argument("Diagnostic reply context mismatch");
    return result;
}
Result DiagnosticProxy::ConfigureFaults(const ConfigureFaultsRequest& request) {
    const auto operation = static_cast<ipc::OperationId>(Operation::ConfigureFaults);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              DiagnosticApi::id,
                                              DiagnosticApi::name,
                                              operation,
                                              request.call_deadline_mono_ns,
                                              Encode(request));
    auto result = Decode<Result>(security::DecodeReply(
        call, transact(operation, call.wire, support::Remaining(request.call_deadline_mono_ns))));
    if (result.request_id != request.request_id || result.api_major != 1 ||
        result.source != "CURRENT_TCU")
        throw std::invalid_argument("Diagnostic reply context mismatch");
    return result;
}

ipc::rpc::Reply DiagnosticStub::onTransact(ipc::OperationId operation, const ipc::Bytes& wire) {
    try {
        const auto call = security::DecodeRequest(context(), DiagnosticApi::name, operation, wire);
        security::CallingPeerScope scope(call.caller);
        ipc::Bytes result;
        switch (static_cast<Operation>(operation)) {
        case Operation::Execute:
            result = Encode(service_->Execute(Decode<ExecutionRequest>(call.payload)));
            break;
        case Operation::GetCapabilities:
            result = Encode(service_->GetCapabilities(Decode<RequestContext>(call.payload)));
            break;
        case Operation::GetState:
            result = Encode(service_->GetState(Decode<RequestContext>(call.payload)));
            break;
        case Operation::SetLiveFixture:
            result = Encode(service_->SetLiveFixture(Decode<SetLiveFixtureRequest>(call.payload)));
            break;
        case Operation::ReplaceDtcDataset:
            result =
                Encode(service_->ReplaceDtcDataset(Decode<ReplaceDtcDatasetRequest>(call.payload)));
            break;
        case Operation::ResetFixture:
            result = Encode(service_->ResetFixture(Decode<ResetFixtureRequest>(call.payload)));
            break;
        case Operation::ConfigureFaults:
            result =
                Encode(service_->ConfigureFaults(Decode<ConfigureFaultsRequest>(call.payload)));
            break;
        default:
            return {ipc::Status::NotFound, {}};
        }
        return {ipc::Status::Ok, security::EncodeReply(call, result)};

    } catch (const security::AuthenticationError&) {
        return {ipc::Status::PermissionDenied, {}};
    }
}
} // namespace tcu::diagnostic
