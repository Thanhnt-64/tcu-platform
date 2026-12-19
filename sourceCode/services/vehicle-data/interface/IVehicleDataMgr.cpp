#include "IVehicleDataMgr.h"
#include "BinaryCodec.h"
#include "BinderAuth.h"
#include <stdexcept>
namespace tcu::vehicle {
namespace {
using support::Reader;
using support::Writer;
void Write(Writer&, const CallContext&);
CallContext ReadCallContext(Reader&);
void Write(Writer&, const Status&);
Status ReadStatus(Reader&);
void Write(Writer&, const ReadRequest&);
ReadRequest ReadReadRequest(Reader&);
void Write(Writer&, const Ack&);
Ack ReadAck(Reader&);
void Write(Writer&, const ObserveRequest&);
ObserveRequest ReadObserveRequest(Reader&);
void Write(Writer&, const ObservationControl&);
ObservationControl ReadObservationControl(Reader&);
void Write(Writer&, const ObservationHealth&);
ObservationHealth ReadObservationHealth(Reader&);
void Write(Writer&, const SignalView&);
SignalView ReadSignalView(Reader&);
void Write(Writer&, const PowerProjection&);
PowerProjection ReadPowerProjection(Reader&);
void Write(Writer&, const VehicleSnapshot&);
VehicleSnapshot ReadVehicleSnapshot(Reader&);
void Write(Writer&, const SnapshotResult&);
SnapshotResult ReadSnapshotResult(Reader&);
void Write(Writer&, const SignalRequest&);
SignalRequest ReadSignalRequest(Reader&);
void Write(Writer&, const SignalResult&);
SignalResult ReadSignalResult(Reader&);
void Write(Writer&, const SourceUpdate&);
SourceUpdate ReadSourceUpdate(Reader&);
void Write(Writer&, const FrameRequest&);
FrameRequest ReadFrameRequest(Reader&);
void Write(Writer&, const Observation&);
Observation ReadObservation(Reader&);
void Write(Writer&, const Change&);
Change ReadChange(Reader&);
void Write(Writer& out, const CallContext& value) {
    out.Text(value.request_id, 64);
    out.I64(value.call_deadline);
    out.U16(value.schema);
}
CallContext ReadCallContext(Reader& in) {
    CallContext value;
    value.request_id = in.Text(64);
    value.call_deadline = in.I64();
    value.schema = in.U16();
    return value;
}
void Write(Writer& out, const Status& value) {
    if (static_cast<unsigned>(value.error) >= 27)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.error));
    out.Text(value.detail, 256);
    out.Text(value.request_id, 64);
}
Status ReadStatus(Reader& in) {
    Status value;
    const auto enum1 = in.U8();
    if (enum1 >= 27)
        throw std::invalid_argument("Unknown enum");
    value.error = static_cast<Error>(enum1);
    value.detail = in.Text(256);
    value.request_id = in.Text(64);
    return value;
}
void Write(Writer& out, const ReadRequest& value) {
    Write(out, value.ctx);
}
ReadRequest ReadReadRequest(Reader& in) {
    ReadRequest value;
    value.ctx = ReadCallContext(in);
    return value;
}
void Write(Writer& out, const Ack& value) {
    Write(out, value.status);
}
Ack ReadAck(Reader& in) {
    Ack value;
    value.status = ReadStatus(in);
    return value;
}
void Write(Writer& out, const ObserveRequest& value) {
    Write(out, value.ctx);
    out.Text(value.listener_name, 64);
}
ObserveRequest ReadObserveRequest(Reader& in) {
    ObserveRequest value;
    value.ctx = ReadCallContext(in);
    value.listener_name = in.Text(64);
    return value;
}
void Write(Writer& out, const ObservationControl& value) {
    Write(out, value.ctx);
    out.Text(value.subscription_id, 64);
    out.U64(value.initial_revision);
}
ObservationControl ReadObservationControl(Reader& in) {
    ObservationControl value;
    value.ctx = ReadCallContext(in);
    value.subscription_id = in.Text(64);
    value.initial_revision = in.U64();
    return value;
}
void Write(Writer& out, const ObservationHealth& value) {
    Write(out, value.status);
    out.I64(value.valid_until);
    out.U64(value.latest_revision);
}
ObservationHealth ReadObservationHealth(Reader& in) {
    ObservationHealth value;
    value.status = ReadStatus(in);
    value.valid_until = in.I64();
    value.latest_revision = in.U64();
    return value;
}
void Write(Writer& out, const SignalView& value) {
    out.Bool(value.last_valid_source_generation.has_value());
    if (value.last_valid_source_generation) {
        out.Text(*value.last_valid_source_generation, 64);
    }
    if (static_cast<unsigned>(value.id) >= 4)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.id));
    out.Bool(value.value.has_value());
    if (value.value) {
        out.F64(*value.value);
    }
    out.Text(value.unit, 64);
    if (static_cast<unsigned>(value.value_status) >= 3)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.value_status));
    if (static_cast<unsigned>(value.last_input_status) >= 3)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.last_input_status));
    out.Bool(value.last_valid_received_at.has_value());
    if (value.last_valid_received_at) {
        out.I64(*value.last_valid_received_at);
    }
    out.Bool(value.receive_age_ms.has_value());
    if (value.receive_age_ms) {
        out.U64(*value.receive_age_ms);
    }
    out.Text(value.reason, 64);
}
SignalView ReadSignalView(Reader& in) {
    SignalView value;
    if (in.Bool())
        value.last_valid_source_generation = in.Text(64);
    const auto enum2 = in.U8();
    if (enum2 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.id = static_cast<SignalId>(enum2);
    if (in.Bool()) {
        double optional3{};
        optional3 = in.F64();
        value.value = std::move(optional3);
    }
    value.unit = in.Text(64);
    const auto enum4 = in.U8();
    if (enum4 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.value_status = static_cast<ValueStatus>(enum4);
    const auto enum5 = in.U8();
    if (enum5 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.last_input_status = static_cast<InputStatus>(enum5);
    if (in.Bool()) {
        std::int64_t optional6{};
        optional6 = in.I64();
        value.last_valid_received_at = std::move(optional6);
    }
    if (in.Bool()) {
        std::uint64_t optional7{};
        optional7 = in.U64();
        value.receive_age_ms = std::move(optional7);
    }
    value.reason = in.Text(64);
    return value;
}
void Write(Writer& out, const PowerProjection& value) {
    out.Bool(value.last_known.has_value());
    if (value.last_known) {
        out.Blob(tcu::power::EncodeSnapshot(*value.last_known), 4096);
    }
    out.Bool(value.current.has_value());
    if (value.current) {
        out.Blob(tcu::power::EncodeSnapshot(*value.current), 4096);
    }
    if (static_cast<unsigned>(value.authority) >= 2)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.authority));
    out.Text(value.reason, 64);
    out.Bool(value.owner_observed_at.has_value());
    if (value.owner_observed_at) {
        out.I64(*value.owner_observed_at);
    }
    out.Bool(value.source_observation_age_ms.has_value());
    if (value.source_observation_age_ms) {
        out.U64(*value.source_observation_age_ms);
    }
    out.Bool(value.cache_valid_until.has_value());
    if (value.cache_valid_until) {
        out.I64(*value.cache_valid_until);
    }
    out.Bool(value.current_receive_age_ms.has_value());
    if (value.current_receive_age_ms) {
        out.U64(*value.current_receive_age_ms);
    }
}
PowerProjection ReadPowerProjection(Reader& in) {
    PowerProjection value;
    if (in.Bool()) {
        tcu::power::PowerSnapshot optional8{};
        optional8 = tcu::power::DecodeSnapshot(in.Blob(4096));
        value.last_known = std::move(optional8);
    }
    if (in.Bool()) {
        tcu::power::PowerSnapshot optional9{};
        optional9 = tcu::power::DecodeSnapshot(in.Blob(4096));
        value.current = std::move(optional9);
    }
    const auto enum10 = in.U8();
    if (enum10 >= 2)
        throw std::invalid_argument("Unknown enum");
    value.authority = static_cast<Authority>(enum10);
    value.reason = in.Text(64);
    if (in.Bool()) {
        std::int64_t optional11{};
        optional11 = in.I64();
        value.owner_observed_at = std::move(optional11);
    }
    if (in.Bool()) {
        std::uint64_t optional12{};
        optional12 = in.U64();
        value.source_observation_age_ms = std::move(optional12);
    }
    if (in.Bool()) {
        std::int64_t optional13{};
        optional13 = in.I64();
        value.cache_valid_until = std::move(optional13);
    }
    if (in.Bool()) {
        std::uint64_t optional14{};
        optional14 = in.U64();
        value.current_receive_age_ms = std::move(optional14);
    }
    return value;
}
void Write(Writer& out, const VehicleSnapshot& value) {
    out.Text(value.boot_id, 64);
    out.Text(value.clock_id, 64);
    out.Text(value.generation, 64);
    out.U64(value.revision);
    out.I64(value.evaluated_at);
    out.Text(value.profile_ref, 64);
    Write(out, value.speed);
    Write(out, value.fuel);
    Write(out, value.ignition);
    out.Text(value.source_generation, 64);
    if (static_cast<unsigned>(value.endpoint) >= 3)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.endpoint));
    out.Bool(value.ready);
    out.Bool(value.stopping);
    out.U64(value.accepted_frames);
    out.U64(value.rejected_frames);
    out.U64(value.unmapped_frames);
    out.U64(value.dropped_frames);
    out.Bool(value.counters_saturated);
    out.Text(value.last_reject_reason, 64);
}
VehicleSnapshot ReadVehicleSnapshot(Reader& in) {
    VehicleSnapshot value;
    value.boot_id = in.Text(64);
    value.clock_id = in.Text(64);
    value.generation = in.Text(64);
    value.revision = in.U64();
    value.evaluated_at = in.I64();
    value.profile_ref = in.Text(64);
    value.speed = ReadSignalView(in);
    value.fuel = ReadSignalView(in);
    value.ignition = ReadPowerProjection(in);
    value.source_generation = in.Text(64);
    const auto enum15 = in.U8();
    if (enum15 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.endpoint = static_cast<EndpointState>(enum15);
    value.ready = in.Bool();
    value.stopping = in.Bool();
    value.accepted_frames = in.U64();
    value.rejected_frames = in.U64();
    value.unmapped_frames = in.U64();
    value.dropped_frames = in.U64();
    value.counters_saturated = in.Bool();
    value.last_reject_reason = in.Text(64);
    return value;
}
void Write(Writer& out, const SnapshotResult& value) {
    Write(out, value.status);
    Write(out, value.snapshot);
}
SnapshotResult ReadSnapshotResult(Reader& in) {
    SnapshotResult value;
    value.status = ReadStatus(in);
    value.snapshot = ReadVehicleSnapshot(in);
    return value;
}
void Write(Writer& out, const SignalRequest& value) {
    Write(out, value.ctx);
    if (static_cast<unsigned>(value.signal) >= 4)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.signal));
}
SignalRequest ReadSignalRequest(Reader& in) {
    SignalRequest value;
    value.ctx = ReadCallContext(in);
    const auto enum16 = in.U8();
    if (enum16 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.signal = static_cast<SignalId>(enum16);
    return value;
}
void Write(Writer& out, const SignalResult& value) {
    Write(out, value.status);
    Write(out, value.snapshot);
}
SignalResult ReadSignalResult(Reader& in) {
    SignalResult value;
    value.status = ReadStatus(in);
    value.snapshot = ReadVehicleSnapshot(in);
    return value;
}
void Write(Writer& out, const SourceUpdate& value) {
    Write(out, value.ctx);
    out.Text(value.expected_generation, 64);
    out.Text(value.generation, 64);
    out.Bool(value.connected);
}
SourceUpdate ReadSourceUpdate(Reader& in) {
    SourceUpdate value;
    value.ctx = ReadCallContext(in);
    value.expected_generation = in.Text(64);
    value.generation = in.Text(64);
    value.connected = in.Bool();
    return value;
}
void Write(Writer& out, const FrameRequest& value) {
    Write(out, value.ctx);
    out.Text(value.generation, 64);
    out.U64(value.sequence);
    out.U32(value.can_id);
    out.U8(value.flags);
    out.U8(value.dlc);
    out.Blob(value.data, 64);
}
FrameRequest ReadFrameRequest(Reader& in) {
    FrameRequest value;
    value.ctx = ReadCallContext(in);
    value.generation = in.Text(64);
    value.sequence = in.U64();
    value.can_id = in.U32();
    value.flags = in.U8();
    value.dlc = in.U8();
    value.data = in.Blob(64);
    return value;
}
void Write(Writer& out, const Observation& value) {
    Write(out, value.status);
    out.Text(value.subscription_id, 64);
    out.I64(value.valid_until);
    Write(out, value.snapshot);
}
Observation ReadObservation(Reader& in) {
    Observation value;
    value.status = ReadStatus(in);
    value.subscription_id = in.Text(64);
    value.valid_until = in.I64();
    value.snapshot = ReadVehicleSnapshot(in);
    return value;
}
void Write(Writer& out, const Change& value) {
    Write(out, value.ctx);
    out.Text(value.subscription_id, 64);
    out.I64(value.valid_until);
    Write(out, value.snapshot);
    out.Bool(value.gap);
    out.Text(value.reason, 256);
}
Change ReadChange(Reader& in) {
    Change value;
    value.ctx = ReadCallContext(in);
    value.subscription_id = in.Text(64);
    value.valid_until = in.I64();
    value.snapshot = ReadVehicleSnapshot(in);
    value.gap = in.Bool();
    value.reason = in.Text(256);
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
    Writer out;
    Write(out, value);
    return std::move(out.bytes);
}
VehicleSnapshot DecodeSnapshot(const ipc::Bytes& bytes) {
    Reader in(bytes);
    auto value = ReadVehicleSnapshot(in);
    in.Finish();
    return value;
}
IVehicleDataMgr::~IVehicleDataMgr() = default;
SnapshotResult VehicleDataMgrProxy::ReadSnapshot(const ReadRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              VehicleDataMgrApi::id,
                                              VehicleDataMgrApi::name,
                                              1,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(1, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadSnapshotResult(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
SignalResult VehicleDataMgrProxy::ReadSignal(const SignalRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              VehicleDataMgrApi::id,
                                              VehicleDataMgrApi::name,
                                              2,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(2, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadSignalResult(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
SnapshotResult VehicleDataMgrProxy::GetStatus(const ReadRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              VehicleDataMgrApi::id,
                                              VehicleDataMgrApi::name,
                                              3,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(3, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadSnapshotResult(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Observation VehicleDataMgrProxy::ObserveState(const ObserveRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              VehicleDataMgrApi::id,
                                              VehicleDataMgrApi::name,
                                              4,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(4, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadObservation(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Ack VehicleDataMgrProxy::ActivateObservation(const ObservationControl& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              VehicleDataMgrApi::id,
                                              VehicleDataMgrApi::name,
                                              5,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(5, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadAck(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Ack VehicleDataMgrProxy::Unobserve(const ObservationControl& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              VehicleDataMgrApi::id,
                                              VehicleDataMgrApi::name,
                                              6,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(6, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadAck(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
ObservationHealth VehicleDataMgrProxy::CheckObservation(const ObservationControl& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              VehicleDataMgrApi::id,
                                              VehicleDataMgrApi::name,
                                              7,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(7, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadObservationHealth(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
ipc::rpc::Reply VehicleDataMgrStub::onTransact(ipc::OperationId operation, const ipc::Bytes& wire) {
    try {
        if (wire.size() > 4096)
            return {ipc::Status::InvalidRequest, {}};
        const auto call =
            security::DecodeRequest(context(), VehicleDataMgrApi::name, operation, wire);
        security::CallingPeerScope scope(call.caller);
        Reader in(call.payload);
        if (in.U16() != 1)
            throw std::invalid_argument("Unsupported payload schema");
        Writer out;
        out.U16(1);
        switch (operation) {
        case 1: {
            const auto request = ReadReadRequest(in);
            in.Finish();
            Write(out, service_->ReadSnapshot(request));
            break;
        }
        case 2: {
            const auto request = ReadSignalRequest(in);
            in.Finish();
            Write(out, service_->ReadSignal(request));
            break;
        }
        case 3: {
            const auto request = ReadReadRequest(in);
            in.Finish();
            Write(out, service_->GetStatus(request));
            break;
        }
        case 4: {
            const auto request = ReadObserveRequest(in);
            in.Finish();
            Write(out, service_->ObserveState(request));
            break;
        }
        case 5: {
            const auto request = ReadObservationControl(in);
            in.Finish();
            Write(out, service_->ActivateObservation(request));
            break;
        }
        case 6: {
            const auto request = ReadObservationControl(in);
            in.Finish();
            Write(out, service_->Unobserve(request));
            break;
        }
        case 7: {
            const auto request = ReadObservationControl(in);
            in.Finish();
            Write(out, service_->CheckObservation(request));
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
IVehicleDataFixture::~IVehicleDataFixture() = default;
Ack VehicleDataFixtureProxy::SetSource(const SourceUpdate& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              VehicleDataFixtureApi::id,
                                              VehicleDataFixtureApi::name,
                                              1,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(1, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadAck(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Ack VehicleDataFixtureProxy::InjectFrame(const FrameRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              VehicleDataFixtureApi::id,
                                              VehicleDataFixtureApi::name,
                                              2,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(2, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadAck(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
ipc::rpc::Reply VehicleDataFixtureStub::onTransact(ipc::OperationId operation,
                                                   const ipc::Bytes& wire) {
    try {
        if (wire.size() > 4096)
            return {ipc::Status::InvalidRequest, {}};
        const auto call =
            security::DecodeRequest(context(), VehicleDataFixtureApi::name, operation, wire);
        security::CallingPeerScope scope(call.caller);
        Reader in(call.payload);
        if (in.U16() != 1)
            throw std::invalid_argument("Unsupported payload schema");
        Writer out;
        out.U16(1);
        switch (operation) {
        case 1: {
            const auto request = ReadSourceUpdate(in);
            in.Finish();
            Write(out, service_->SetSource(request));
            break;
        }
        case 2: {
            const auto request = ReadFrameRequest(in);
            in.Finish();
            Write(out, service_->InjectFrame(request));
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
IVehicleDataListener::~IVehicleDataListener() = default;
Ack VehicleDataListenerProxy::OnChanged(const Change& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              VehicleDataListenerApi::id,
                                              VehicleDataListenerApi::name,
                                              1,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(1, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadAck(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
ipc::rpc::Reply VehicleDataListenerStub::onTransact(ipc::OperationId operation,
                                                    const ipc::Bytes& wire) {
    try {
        if (wire.size() > 16384)
            return {ipc::Status::InvalidRequest, {}};
        const auto call =
            security::DecodeRequest(context(), VehicleDataListenerApi::name, operation, wire);
        security::CallingPeerScope scope(call.caller);
        Reader in(call.payload);
        if (in.U16() != 1)
            throw std::invalid_argument("Unsupported payload schema");
        Writer out;
        out.U16(1);
        switch (operation) {
        case 1: {
            const auto request = ReadChange(in);
            in.Finish();
            Write(out, service_->OnChanged(request));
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
} // namespace tcu::vehicle
