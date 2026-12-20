#include "IDiagnosticMgr.h"
#include "services/Deadline.h"
#include "services/Fields.h"
#include <stdexcept>
#include <utility>

namespace tcu::diagnostic {
namespace {
void Put(ipc::Bytes& out, const RequestContext& value) {
    fields::U16(out, value.api_major);
    fields::Text(out, value.request_id);
    fields::I64(out, value.call_deadline_mono_ns);
}
void Get(fields::View& in, RequestContext& value) {
    value.api_major = fields::U16(in);
    value.request_id = fields::Text(in);
    value.call_deadline_mono_ns = fields::I64(in);
}
void Put(ipc::Bytes& out, const Dataset& value) {
    fields::U16(out, value.schema_version);
    fields::U16(out, value.catalog_version);
    fields::U64(out, value.revision);
    fields::Count(out, value.dtcs.size(), 3);
    for (const auto& dtc : value.dtcs) {
        fields::U32(out, dtc.code);
        fields::U8(out, dtc.status);
        fields::Count(out, dtc.captures.size(), 4);
        for (const auto& capture : dtc.captures) {
            fields::U8(out, capture.number);
            fields::U16(out, capture.catalog_version);
            fields::U64(out, capture.fixture_revision);
            for (auto byte : capture.supply_voltage)
                fields::U8(out, byte);
            for (auto byte : capture.boot_counter)
                fields::U8(out, byte);
        }
    }
}
void Get(fields::View& in, Dataset& value) {
    value.schema_version = fields::U16(in);
    value.catalog_version = fields::U16(in);
    value.revision = fields::U64(in);
    const auto count = fields::Count(in, 3);
    for (std::size_t i = 0; i < count; ++i) {
        Dtc dtc;
        dtc.code = fields::U32(in);
        dtc.status = fields::U8(in);
        const auto captures = fields::Count(in, 4);
        for (std::size_t j = 0; j < captures; ++j) {
            Capture capture;
            capture.number = fields::U8(in);
            capture.catalog_version = fields::U16(in);
            capture.fixture_revision = fields::U64(in);
            for (auto& byte : capture.supply_voltage)
                byte = fields::U8(in);
            for (auto& byte : capture.boot_counter)
                byte = fields::U8(in);
            dtc.captures.push_back(capture);
        }
        value.dtcs.push_back(std::move(dtc));
    }
}
void Put(ipc::Bytes& out, const ExecutionRequest& value) {
    Put(out, static_cast<const RequestContext&>(value));
    fields::Text(out, value.target);
    fields::U8(out, static_cast<std::uint8_t>(value.addressing));
    fields::Blob(out, value.uds_request, 64);
}
void Get(fields::View& in, ExecutionRequest& value) {
    Get(in, static_cast<RequestContext&>(value));
    value.target = fields::Text(in);
    value.addressing = static_cast<Addressing>(fields::U8(in));
    value.uds_request = fields::Blob(in, 64);
}
void Put(ipc::Bytes& out, const SetLiveFixtureRequest& value) {
    Put(out, static_cast<const RequestContext&>(value));
    fields::U64(out, value.expected_live_revision);
    fields::U16(out, value.supply_voltage_mv);
    fields::U32(out, value.boot_counter);
    fields::U8(out, static_cast<std::uint8_t>(value.quality));
}
void Get(fields::View& in, SetLiveFixtureRequest& value) {
    Get(in, static_cast<RequestContext&>(value));
    value.expected_live_revision = fields::U64(in);
    value.supply_voltage_mv = fields::U16(in);
    value.boot_counter = fields::U32(in);
    value.quality = static_cast<Quality>(fields::U8(in));
}
void Put(ipc::Bytes& out, const ReplaceDtcDatasetRequest& value) {
    Put(out, static_cast<const RequestContext&>(value));
    fields::U64(out, value.expected_revision);
    Put(out, value.dataset);
}
void Get(fields::View& in, ReplaceDtcDatasetRequest& value) {
    Get(in, static_cast<RequestContext&>(value));
    value.expected_revision = fields::U64(in);
    Get(in, value.dataset);
}
void Put(ipc::Bytes& out, const ResetFixtureRequest& value) {
    Put(out, static_cast<const ReplaceDtcDatasetRequest&>(value));
    fields::Bool(out, value.confirm_reinitialize);
}
void Get(fields::View& in, ResetFixtureRequest& value) {
    Get(in, static_cast<ReplaceDtcDatasetRequest&>(value));
    value.confirm_reinitialize = fields::Bool(in);
}
void Put(ipc::Bytes& out, const ConfigureFaultsRequest& value) {
    Put(out, static_cast<const RequestContext&>(value));
    fields::Bool(out, value.fail_next_commit);
}
void Get(fields::View& in, ConfigureFaultsRequest& value) {
    Get(in, static_cast<RequestContext&>(value));
    value.fail_next_commit = fields::Bool(in);
}
void Put(ipc::Bytes& out, const Result& value) {
    fields::U16(out, value.api_major);
    fields::Text(out, value.request_id);
    fields::U8(out, static_cast<std::uint8_t>(value.error));
    fields::Text(out, value.detail, 256);
    fields::Text(out, value.source);
    fields::U64(out, value.fixture_revision);
    fields::U64(out, value.live_revision);
    fields::Count(out, value.did_lengths.size(), 8);
    for (auto length : value.did_lengths) {
        fields::U16(out, length.did);
        fields::U16(out, length.length);
    }
}
void Get(fields::View& in, Result& value) {
    value.api_major = fields::U16(in);
    value.request_id = fields::Text(in);
    const auto error = fields::U8(in);
    if (error > static_cast<std::uint8_t>(Error::OutcomeUncertain))
        throw std::invalid_argument("Diagnostic unknown error");
    value.error = static_cast<Error>(error);
    value.detail = fields::Text(in, 256);
    value.source = fields::Text(in);
    value.fixture_revision = fields::U64(in);
    value.live_revision = fields::U64(in);
    const auto count = fields::Count(in, 8);
    for (std::size_t i = 0; i < count; ++i) {
        DidLength length;
        length.did = fields::U16(in);
        length.length = fields::U16(in);
        value.did_lengths.push_back(length);
    }
}
void Put(ipc::Bytes& out, const ExecutionResult& value) {
    Put(out, static_cast<const Result&>(value));
    fields::Blob(out, value.uds_response, 128);
    fields::Bool(out, value.suppressed);
}
void Get(fields::View& in, ExecutionResult& value) {
    Get(in, static_cast<Result&>(value));
    value.uds_response = fields::Blob(in, 128);
    value.suppressed = fields::Bool(in);
    if (value.suppressed && !value.uds_response.empty())
        throw std::invalid_argument("Diagnostic suppressed payload");
}
void Put(ipc::Bytes& out, const CapabilitiesResult& value) {
    Put(out, static_cast<const Result&>(value));
    fields::Bool(out, value.ready);
    fields::Text(out, value.reason, 256);
    fields::Text(out, value.recovery_backup, 128);
    fields::Text(out, value.profile_id);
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
        fields::U32(out, field);
    fields::U64(out, value.live.revision);
    fields::U16(out, value.live.supply_voltage_mv);
    fields::U32(out, value.live.boot_counter);
    fields::U8(out, static_cast<std::uint8_t>(value.live.quality));
}
void Get(fields::View& in, CapabilitiesResult& value) {
    Get(in, static_cast<Result&>(value));
    value.ready = fields::Bool(in);
    value.reason = fields::Text(in, 256);
    value.recovery_backup = fields::Text(in, 128);
    value.profile_id = fields::Text(in);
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
        *field = fields::U32(in);
    value.live.revision = fields::U64(in);
    value.live.supply_voltage_mv = fields::U16(in);
    value.live.boot_counter = fields::U32(in);
    const auto quality = fields::U8(in);
    if (quality != 1 && quality != 2)
        throw std::invalid_argument("Diagnostic unknown quality");
    value.live.quality = static_cast<Quality>(quality);
}
void Put(ipc::Bytes& out, const StateResult& value) {
    Put(out, static_cast<const CapabilitiesResult&>(value));
    Put(out, value.dataset);
}
void Get(fields::View& in, StateResult& value) {
    Get(in, static_cast<CapabilitiesResult&>(value));
    Get(in, value.dataset);
}
template <class T> ipc::Bytes Encode(const T& value) {
    ipc::Bytes out;
    fields::U8(out, 1);
    Put(out, value);
    return out;
}
template <class T> T Decode(const ipc::Bytes& payload) {
    if (payload.size() > 16384)
        throw std::invalid_argument("Diagnostic payload exceeds bound");
    auto in = fields::Read(payload);
    if (fields::U8(in) != 1)
        throw std::invalid_argument("Diagnostic payload schema mismatch");
    T value;
    Get(in, value);
    fields::Finish(in);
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
    auto result = Decode<ExecutionResult>(
        transact(operation, Encode(request), timing::Remaining(request.call_deadline_mono_ns)));
    if (result.request_id != request.request_id || result.api_major != 1 ||
        result.source != "CURRENT_TCU")
        throw std::invalid_argument("Diagnostic reply context mismatch");
    return result;
}
CapabilitiesResult DiagnosticProxy::GetCapabilities(const RequestContext& request) {
    const auto operation = static_cast<ipc::OperationId>(Operation::GetCapabilities);
    auto result = Decode<CapabilitiesResult>(
        transact(operation, Encode(request), timing::Remaining(request.call_deadline_mono_ns)));
    if (result.request_id != request.request_id || result.api_major != 1 ||
        result.source != "CURRENT_TCU")
        throw std::invalid_argument("Diagnostic reply context mismatch");
    return result;
}
StateResult DiagnosticProxy::GetState(const RequestContext& request) {
    const auto operation = static_cast<ipc::OperationId>(Operation::GetState);
    auto result = Decode<StateResult>(
        transact(operation, Encode(request), timing::Remaining(request.call_deadline_mono_ns)));
    if (result.request_id != request.request_id || result.api_major != 1 ||
        result.source != "CURRENT_TCU")
        throw std::invalid_argument("Diagnostic reply context mismatch");
    return result;
}
Result DiagnosticProxy::SetLiveFixture(const SetLiveFixtureRequest& request) {
    const auto operation = static_cast<ipc::OperationId>(Operation::SetLiveFixture);
    auto result = Decode<Result>(
        transact(operation, Encode(request), timing::Remaining(request.call_deadline_mono_ns)));
    if (result.request_id != request.request_id || result.api_major != 1 ||
        result.source != "CURRENT_TCU")
        throw std::invalid_argument("Diagnostic reply context mismatch");
    return result;
}
Result DiagnosticProxy::ReplaceDtcDataset(const ReplaceDtcDatasetRequest& request) {
    const auto operation = static_cast<ipc::OperationId>(Operation::ReplaceDtcDataset);
    auto result = Decode<Result>(
        transact(operation, Encode(request), timing::Remaining(request.call_deadline_mono_ns)));
    if (result.request_id != request.request_id || result.api_major != 1 ||
        result.source != "CURRENT_TCU")
        throw std::invalid_argument("Diagnostic reply context mismatch");
    return result;
}
Result DiagnosticProxy::ResetFixture(const ResetFixtureRequest& request) {
    const auto operation = static_cast<ipc::OperationId>(Operation::ResetFixture);
    auto result = Decode<Result>(
        transact(operation, Encode(request), timing::Remaining(request.call_deadline_mono_ns)));
    if (result.request_id != request.request_id || result.api_major != 1 ||
        result.source != "CURRENT_TCU")
        throw std::invalid_argument("Diagnostic reply context mismatch");
    return result;
}
Result DiagnosticProxy::ConfigureFaults(const ConfigureFaultsRequest& request) {
    const auto operation = static_cast<ipc::OperationId>(Operation::ConfigureFaults);
    auto result = Decode<Result>(
        transact(operation, Encode(request), timing::Remaining(request.call_deadline_mono_ns)));
    if (result.request_id != request.request_id || result.api_major != 1 ||
        result.source != "CURRENT_TCU")
        throw std::invalid_argument("Diagnostic reply context mismatch");
    return result;
}

ipc::rpc::Reply DiagnosticStub::onTransact(ipc::OperationId operation, const ipc::Bytes& wire) {
    ipc::Bytes result;
    switch (static_cast<Operation>(operation)) {
    case Operation::Execute:
        result = Encode(service_->Execute(Decode<ExecutionRequest>(wire)));
        break;
    case Operation::GetCapabilities:
        result = Encode(service_->GetCapabilities(Decode<RequestContext>(wire)));
        break;
    case Operation::GetState:
        result = Encode(service_->GetState(Decode<RequestContext>(wire)));
        break;
    case Operation::SetLiveFixture:
        result = Encode(service_->SetLiveFixture(Decode<SetLiveFixtureRequest>(wire)));
        break;
    case Operation::ReplaceDtcDataset:
        result = Encode(service_->ReplaceDtcDataset(Decode<ReplaceDtcDatasetRequest>(wire)));
        break;
    case Operation::ResetFixture:
        result = Encode(service_->ResetFixture(Decode<ResetFixtureRequest>(wire)));
        break;
    case Operation::ConfigureFaults:
        result = Encode(service_->ConfigureFaults(Decode<ConfigureFaultsRequest>(wire)));
        break;
    default:
        return {ipc::Status::NotFound, {}};
    }
    return {ipc::Status::Ok, std::move(result)};
}
} // namespace tcu::diagnostic
