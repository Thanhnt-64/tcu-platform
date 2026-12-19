#include "IPowerMgr.h"
#include "BinaryCodec.h"
#include "BinderAuth.h"
#include <stdexcept>
namespace tcu::power {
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
void Write(Writer&, const PowerSnapshot&);
PowerSnapshot ReadPowerSnapshot(Reader&);
void Write(Writer&, const ContextResult&);
ContextResult ReadContextResult(Reader&);
void Write(Writer&, const HoldView&);
HoldView ReadHoldView(Reader&);
void Write(Writer&, const HoldsResult&);
HoldsResult ReadHoldsResult(Reader&);
void Write(Writer&, const HoldRequest&);
HoldRequest ReadHoldRequest(Reader&);
void Write(Writer&, const HoldResult&);
HoldResult ReadHoldResult(Reader&);
void Write(Writer&, const InputUpdate&);
InputUpdate ReadInputUpdate(Reader&);
void Write(Writer&, const GateUpdate&);
GateUpdate ReadGateUpdate(Reader&);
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
void Write(Writer& out, const PowerSnapshot& value) {
    out.Text(value.boot_id, 64);
    out.Text(value.clock_id, 64);
    out.Text(value.generation, 64);
    out.U64(value.revision);
    out.I64(value.evaluated_at);
    out.Text(value.input_generation, 64);
    out.U64(value.input_revision);
    out.Bool(value.input_connected);
    if (static_cast<unsigned>(value.supply) >= 3)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.supply));
    if (static_cast<unsigned>(value.last_known_supply) >= 3)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.last_known_supply));
    if (static_cast<unsigned>(value.ignition) >= 5)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.ignition));
    if (static_cast<unsigned>(value.value_status) >= 3)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.value_status));
    if (static_cast<unsigned>(value.last_input_status) >= 3)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.last_input_status));
    out.U64(value.ignition_revision);
    out.Bool(value.last_valid_received_at.has_value());
    if (value.last_valid_received_at) {
        out.I64(*value.last_valid_received_at);
    }
    out.Bool(value.receive_age_ms.has_value());
    if (value.receive_age_ms) {
        out.U64(*value.receive_age_ms);
    }
    out.Text(value.epoch_id, 64);
    out.Bool(value.epoch_started_at.has_value());
    if (value.epoch_started_at) {
        out.I64(*value.epoch_started_at);
    }
    out.Bool(value.epoch_ends_at.has_value());
    if (value.epoch_ends_at) {
        out.I64(*value.epoch_ends_at);
    }
    out.Bool(value.epoch_open);
    out.Text(value.gate_generation, 64);
    out.U64(value.gate_revision);
    if (static_cast<unsigned>(value.gate) >= 3)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.gate));
    out.Bool(value.gate_connected);
    out.U32(value.effective_holds);
    out.Bool(value.idle_eligible);
    out.Count(value.blockers.size(), 8);
    for (const auto& item2 : value.blockers) {
        out.Text(item2, 64);
    }
    out.Bool(value.reevaluate_at.has_value());
    if (value.reevaluate_at) {
        out.I64(*value.reevaluate_at);
    }
    out.U64(value.obsolete_inputs);
    out.U64(value.rejected_calls);
    out.Bool(value.counters_saturated);
}
PowerSnapshot ReadPowerSnapshot(Reader& in) {
    PowerSnapshot value;
    value.boot_id = in.Text(64);
    value.clock_id = in.Text(64);
    value.generation = in.Text(64);
    value.revision = in.U64();
    value.evaluated_at = in.I64();
    value.input_generation = in.Text(64);
    value.input_revision = in.U64();
    value.input_connected = in.Bool();
    const auto enum3 = in.U8();
    if (enum3 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.supply = static_cast<Supply>(enum3);
    const auto enum4 = in.U8();
    if (enum4 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.last_known_supply = static_cast<Supply>(enum4);
    const auto enum5 = in.U8();
    if (enum5 >= 5)
        throw std::invalid_argument("Unknown enum");
    value.ignition = static_cast<Ignition>(enum5);
    const auto enum6 = in.U8();
    if (enum6 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.value_status = static_cast<ValueStatus>(enum6);
    const auto enum7 = in.U8();
    if (enum7 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.last_input_status = static_cast<InputStatus>(enum7);
    value.ignition_revision = in.U64();
    if (in.Bool()) {
        std::int64_t optional8{};
        optional8 = in.I64();
        value.last_valid_received_at = std::move(optional8);
    }
    if (in.Bool()) {
        std::uint64_t optional9{};
        optional9 = in.U64();
        value.receive_age_ms = std::move(optional9);
    }
    value.epoch_id = in.Text(64);
    if (in.Bool()) {
        std::int64_t optional10{};
        optional10 = in.I64();
        value.epoch_started_at = std::move(optional10);
    }
    if (in.Bool()) {
        std::int64_t optional11{};
        optional11 = in.I64();
        value.epoch_ends_at = std::move(optional11);
    }
    value.epoch_open = in.Bool();
    value.gate_generation = in.Text(64);
    value.gate_revision = in.U64();
    const auto enum12 = in.U8();
    if (enum12 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.gate = static_cast<Gate>(enum12);
    value.gate_connected = in.Bool();
    value.effective_holds = in.U32();
    value.idle_eligible = in.Bool();
    const auto count13 = in.Count(8);
    for (std::size_t index = 0; index < count13; ++index) {
        std::string item13{};
        item13 = in.Text(64);
        value.blockers.push_back(std::move(item13));
    }
    if (in.Bool()) {
        std::int64_t optional14{};
        optional14 = in.I64();
        value.reevaluate_at = std::move(optional14);
    }
    value.obsolete_inputs = in.U64();
    value.rejected_calls = in.U64();
    value.counters_saturated = in.Bool();
    return value;
}
void Write(Writer& out, const ContextResult& value) {
    Write(out, value.status);
    Write(out, value.snapshot);
}
ContextResult ReadContextResult(Reader& in) {
    ContextResult value;
    value.status = ReadStatus(in);
    value.snapshot = ReadPowerSnapshot(in);
    return value;
}
void Write(Writer& out, const HoldView& value) {
    out.Text(value.hold_id, 64);
    out.Text(value.owner_instance, 64);
    out.Text(value.work_key, 64);
    out.Text(value.epoch_id, 64);
    out.I64(value.expires_at);
    out.U32(value.remaining_ms);
    out.Bool(value.effective);
}
HoldView ReadHoldView(Reader& in) {
    HoldView value;
    value.hold_id = in.Text(64);
    value.owner_instance = in.Text(64);
    value.work_key = in.Text(64);
    value.epoch_id = in.Text(64);
    value.expires_at = in.I64();
    value.remaining_ms = in.U32();
    value.effective = in.Bool();
    return value;
}
void Write(Writer& out, const HoldsResult& value) {
    Write(out, value.status);
    out.Count(value.holds.size(), 32);
    for (const auto& item15 : value.holds) {
        Write(out, item15);
    }
}
HoldsResult ReadHoldsResult(Reader& in) {
    HoldsResult value;
    value.status = ReadStatus(in);
    const auto count16 = in.Count(32);
    for (std::size_t index = 0; index < count16; ++index) {
        HoldView item16{};
        item16 = ReadHoldView(in);
        value.holds.push_back(std::move(item16));
    }
    return value;
}
void Write(Writer& out, const HoldRequest& value) {
    Write(out, value.ctx);
    out.Text(value.operation_id, 64);
    out.Text(value.power_generation, 64);
    out.Text(value.boot_id, 64);
    out.Text(value.clock_id, 64);
    out.Text(value.epoch_id, 64);
    out.Text(value.work_key, 64);
    out.Text(value.token, 128);
    out.U32(value.ttl_ms);
    out.I64(value.not_after);
}
HoldRequest ReadHoldRequest(Reader& in) {
    HoldRequest value;
    value.ctx = ReadCallContext(in);
    value.operation_id = in.Text(64);
    value.power_generation = in.Text(64);
    value.boot_id = in.Text(64);
    value.clock_id = in.Text(64);
    value.epoch_id = in.Text(64);
    value.work_key = in.Text(64);
    value.token = in.Text(128);
    value.ttl_ms = in.U32();
    value.not_after = in.I64();
    return value;
}
void Write(Writer& out, const HoldResult& value) {
    Write(out, value.status);
    out.Bool(value.replayed);
    out.Bool(value.token_effective);
    out.Text(value.token, 128);
    out.Text(value.hold_id, 64);
    out.Text(value.epoch_id, 64);
    out.Bool(value.granted_until.has_value());
    if (value.granted_until) {
        out.I64(*value.granted_until);
    }
    out.Text(value.power_generation, 64);
    out.U64(value.revision);
}
HoldResult ReadHoldResult(Reader& in) {
    HoldResult value;
    value.status = ReadStatus(in);
    value.replayed = in.Bool();
    value.token_effective = in.Bool();
    value.token = in.Text(128);
    value.hold_id = in.Text(64);
    value.epoch_id = in.Text(64);
    if (in.Bool()) {
        std::int64_t optional17{};
        optional17 = in.I64();
        value.granted_until = std::move(optional17);
    }
    value.power_generation = in.Text(64);
    value.revision = in.U64();
    return value;
}
void Write(Writer& out, const InputUpdate& value) {
    Write(out, value.ctx);
    out.Text(value.power_generation, 64);
    out.Text(value.expected_input_generation, 64);
    out.Text(value.generation, 64);
    out.U64(value.revision);
    out.Text(value.boot_id, 64);
    out.Text(value.clock_id, 64);
    out.Bool(value.connected);
    out.Bool(value.source_present);
    if (static_cast<unsigned>(value.source) >= 3)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.source));
    out.Bool(value.ignition_present);
    out.Bool(value.ignition_valid);
    if (static_cast<unsigned>(value.ignition) >= 5)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.ignition));
    out.Bool(value.received_at.has_value());
    if (value.received_at) {
        out.I64(*value.received_at);
    }
}
InputUpdate ReadInputUpdate(Reader& in) {
    InputUpdate value;
    value.ctx = ReadCallContext(in);
    value.power_generation = in.Text(64);
    value.expected_input_generation = in.Text(64);
    value.generation = in.Text(64);
    value.revision = in.U64();
    value.boot_id = in.Text(64);
    value.clock_id = in.Text(64);
    value.connected = in.Bool();
    value.source_present = in.Bool();
    const auto enum18 = in.U8();
    if (enum18 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.source = static_cast<Supply>(enum18);
    value.ignition_present = in.Bool();
    value.ignition_valid = in.Bool();
    const auto enum19 = in.U8();
    if (enum19 >= 5)
        throw std::invalid_argument("Unknown enum");
    value.ignition = static_cast<Ignition>(enum19);
    if (in.Bool()) {
        std::int64_t optional20{};
        optional20 = in.I64();
        value.received_at = std::move(optional20);
    }
    return value;
}
void Write(Writer& out, const GateUpdate& value) {
    Write(out, value.ctx);
    out.Text(value.power_generation, 64);
    out.Text(value.expected_gate_generation, 64);
    out.Text(value.generation, 64);
    out.U64(value.revision);
    out.Text(value.boot_id, 64);
    out.Text(value.clock_id, 64);
    if (static_cast<unsigned>(value.gate) >= 3)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.gate));
}
GateUpdate ReadGateUpdate(Reader& in) {
    GateUpdate value;
    value.ctx = ReadCallContext(in);
    value.power_generation = in.Text(64);
    value.expected_gate_generation = in.Text(64);
    value.generation = in.Text(64);
    value.revision = in.U64();
    value.boot_id = in.Text(64);
    value.clock_id = in.Text(64);
    const auto enum21 = in.U8();
    if (enum21 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.gate = static_cast<Gate>(enum21);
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
    value.snapshot = ReadPowerSnapshot(in);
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
    value.snapshot = ReadPowerSnapshot(in);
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
ipc::Bytes EncodeSnapshot(const PowerSnapshot& value) {
    Writer out;
    Write(out, value);
    return std::move(out.bytes);
}
PowerSnapshot DecodeSnapshot(const ipc::Bytes& bytes) {
    Reader in(bytes);
    auto value = ReadPowerSnapshot(in);
    in.Finish();
    return value;
}
IPowerMgr::~IPowerMgr() = default;
ContextResult PowerMgrProxy::GetPowerContext(const ReadRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              PowerMgrApi::id,
                                              PowerMgrApi::name,
                                              1,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(1, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadContextResult(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
HoldsResult PowerMgrProxy::ListHolds(const ReadRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              PowerMgrApi::id,
                                              PowerMgrApi::name,
                                              2,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(2, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadHoldsResult(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
HoldResult PowerMgrProxy::AcquireHold(const HoldRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              PowerMgrApi::id,
                                              PowerMgrApi::name,
                                              3,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(3, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadHoldResult(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
HoldResult PowerMgrProxy::RenewHold(const HoldRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              PowerMgrApi::id,
                                              PowerMgrApi::name,
                                              4,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(4, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadHoldResult(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
HoldResult PowerMgrProxy::ReleaseHold(const HoldRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              PowerMgrApi::id,
                                              PowerMgrApi::name,
                                              5,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(5, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadHoldResult(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Observation PowerMgrProxy::ObservePowerContext(const ObserveRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              PowerMgrApi::id,
                                              PowerMgrApi::name,
                                              6,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(6, call.wire, support::Remaining(request.ctx.call_deadline));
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
Ack PowerMgrProxy::ActivateObservation(const ObservationControl& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              PowerMgrApi::id,
                                              PowerMgrApi::name,
                                              7,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(7, call.wire, support::Remaining(request.ctx.call_deadline));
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
Ack PowerMgrProxy::Unobserve(const ObservationControl& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              PowerMgrApi::id,
                                              PowerMgrApi::name,
                                              8,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(8, call.wire, support::Remaining(request.ctx.call_deadline));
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
ObservationHealth PowerMgrProxy::CheckObservation(const ObservationControl& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              PowerMgrApi::id,
                                              PowerMgrApi::name,
                                              9,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(9, call.wire, support::Remaining(request.ctx.call_deadline));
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
ipc::rpc::Reply PowerMgrStub::onTransact(ipc::OperationId operation, const ipc::Bytes& wire) {
    try {
        if (wire.size() > 4096)
            return {ipc::Status::InvalidRequest, {}};
        const auto call = security::DecodeRequest(context(), PowerMgrApi::name, operation, wire);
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
            Write(out, service_->GetPowerContext(request));
            break;
        }
        case 2: {
            const auto request = ReadReadRequest(in);
            in.Finish();
            Write(out, service_->ListHolds(request));
            break;
        }
        case 3: {
            const auto request = ReadHoldRequest(in);
            in.Finish();
            Write(out, service_->AcquireHold(request));
            break;
        }
        case 4: {
            const auto request = ReadHoldRequest(in);
            in.Finish();
            Write(out, service_->RenewHold(request));
            break;
        }
        case 5: {
            const auto request = ReadHoldRequest(in);
            in.Finish();
            Write(out, service_->ReleaseHold(request));
            break;
        }
        case 6: {
            const auto request = ReadObserveRequest(in);
            in.Finish();
            Write(out, service_->ObservePowerContext(request));
            break;
        }
        case 7: {
            const auto request = ReadObservationControl(in);
            in.Finish();
            Write(out, service_->ActivateObservation(request));
            break;
        }
        case 8: {
            const auto request = ReadObservationControl(in);
            in.Finish();
            Write(out, service_->Unobserve(request));
            break;
        }
        case 9: {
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
IPowerFixture::~IPowerFixture() = default;
Ack PowerFixtureProxy::ResyncInput(const InputUpdate& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              PowerFixtureApi::id,
                                              PowerFixtureApi::name,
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
Ack PowerFixtureProxy::PushInput(const InputUpdate& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              PowerFixtureApi::id,
                                              PowerFixtureApi::name,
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
Ack PowerFixtureProxy::InputDisconnected(const ReadRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              PowerFixtureApi::id,
                                              PowerFixtureApi::name,
                                              3,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(3, call.wire, support::Remaining(request.ctx.call_deadline));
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
Ack PowerFixtureProxy::ResyncGate(const GateUpdate& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              PowerFixtureApi::id,
                                              PowerFixtureApi::name,
                                              4,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(4, call.wire, support::Remaining(request.ctx.call_deadline));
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
Ack PowerFixtureProxy::PushGate(const GateUpdate& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              PowerFixtureApi::id,
                                              PowerFixtureApi::name,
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
Ack PowerFixtureProxy::GateDisconnected(const ReadRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              PowerFixtureApi::id,
                                              PowerFixtureApi::name,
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
ipc::rpc::Reply PowerFixtureStub::onTransact(ipc::OperationId operation, const ipc::Bytes& wire) {
    try {
        if (wire.size() > 4096)
            return {ipc::Status::InvalidRequest, {}};
        const auto call =
            security::DecodeRequest(context(), PowerFixtureApi::name, operation, wire);
        security::CallingPeerScope scope(call.caller);
        Reader in(call.payload);
        if (in.U16() != 1)
            throw std::invalid_argument("Unsupported payload schema");
        Writer out;
        out.U16(1);
        switch (operation) {
        case 1: {
            const auto request = ReadInputUpdate(in);
            in.Finish();
            Write(out, service_->ResyncInput(request));
            break;
        }
        case 2: {
            const auto request = ReadInputUpdate(in);
            in.Finish();
            Write(out, service_->PushInput(request));
            break;
        }
        case 3: {
            const auto request = ReadReadRequest(in);
            in.Finish();
            Write(out, service_->InputDisconnected(request));
            break;
        }
        case 4: {
            const auto request = ReadGateUpdate(in);
            in.Finish();
            Write(out, service_->ResyncGate(request));
            break;
        }
        case 5: {
            const auto request = ReadGateUpdate(in);
            in.Finish();
            Write(out, service_->PushGate(request));
            break;
        }
        case 6: {
            const auto request = ReadReadRequest(in);
            in.Finish();
            Write(out, service_->GateDisconnected(request));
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
IPowerListener::~IPowerListener() = default;
Ack PowerListenerProxy::OnChanged(const Change& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              PowerListenerApi::id,
                                              PowerListenerApi::name,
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
ipc::rpc::Reply PowerListenerStub::onTransact(ipc::OperationId operation, const ipc::Bytes& wire) {
    try {
        if (wire.size() > 16384)
            return {ipc::Status::InvalidRequest, {}};
        const auto call =
            security::DecodeRequest(context(), PowerListenerApi::name, operation, wire);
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
} // namespace tcu::power
