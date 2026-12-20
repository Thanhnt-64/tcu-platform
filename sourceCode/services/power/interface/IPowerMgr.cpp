#include "IPowerMgr.h"
#include "services/Deadline.h"
#include "services/Fields.h"
#include <stdexcept>
namespace tcu::power {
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
void Write(ipc::Bytes&, const PowerSnapshot&);
PowerSnapshot ReadPowerSnapshot(fields::View&);
void Write(ipc::Bytes&, const ContextResult&);
ContextResult ReadContextResult(fields::View&);
void Write(ipc::Bytes&, const HoldView&);
HoldView ReadHoldView(fields::View&);
void Write(ipc::Bytes&, const HoldsResult&);
HoldsResult ReadHoldsResult(fields::View&);
void Write(ipc::Bytes&, const HoldRequest&);
HoldRequest ReadHoldRequest(fields::View&);
void Write(ipc::Bytes&, const HoldResult&);
HoldResult ReadHoldResult(fields::View&);
void Write(ipc::Bytes&, const InputUpdate&);
InputUpdate ReadInputUpdate(fields::View&);
void Write(ipc::Bytes&, const GateUpdate&);
GateUpdate ReadGateUpdate(fields::View&);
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
void Write(ipc::Bytes& out, const PowerSnapshot& value) {
    fields::Text(out, value.boot_id, 64);
    fields::Text(out, value.clock_id, 64);
    fields::Text(out, value.generation, 64);
    fields::U64(out, value.revision);
    fields::I64(out, value.evaluated_at);
    fields::Text(out, value.input_generation, 64);
    fields::U64(out, value.input_revision);
    fields::Bool(out, value.input_connected);
    if (static_cast<unsigned>(value.supply) >= 3)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.supply));
    if (static_cast<unsigned>(value.last_known_supply) >= 3)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.last_known_supply));
    if (static_cast<unsigned>(value.ignition) >= 5)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.ignition));
    if (static_cast<unsigned>(value.value_status) >= 3)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.value_status));
    if (static_cast<unsigned>(value.last_input_status) >= 3)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.last_input_status));
    fields::U64(out, value.ignition_revision);
    fields::Bool(out, value.last_valid_received_at.has_value());
    if (value.last_valid_received_at) {
        fields::I64(out, *value.last_valid_received_at);
    }
    fields::Bool(out, value.receive_age_ms.has_value());
    if (value.receive_age_ms) {
        fields::U64(out, *value.receive_age_ms);
    }
    fields::Text(out, value.epoch_id, 64);
    fields::Bool(out, value.epoch_started_at.has_value());
    if (value.epoch_started_at) {
        fields::I64(out, *value.epoch_started_at);
    }
    fields::Bool(out, value.epoch_ends_at.has_value());
    if (value.epoch_ends_at) {
        fields::I64(out, *value.epoch_ends_at);
    }
    fields::Bool(out, value.epoch_open);
    fields::Text(out, value.gate_generation, 64);
    fields::U64(out, value.gate_revision);
    if (static_cast<unsigned>(value.gate) >= 3)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.gate));
    fields::Bool(out, value.gate_connected);
    fields::U32(out, value.effective_holds);
    fields::Bool(out, value.idle_eligible);
    fields::Count(out, value.blockers.size(), 8);
    for (const auto& item2 : value.blockers) {
        fields::Text(out, item2, 64);
    }
    fields::Bool(out, value.reevaluate_at.has_value());
    if (value.reevaluate_at) {
        fields::I64(out, *value.reevaluate_at);
    }
    fields::U64(out, value.obsolete_inputs);
    fields::U64(out, value.rejected_calls);
    fields::Bool(out, value.counters_saturated);
}
PowerSnapshot ReadPowerSnapshot(fields::View& in) {
    PowerSnapshot value;
    value.boot_id = fields::Text(in, 64);
    value.clock_id = fields::Text(in, 64);
    value.generation = fields::Text(in, 64);
    value.revision = fields::U64(in);
    value.evaluated_at = fields::I64(in);
    value.input_generation = fields::Text(in, 64);
    value.input_revision = fields::U64(in);
    value.input_connected = fields::Bool(in);
    const auto enum3 = fields::U8(in);
    if (enum3 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.supply = static_cast<Supply>(enum3);
    const auto enum4 = fields::U8(in);
    if (enum4 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.last_known_supply = static_cast<Supply>(enum4);
    const auto enum5 = fields::U8(in);
    if (enum5 >= 5)
        throw std::invalid_argument("Unknown enum");
    value.ignition = static_cast<Ignition>(enum5);
    const auto enum6 = fields::U8(in);
    if (enum6 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.value_status = static_cast<ValueStatus>(enum6);
    const auto enum7 = fields::U8(in);
    if (enum7 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.last_input_status = static_cast<InputStatus>(enum7);
    value.ignition_revision = fields::U64(in);
    if (fields::Bool(in)) {
        std::int64_t optional8{};
        optional8 = fields::I64(in);
        value.last_valid_received_at = std::move(optional8);
    }
    if (fields::Bool(in)) {
        std::uint64_t optional9{};
        optional9 = fields::U64(in);
        value.receive_age_ms = std::move(optional9);
    }
    value.epoch_id = fields::Text(in, 64);
    if (fields::Bool(in)) {
        std::int64_t optional10{};
        optional10 = fields::I64(in);
        value.epoch_started_at = std::move(optional10);
    }
    if (fields::Bool(in)) {
        std::int64_t optional11{};
        optional11 = fields::I64(in);
        value.epoch_ends_at = std::move(optional11);
    }
    value.epoch_open = fields::Bool(in);
    value.gate_generation = fields::Text(in, 64);
    value.gate_revision = fields::U64(in);
    const auto enum12 = fields::U8(in);
    if (enum12 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.gate = static_cast<Gate>(enum12);
    value.gate_connected = fields::Bool(in);
    value.effective_holds = fields::U32(in);
    value.idle_eligible = fields::Bool(in);
    const auto count13 = fields::Count(in, 8);
    for (std::size_t index = 0; index < count13; ++index) {
        std::string item13{};
        item13 = fields::Text(in, 64);
        value.blockers.push_back(std::move(item13));
    }
    if (fields::Bool(in)) {
        std::int64_t optional14{};
        optional14 = fields::I64(in);
        value.reevaluate_at = std::move(optional14);
    }
    value.obsolete_inputs = fields::U64(in);
    value.rejected_calls = fields::U64(in);
    value.counters_saturated = fields::Bool(in);
    return value;
}
void Write(ipc::Bytes& out, const ContextResult& value) {
    Write(out, value.status);
    Write(out, value.snapshot);
}
ContextResult ReadContextResult(fields::View& in) {
    ContextResult value;
    value.status = ReadStatus(in);
    value.snapshot = ReadPowerSnapshot(in);
    return value;
}
void Write(ipc::Bytes& out, const HoldView& value) {
    fields::Text(out, value.hold_id, 64);
    fields::Text(out, value.owner_instance, 64);
    fields::Text(out, value.work_key, 64);
    fields::Text(out, value.epoch_id, 64);
    fields::I64(out, value.expires_at);
    fields::U32(out, value.remaining_ms);
    fields::Bool(out, value.effective);
}
HoldView ReadHoldView(fields::View& in) {
    HoldView value;
    value.hold_id = fields::Text(in, 64);
    value.owner_instance = fields::Text(in, 64);
    value.work_key = fields::Text(in, 64);
    value.epoch_id = fields::Text(in, 64);
    value.expires_at = fields::I64(in);
    value.remaining_ms = fields::U32(in);
    value.effective = fields::Bool(in);
    return value;
}
void Write(ipc::Bytes& out, const HoldsResult& value) {
    Write(out, value.status);
    fields::Count(out, value.holds.size(), 32);
    for (const auto& item15 : value.holds) {
        Write(out, item15);
    }
}
HoldsResult ReadHoldsResult(fields::View& in) {
    HoldsResult value;
    value.status = ReadStatus(in);
    const auto count16 = fields::Count(in, 32);
    for (std::size_t index = 0; index < count16; ++index) {
        HoldView item16{};
        item16 = ReadHoldView(in);
        value.holds.push_back(std::move(item16));
    }
    return value;
}
void Write(ipc::Bytes& out, const HoldRequest& value) {
    Write(out, value.ctx);
    fields::Text(out, value.operation_id, 64);
    fields::Text(out, value.power_generation, 64);
    fields::Text(out, value.boot_id, 64);
    fields::Text(out, value.clock_id, 64);
    fields::Text(out, value.epoch_id, 64);
    fields::Text(out, value.work_key, 64);
    fields::Text(out, value.token, 128);
    fields::U32(out, value.ttl_ms);
    fields::I64(out, value.not_after);
}
HoldRequest ReadHoldRequest(fields::View& in) {
    HoldRequest value;
    value.ctx = ReadCallContext(in);
    value.operation_id = fields::Text(in, 64);
    value.power_generation = fields::Text(in, 64);
    value.boot_id = fields::Text(in, 64);
    value.clock_id = fields::Text(in, 64);
    value.epoch_id = fields::Text(in, 64);
    value.work_key = fields::Text(in, 64);
    value.token = fields::Text(in, 128);
    value.ttl_ms = fields::U32(in);
    value.not_after = fields::I64(in);
    return value;
}
void Write(ipc::Bytes& out, const HoldResult& value) {
    Write(out, value.status);
    fields::Bool(out, value.replayed);
    fields::Bool(out, value.token_effective);
    fields::Text(out, value.token, 128);
    fields::Text(out, value.hold_id, 64);
    fields::Text(out, value.epoch_id, 64);
    fields::Bool(out, value.granted_until.has_value());
    if (value.granted_until) {
        fields::I64(out, *value.granted_until);
    }
    fields::Text(out, value.power_generation, 64);
    fields::U64(out, value.revision);
}
HoldResult ReadHoldResult(fields::View& in) {
    HoldResult value;
    value.status = ReadStatus(in);
    value.replayed = fields::Bool(in);
    value.token_effective = fields::Bool(in);
    value.token = fields::Text(in, 128);
    value.hold_id = fields::Text(in, 64);
    value.epoch_id = fields::Text(in, 64);
    if (fields::Bool(in)) {
        std::int64_t optional17{};
        optional17 = fields::I64(in);
        value.granted_until = std::move(optional17);
    }
    value.power_generation = fields::Text(in, 64);
    value.revision = fields::U64(in);
    return value;
}
void Write(ipc::Bytes& out, const InputUpdate& value) {
    Write(out, value.ctx);
    fields::Text(out, value.power_generation, 64);
    fields::Text(out, value.expected_input_generation, 64);
    fields::Text(out, value.generation, 64);
    fields::U64(out, value.revision);
    fields::Text(out, value.boot_id, 64);
    fields::Text(out, value.clock_id, 64);
    fields::Bool(out, value.connected);
    fields::Bool(out, value.source_present);
    if (static_cast<unsigned>(value.source) >= 3)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.source));
    fields::Bool(out, value.ignition_present);
    fields::Bool(out, value.ignition_valid);
    if (static_cast<unsigned>(value.ignition) >= 5)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.ignition));
    fields::Bool(out, value.received_at.has_value());
    if (value.received_at) {
        fields::I64(out, *value.received_at);
    }
}
InputUpdate ReadInputUpdate(fields::View& in) {
    InputUpdate value;
    value.ctx = ReadCallContext(in);
    value.power_generation = fields::Text(in, 64);
    value.expected_input_generation = fields::Text(in, 64);
    value.generation = fields::Text(in, 64);
    value.revision = fields::U64(in);
    value.boot_id = fields::Text(in, 64);
    value.clock_id = fields::Text(in, 64);
    value.connected = fields::Bool(in);
    value.source_present = fields::Bool(in);
    const auto enum18 = fields::U8(in);
    if (enum18 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.source = static_cast<Supply>(enum18);
    value.ignition_present = fields::Bool(in);
    value.ignition_valid = fields::Bool(in);
    const auto enum19 = fields::U8(in);
    if (enum19 >= 5)
        throw std::invalid_argument("Unknown enum");
    value.ignition = static_cast<Ignition>(enum19);
    if (fields::Bool(in)) {
        std::int64_t optional20{};
        optional20 = fields::I64(in);
        value.received_at = std::move(optional20);
    }
    return value;
}
void Write(ipc::Bytes& out, const GateUpdate& value) {
    Write(out, value.ctx);
    fields::Text(out, value.power_generation, 64);
    fields::Text(out, value.expected_gate_generation, 64);
    fields::Text(out, value.generation, 64);
    fields::U64(out, value.revision);
    fields::Text(out, value.boot_id, 64);
    fields::Text(out, value.clock_id, 64);
    if (static_cast<unsigned>(value.gate) >= 3)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.gate));
}
GateUpdate ReadGateUpdate(fields::View& in) {
    GateUpdate value;
    value.ctx = ReadCallContext(in);
    value.power_generation = fields::Text(in, 64);
    value.expected_gate_generation = fields::Text(in, 64);
    value.generation = fields::Text(in, 64);
    value.revision = fields::U64(in);
    value.boot_id = fields::Text(in, 64);
    value.clock_id = fields::Text(in, 64);
    const auto enum21 = fields::U8(in);
    if (enum21 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.gate = static_cast<Gate>(enum21);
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
    value.snapshot = ReadPowerSnapshot(in);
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
    value.snapshot = ReadPowerSnapshot(in);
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
ipc::Bytes EncodeSnapshot(const PowerSnapshot& value) {
    ipc::Bytes out;
    Write(out, value);
    return out;
}
PowerSnapshot DecodeSnapshot(const ipc::Bytes& bytes) {
    auto in = fields::Read(bytes);
    auto value = ReadPowerSnapshot(in);
    fields::Finish(in);
    return value;
}
IPowerMgr::~IPowerMgr() = default;
ContextResult PowerMgrProxy::GetPowerContext(const ReadRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(1, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadContextResult(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
HoldsResult PowerMgrProxy::ListHolds(const ReadRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(2, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadHoldsResult(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
HoldResult PowerMgrProxy::AcquireHold(const HoldRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(3, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadHoldResult(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
HoldResult PowerMgrProxy::RenewHold(const HoldRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(4, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadHoldResult(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
HoldResult PowerMgrProxy::ReleaseHold(const HoldRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(5, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadHoldResult(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Observation PowerMgrProxy::ObservePowerContext(const ObserveRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(6, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadObservation(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Ack PowerMgrProxy::ActivateObservation(const ObservationControl& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(7, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadAck(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Ack PowerMgrProxy::Unobserve(const ObservationControl& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(8, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadAck(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
ObservationHealth PowerMgrProxy::CheckObservation(const ObservationControl& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(9, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadObservationHealth(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
ipc::rpc::Reply PowerMgrStub::onTransact(ipc::OperationId operation, const ipc::Bytes& wire) {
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
        Write(out, service_->GetPowerContext(request));
        break;
    }
    case 2: {
        const auto request = ReadReadRequest(in);
        fields::Finish(in);
        Write(out, service_->ListHolds(request));
        break;
    }
    case 3: {
        const auto request = ReadHoldRequest(in);
        fields::Finish(in);
        Write(out, service_->AcquireHold(request));
        break;
    }
    case 4: {
        const auto request = ReadHoldRequest(in);
        fields::Finish(in);
        Write(out, service_->RenewHold(request));
        break;
    }
    case 5: {
        const auto request = ReadHoldRequest(in);
        fields::Finish(in);
        Write(out, service_->ReleaseHold(request));
        break;
    }
    case 6: {
        const auto request = ReadObserveRequest(in);
        fields::Finish(in);
        Write(out, service_->ObservePowerContext(request));
        break;
    }
    case 7: {
        const auto request = ReadObservationControl(in);
        fields::Finish(in);
        Write(out, service_->ActivateObservation(request));
        break;
    }
    case 8: {
        const auto request = ReadObservationControl(in);
        fields::Finish(in);
        Write(out, service_->Unobserve(request));
        break;
    }
    case 9: {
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
IPowerFixture::~IPowerFixture() = default;
Ack PowerFixtureProxy::ResyncInput(const InputUpdate& request) {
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
Ack PowerFixtureProxy::PushInput(const InputUpdate& request) {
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
Ack PowerFixtureProxy::InputDisconnected(const ReadRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(3, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadAck(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Ack PowerFixtureProxy::ResyncGate(const GateUpdate& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(4, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadAck(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Ack PowerFixtureProxy::PushGate(const GateUpdate& request) {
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
Ack PowerFixtureProxy::GateDisconnected(const ReadRequest& request) {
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
ipc::rpc::Reply PowerFixtureStub::onTransact(ipc::OperationId operation, const ipc::Bytes& wire) {
    if (wire.size() > 4096)
        return {ipc::Status::InvalidRequest, {}};
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    ipc::Bytes out;
    fields::U16(out, 2);
    switch (operation) {
    case 1: {
        const auto request = ReadInputUpdate(in);
        fields::Finish(in);
        Write(out, service_->ResyncInput(request));
        break;
    }
    case 2: {
        const auto request = ReadInputUpdate(in);
        fields::Finish(in);
        Write(out, service_->PushInput(request));
        break;
    }
    case 3: {
        const auto request = ReadReadRequest(in);
        fields::Finish(in);
        Write(out, service_->InputDisconnected(request));
        break;
    }
    case 4: {
        const auto request = ReadGateUpdate(in);
        fields::Finish(in);
        Write(out, service_->ResyncGate(request));
        break;
    }
    case 5: {
        const auto request = ReadGateUpdate(in);
        fields::Finish(in);
        Write(out, service_->PushGate(request));
        break;
    }
    case 6: {
        const auto request = ReadReadRequest(in);
        fields::Finish(in);
        Write(out, service_->GateDisconnected(request));
        break;
    }
    default:
        return {ipc::Status::NotFound, {}};
    }
    return {ipc::Status::Ok, std::move(out)};
}
IPowerListener::~IPowerListener() = default;
Ack PowerListenerProxy::OnChanged(const Change& request) {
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
ipc::rpc::Reply PowerListenerStub::onTransact(ipc::OperationId operation, const ipc::Bytes& wire) {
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
} // namespace tcu::power
