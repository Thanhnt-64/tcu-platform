#include "IVehicleDataMgr.h"
#include "services/Deadline.h"
#include "services/Fields.h"
#include <stdexcept>
namespace tcu::vehicle {
namespace {
void Write(ipc::Bytes&, const CallContext&);
CallContext ReadCallContext(fields::View&);
void Write(ipc::Bytes&, const Status&);
Status ReadStatus(fields::View&);
void Write(ipc::Bytes&, const ReadRequest&);
ReadRequest ReadReadRequest(fields::View&);
void Write(ipc::Bytes&, const Ack&);
Ack ReadAck(fields::View&);
void Write(ipc::Bytes&, const ObserveRequest&);
ObserveRequest ReadObserveRequest(fields::View&);
void Write(ipc::Bytes&, const ObservationControl&);
ObservationControl ReadObservationControl(fields::View&);
void Write(ipc::Bytes&, const ObservationHealth&);
ObservationHealth ReadObservationHealth(fields::View&);
void Write(ipc::Bytes&, const SignalView&);
SignalView ReadSignalView(fields::View&);
void Write(ipc::Bytes&, const PowerProjection&);
PowerProjection ReadPowerProjection(fields::View&);
void Write(ipc::Bytes&, const VehicleSnapshot&);
VehicleSnapshot ReadVehicleSnapshot(fields::View&);
void Write(ipc::Bytes&, const SnapshotResult&);
SnapshotResult ReadSnapshotResult(fields::View&);
void Write(ipc::Bytes&, const SignalRequest&);
SignalRequest ReadSignalRequest(fields::View&);
void Write(ipc::Bytes&, const SignalResult&);
SignalResult ReadSignalResult(fields::View&);
void Write(ipc::Bytes&, const SourceUpdate&);
SourceUpdate ReadSourceUpdate(fields::View&);
void Write(ipc::Bytes&, const FrameRequest&);
FrameRequest ReadFrameRequest(fields::View&);
void Write(ipc::Bytes&, const Observation&);
Observation ReadObservation(fields::View&);
void Write(ipc::Bytes&, const Change&);
Change ReadChange(fields::View&);
void Write(ipc::Bytes& out, const CallContext& value) {
    fields::Text(out, value.request_id, 64);
    fields::I64(out, value.call_deadline);
    fields::U16(out, value.schema);
}
CallContext ReadCallContext(fields::View& in) {
    CallContext value;
    value.request_id = fields::Text(in, 64);
    value.call_deadline = fields::I64(in);
    value.schema = fields::U16(in);
    return value;
}
void Write(ipc::Bytes& out, const Status& value) {
    if (static_cast<unsigned>(value.error) >= 27)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.error));
    fields::Text(out, value.detail, 256);
    fields::Text(out, value.request_id, 64);
}
Status ReadStatus(fields::View& in) {
    Status value;
    const auto enum1 = fields::U8(in);
    if (enum1 >= 27)
        throw std::invalid_argument("Unknown enum");
    value.error = static_cast<Error>(enum1);
    value.detail = fields::Text(in, 256);
    value.request_id = fields::Text(in, 64);
    return value;
}
void Write(ipc::Bytes& out, const ReadRequest& value) {
    Write(out, value.ctx);
}
ReadRequest ReadReadRequest(fields::View& in) {
    ReadRequest value;
    value.ctx = ReadCallContext(in);
    return value;
}
void Write(ipc::Bytes& out, const Ack& value) {
    Write(out, value.status);
}
Ack ReadAck(fields::View& in) {
    Ack value;
    value.status = ReadStatus(in);
    return value;
}
void Write(ipc::Bytes& out, const ObserveRequest& value) {
    Write(out, value.ctx);
    fields::Text(out, value.listener_name, 64);
}
ObserveRequest ReadObserveRequest(fields::View& in) {
    ObserveRequest value;
    value.ctx = ReadCallContext(in);
    value.listener_name = fields::Text(in, 64);
    return value;
}
void Write(ipc::Bytes& out, const ObservationControl& value) {
    Write(out, value.ctx);
    fields::Text(out, value.subscription_id, 64);
    fields::U64(out, value.initial_revision);
}
ObservationControl ReadObservationControl(fields::View& in) {
    ObservationControl value;
    value.ctx = ReadCallContext(in);
    value.subscription_id = fields::Text(in, 64);
    value.initial_revision = fields::U64(in);
    return value;
}
void Write(ipc::Bytes& out, const ObservationHealth& value) {
    Write(out, value.status);
    fields::I64(out, value.valid_until);
    fields::U64(out, value.latest_revision);
}
ObservationHealth ReadObservationHealth(fields::View& in) {
    ObservationHealth value;
    value.status = ReadStatus(in);
    value.valid_until = fields::I64(in);
    value.latest_revision = fields::U64(in);
    return value;
}
void Write(ipc::Bytes& out, const SignalView& value) {
    fields::Bool(out, value.last_valid_source_generation.has_value());
    if (value.last_valid_source_generation) {
        fields::Text(out, *value.last_valid_source_generation, 64);
    }
    if (static_cast<unsigned>(value.id) >= 4)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.id));
    fields::Bool(out, value.value.has_value());
    if (value.value) {
        fields::F64(out, *value.value);
    }
    fields::Text(out, value.unit, 64);
    if (static_cast<unsigned>(value.value_status) >= 3)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.value_status));
    if (static_cast<unsigned>(value.last_input_status) >= 3)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.last_input_status));
    fields::Bool(out, value.last_valid_received_at.has_value());
    if (value.last_valid_received_at) {
        fields::I64(out, *value.last_valid_received_at);
    }
    fields::Bool(out, value.receive_age_ms.has_value());
    if (value.receive_age_ms) {
        fields::U64(out, *value.receive_age_ms);
    }
    fields::Text(out, value.reason, 64);
}
SignalView ReadSignalView(fields::View& in) {
    SignalView value;
    if (fields::Bool(in))
        value.last_valid_source_generation = fields::Text(in, 64);
    const auto enum2 = fields::U8(in);
    if (enum2 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.id = static_cast<SignalId>(enum2);
    if (fields::Bool(in)) {
        double optional3{};
        optional3 = fields::F64(in);
        value.value = std::move(optional3);
    }
    value.unit = fields::Text(in, 64);
    const auto enum4 = fields::U8(in);
    if (enum4 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.value_status = static_cast<ValueStatus>(enum4);
    const auto enum5 = fields::U8(in);
    if (enum5 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.last_input_status = static_cast<InputStatus>(enum5);
    if (fields::Bool(in)) {
        std::int64_t optional6{};
        optional6 = fields::I64(in);
        value.last_valid_received_at = std::move(optional6);
    }
    if (fields::Bool(in)) {
        std::uint64_t optional7{};
        optional7 = fields::U64(in);
        value.receive_age_ms = std::move(optional7);
    }
    value.reason = fields::Text(in, 64);
    return value;
}
void Write(ipc::Bytes& out, const PowerProjection& value) {
    fields::Bool(out, value.last_known.has_value());
    if (value.last_known) {
        fields::Blob(out, tcu::power::EncodeSnapshot(*value.last_known), 4096);
    }
    fields::Bool(out, value.current.has_value());
    if (value.current) {
        fields::Blob(out, tcu::power::EncodeSnapshot(*value.current), 4096);
    }
    if (static_cast<unsigned>(value.authority) >= 2)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.authority));
    fields::Text(out, value.reason, 64);
    fields::Bool(out, value.owner_observed_at.has_value());
    if (value.owner_observed_at) {
        fields::I64(out, *value.owner_observed_at);
    }
    fields::Bool(out, value.source_observation_age_ms.has_value());
    if (value.source_observation_age_ms) {
        fields::U64(out, *value.source_observation_age_ms);
    }
    fields::Bool(out, value.cache_valid_until.has_value());
    if (value.cache_valid_until) {
        fields::I64(out, *value.cache_valid_until);
    }
    fields::Bool(out, value.current_receive_age_ms.has_value());
    if (value.current_receive_age_ms) {
        fields::U64(out, *value.current_receive_age_ms);
    }
}
PowerProjection ReadPowerProjection(fields::View& in) {
    PowerProjection value;
    if (fields::Bool(in)) {
        tcu::power::PowerSnapshot optional8{};
        optional8 = tcu::power::DecodeSnapshot(fields::Blob(in, 4096));
        value.last_known = std::move(optional8);
    }
    if (fields::Bool(in)) {
        tcu::power::PowerSnapshot optional9{};
        optional9 = tcu::power::DecodeSnapshot(fields::Blob(in, 4096));
        value.current = std::move(optional9);
    }
    const auto enum10 = fields::U8(in);
    if (enum10 >= 2)
        throw std::invalid_argument("Unknown enum");
    value.authority = static_cast<Authority>(enum10);
    value.reason = fields::Text(in, 64);
    if (fields::Bool(in)) {
        std::int64_t optional11{};
        optional11 = fields::I64(in);
        value.owner_observed_at = std::move(optional11);
    }
    if (fields::Bool(in)) {
        std::uint64_t optional12{};
        optional12 = fields::U64(in);
        value.source_observation_age_ms = std::move(optional12);
    }
    if (fields::Bool(in)) {
        std::int64_t optional13{};
        optional13 = fields::I64(in);
        value.cache_valid_until = std::move(optional13);
    }
    if (fields::Bool(in)) {
        std::uint64_t optional14{};
        optional14 = fields::U64(in);
        value.current_receive_age_ms = std::move(optional14);
    }
    return value;
}
void Write(ipc::Bytes& out, const VehicleSnapshot& value) {
    fields::Text(out, value.boot_id, 64);
    fields::Text(out, value.clock_id, 64);
    fields::Text(out, value.generation, 64);
    fields::U64(out, value.revision);
    fields::I64(out, value.evaluated_at);
    fields::Text(out, value.profile_ref, 64);
    Write(out, value.speed);
    Write(out, value.fuel);
    Write(out, value.ignition);
    fields::Text(out, value.source_generation, 64);
    if (static_cast<unsigned>(value.endpoint) >= 3)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.endpoint));
    fields::Bool(out, value.ready);
    fields::Bool(out, value.stopping);
    fields::U64(out, value.accepted_frames);
    fields::U64(out, value.rejected_frames);
    fields::U64(out, value.unmapped_frames);
    fields::U64(out, value.dropped_frames);
    fields::Bool(out, value.counters_saturated);
    fields::Text(out, value.last_reject_reason, 64);
}
VehicleSnapshot ReadVehicleSnapshot(fields::View& in) {
    VehicleSnapshot value;
    value.boot_id = fields::Text(in, 64);
    value.clock_id = fields::Text(in, 64);
    value.generation = fields::Text(in, 64);
    value.revision = fields::U64(in);
    value.evaluated_at = fields::I64(in);
    value.profile_ref = fields::Text(in, 64);
    value.speed = ReadSignalView(in);
    value.fuel = ReadSignalView(in);
    value.ignition = ReadPowerProjection(in);
    value.source_generation = fields::Text(in, 64);
    const auto enum15 = fields::U8(in);
    if (enum15 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.endpoint = static_cast<EndpointState>(enum15);
    value.ready = fields::Bool(in);
    value.stopping = fields::Bool(in);
    value.accepted_frames = fields::U64(in);
    value.rejected_frames = fields::U64(in);
    value.unmapped_frames = fields::U64(in);
    value.dropped_frames = fields::U64(in);
    value.counters_saturated = fields::Bool(in);
    value.last_reject_reason = fields::Text(in, 64);
    return value;
}
void Write(ipc::Bytes& out, const SnapshotResult& value) {
    Write(out, value.status);
    Write(out, value.snapshot);
}
SnapshotResult ReadSnapshotResult(fields::View& in) {
    SnapshotResult value;
    value.status = ReadStatus(in);
    value.snapshot = ReadVehicleSnapshot(in);
    return value;
}
void Write(ipc::Bytes& out, const SignalRequest& value) {
    Write(out, value.ctx);
    if (static_cast<unsigned>(value.signal) >= 4)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.signal));
}
SignalRequest ReadSignalRequest(fields::View& in) {
    SignalRequest value;
    value.ctx = ReadCallContext(in);
    const auto enum16 = fields::U8(in);
    if (enum16 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.signal = static_cast<SignalId>(enum16);
    return value;
}
void Write(ipc::Bytes& out, const SignalResult& value) {
    Write(out, value.status);
    Write(out, value.snapshot);
}
SignalResult ReadSignalResult(fields::View& in) {
    SignalResult value;
    value.status = ReadStatus(in);
    value.snapshot = ReadVehicleSnapshot(in);
    return value;
}
void Write(ipc::Bytes& out, const SourceUpdate& value) {
    Write(out, value.ctx);
    fields::Text(out, value.expected_generation, 64);
    fields::Text(out, value.generation, 64);
    fields::Bool(out, value.connected);
}
SourceUpdate ReadSourceUpdate(fields::View& in) {
    SourceUpdate value;
    value.ctx = ReadCallContext(in);
    value.expected_generation = fields::Text(in, 64);
    value.generation = fields::Text(in, 64);
    value.connected = fields::Bool(in);
    return value;
}
void Write(ipc::Bytes& out, const FrameRequest& value) {
    Write(out, value.ctx);
    fields::Text(out, value.generation, 64);
    fields::U64(out, value.sequence);
    fields::U32(out, value.can_id);
    fields::U8(out, value.flags);
    fields::U8(out, value.dlc);
    fields::Blob(out, value.data, 64);
}
FrameRequest ReadFrameRequest(fields::View& in) {
    FrameRequest value;
    value.ctx = ReadCallContext(in);
    value.generation = fields::Text(in, 64);
    value.sequence = fields::U64(in);
    value.can_id = fields::U32(in);
    value.flags = fields::U8(in);
    value.dlc = fields::U8(in);
    value.data = fields::Blob(in, 64);
    return value;
}
void Write(ipc::Bytes& out, const Observation& value) {
    Write(out, value.status);
    fields::Text(out, value.subscription_id, 64);
    fields::I64(out, value.valid_until);
    Write(out, value.snapshot);
}
Observation ReadObservation(fields::View& in) {
    Observation value;
    value.status = ReadStatus(in);
    value.subscription_id = fields::Text(in, 64);
    value.valid_until = fields::I64(in);
    value.snapshot = ReadVehicleSnapshot(in);
    return value;
}
void Write(ipc::Bytes& out, const Change& value) {
    Write(out, value.ctx);
    fields::Text(out, value.subscription_id, 64);
    fields::I64(out, value.valid_until);
    Write(out, value.snapshot);
    fields::Bool(out, value.gap);
    fields::Text(out, value.reason, 256);
}
Change ReadChange(fields::View& in) {
    Change value;
    value.ctx = ReadCallContext(in);
    value.subscription_id = fields::Text(in, 64);
    value.valid_until = fields::I64(in);
    value.snapshot = ReadVehicleSnapshot(in);
    value.gap = fields::Bool(in);
    value.reason = fields::Text(in, 256);
    return value;
}
} // namespace
const char* ToString(Error error) {
    static constexpr const char* names[] = {"OK",
                                            "AUTH_DENIED",
                                            "INVALID_REQUEST",
                                            "UNSUPPORTED_VERSION",
                                            "NOT_READY",
                                            "STOPPING",
                                            "RESOURCE_EXHAUSTED",
                                            "CLOCK_DOMAIN_MISMATCH",
                                            "STALE_CONTEXT",
                                            "ADMISSION_EXPIRED",
                                            "INPUT_NOT_AUTHORITATIVE",
                                            "HOLD_BUDGET_UNAVAILABLE",
                                            "GATE_UNAVAILABLE",
                                            "TOKEN_OWNER_MISMATCH",
                                            "TOKEN_EXPIRED",
                                            "TOKEN_UNKNOWN",
                                            "UNKNOWN_SIGNAL",
                                            "RESYNC_REQUIRED",
                                            "NO_CHANGE",
                                            "DEPENDENCY_UNAVAILABLE",
                                            "CONFLICT",
                                            "NOT_USABLE",
                                            "ROUTE_OWNER_CONFLICT",
                                            "ROUTE_APPLY_FAILED",
                                            "ROUTE_VERIFY_FAILED",
                                            "ROUTE_STATE_UNKNOWN",
                                            "OUTCOME_UNCERTAIN"};
    const auto index = static_cast<unsigned>(error);
    return index < sizeof(names) / sizeof(names[0]) ? names[index] : "UNKNOWN_ERROR";
}
ipc::Bytes EncodeSnapshot(const VehicleSnapshot& value) {
    ipc::Bytes out;
    Write(out, value);
    return out;
}
VehicleSnapshot DecodeSnapshot(const ipc::Bytes& bytes) {
    auto in = fields::Read(bytes);
    auto value = ReadVehicleSnapshot(in);
    fields::Finish(in);
    return value;
}
IVehicleDataMgr::~IVehicleDataMgr() = default;
SnapshotResult VehicleDataMgrProxy::ReadSnapshot(const ReadRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(1, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadSnapshotResult(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
SignalResult VehicleDataMgrProxy::ReadSignal(const SignalRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(2, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadSignalResult(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
SnapshotResult VehicleDataMgrProxy::GetStatus(const ReadRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(3, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadSnapshotResult(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Observation VehicleDataMgrProxy::ObserveState(const ObserveRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(4, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadObservation(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Ack VehicleDataMgrProxy::ActivateObservation(const ObservationControl& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(5, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadAck(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Ack VehicleDataMgrProxy::Unobserve(const ObservationControl& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(6, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadAck(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
ObservationHealth VehicleDataMgrProxy::CheckObservation(const ObservationControl& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(7, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadObservationHealth(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
ipc::rpc::Reply VehicleDataMgrStub::onTransact(ipc::OperationId operation, const ipc::Bytes& wire) {
    if (wire.size() > 4096)
        return {ipc::Status::InvalidRequest, {}};
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    ipc::Bytes out;
    fields::U16(out, 2);
    switch (operation) {
    case 1: {
        const auto request = ReadReadRequest(in);
        fields::Finish(in);
        Write(out, service_->ReadSnapshot(request));
        break;
    }
    case 2: {
        const auto request = ReadSignalRequest(in);
        fields::Finish(in);
        Write(out, service_->ReadSignal(request));
        break;
    }
    case 3: {
        const auto request = ReadReadRequest(in);
        fields::Finish(in);
        Write(out, service_->GetStatus(request));
        break;
    }
    case 4: {
        const auto request = ReadObserveRequest(in);
        fields::Finish(in);
        Write(out, service_->ObserveState(request));
        break;
    }
    case 5: {
        const auto request = ReadObservationControl(in);
        fields::Finish(in);
        Write(out, service_->ActivateObservation(request));
        break;
    }
    case 6: {
        const auto request = ReadObservationControl(in);
        fields::Finish(in);
        Write(out, service_->Unobserve(request));
        break;
    }
    case 7: {
        const auto request = ReadObservationControl(in);
        fields::Finish(in);
        Write(out, service_->CheckObservation(request));
        break;
    }
    default:
        return {ipc::Status::NotFound, {}};
    }
    return {ipc::Status::Ok, std::move(out)};
}
IVehicleDataFixture::~IVehicleDataFixture() = default;
Ack VehicleDataFixtureProxy::SetSource(const SourceUpdate& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(1, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadAck(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Ack VehicleDataFixtureProxy::InjectFrame(const FrameRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(2, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadAck(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
ipc::rpc::Reply VehicleDataFixtureStub::onTransact(ipc::OperationId operation,
                                                   const ipc::Bytes& wire) {
    if (wire.size() > 4096)
        return {ipc::Status::InvalidRequest, {}};
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    ipc::Bytes out;
    fields::U16(out, 2);
    switch (operation) {
    case 1: {
        const auto request = ReadSourceUpdate(in);
        fields::Finish(in);
        Write(out, service_->SetSource(request));
        break;
    }
    case 2: {
        const auto request = ReadFrameRequest(in);
        fields::Finish(in);
        Write(out, service_->InjectFrame(request));
        break;
    }
    default:
        return {ipc::Status::NotFound, {}};
    }
    return {ipc::Status::Ok, std::move(out)};
}
IVehicleDataListener::~IVehicleDataListener() = default;
Ack VehicleDataListenerProxy::OnChanged(const Change& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(1, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadAck(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
ipc::rpc::Reply VehicleDataListenerStub::onTransact(ipc::OperationId operation,
                                                    const ipc::Bytes& wire) {
    if (wire.size() > 16384)
        return {ipc::Status::InvalidRequest, {}};
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    ipc::Bytes out;
    fields::U16(out, 2);
    switch (operation) {
    case 1: {
        const auto request = ReadChange(in);
        fields::Finish(in);
        Write(out, service_->OnChanged(request));
        break;
    }
    default:
        return {ipc::Status::NotFound, {}};
    }
    return {ipc::Status::Ok, std::move(out)};
}
} // namespace tcu::vehicle
