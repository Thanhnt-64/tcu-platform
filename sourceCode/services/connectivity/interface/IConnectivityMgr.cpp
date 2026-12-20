#include "IConnectivityMgr.h"
#include "services/Deadline.h"
#include "services/Fields.h"
#include <stdexcept>
namespace tcu::connectivity {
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
void Write(ipc::Bytes&, const PathStatus&);
PathStatus ReadPathStatus(fields::View&);
void Write(ipc::Bytes&, const NetworkSnapshot&);
NetworkSnapshot ReadNetworkSnapshot(fields::View&);
void Write(ipc::Bytes&, const StatusResult&);
StatusResult ReadStatusResult(fields::View&);
void Write(ipc::Bytes&, const PreferenceRequest&);
PreferenceRequest ReadPreferenceRequest(fields::View&);
void Write(ipc::Bytes&, const OverrideRequest&);
OverrideRequest ReadOverrideRequest(fields::View&);
void Write(ipc::Bytes&, const OverrideResult&);
OverrideResult ReadOverrideResult(fields::View&);
void Write(ipc::Bytes&, const OverrideQuery&);
OverrideQuery ReadOverrideQuery(fields::View&);
void Write(ipc::Bytes&, const GateUpdate&);
GateUpdate ReadGateUpdate(fields::View&);
void Write(ipc::Bytes&, const FixturePath&);
FixturePath ReadFixturePath(fields::View&);
void Write(ipc::Bytes&, const FixtureRound&);
FixtureRound ReadFixtureRound(fields::View&);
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
void Write(ipc::Bytes& out, const PathStatus& value) {
    if (static_cast<unsigned>(value.path) >= 4)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.path));
    fields::U64(out, value.candidate_revision);
    fields::Bool(out, value.link_up);
    fields::Bool(out, value.address_ready);
    fields::Bool(out, value.route_ready);
    if (static_cast<unsigned>(value.health) >= 3)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.health));
    fields::U32(out, value.failure_streak);
    fields::Bool(out, value.stable_since.has_value());
    if (value.stable_since) {
        fields::I64(out, *value.stable_since);
    }
    fields::Bool(out, value.evidence_valid_until.has_value());
    if (value.evidence_valid_until) {
        fields::I64(out, *value.evidence_valid_until);
    }
    fields::U64(out, value.round_id);
    fields::Bool(out, value.scheduled_at.has_value());
    if (value.scheduled_at) {
        fields::I64(out, *value.scheduled_at);
    }
    fields::Bool(out, value.completed_at.has_value());
    if (value.completed_at) {
        fields::I64(out, *value.completed_at);
    }
    fields::Bool(out, value.target_a_success);
    fields::Bool(out, value.target_b_success);
    fields::U64(out, value.missing_rounds);
    fields::U64(out, value.late_rounds);
    fields::Text(out, value.reason, 64);
}
PathStatus ReadPathStatus(fields::View& in) {
    PathStatus value;
    const auto enum2 = fields::U8(in);
    if (enum2 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.path = static_cast<Path>(enum2);
    value.candidate_revision = fields::U64(in);
    value.link_up = fields::Bool(in);
    value.address_ready = fields::Bool(in);
    value.route_ready = fields::Bool(in);
    const auto enum3 = fields::U8(in);
    if (enum3 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.health = static_cast<Health>(enum3);
    value.failure_streak = fields::U32(in);
    if (fields::Bool(in)) {
        std::int64_t optional4{};
        optional4 = fields::I64(in);
        value.stable_since = std::move(optional4);
    }
    if (fields::Bool(in)) {
        std::int64_t optional5{};
        optional5 = fields::I64(in);
        value.evidence_valid_until = std::move(optional5);
    }
    value.round_id = fields::U64(in);
    if (fields::Bool(in)) {
        std::int64_t optional6{};
        optional6 = fields::I64(in);
        value.scheduled_at = std::move(optional6);
    }
    if (fields::Bool(in)) {
        std::int64_t optional7{};
        optional7 = fields::I64(in);
        value.completed_at = std::move(optional7);
    }
    value.target_a_success = fields::Bool(in);
    value.target_b_success = fields::Bool(in);
    value.missing_rounds = fields::U64(in);
    value.late_rounds = fields::U64(in);
    value.reason = fields::Text(in, 64);
    return value;
}
void Write(ipc::Bytes& out, const NetworkSnapshot& value) {
    fields::Text(out, value.boot_id, 64);
    fields::Text(out, value.clock_id, 64);
    fields::Text(out, value.generation, 64);
    fields::U64(out, value.revision);
    fields::I64(out, value.evaluated_at);
    fields::Text(out, value.profile_ref, 64);
    if (static_cast<unsigned>(value.preference) >= 2)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.preference));
    if (static_cast<unsigned>(value.selected) >= 4)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.selected));
    if (static_cast<unsigned>(value.verified_effective) >= 4)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.verified_effective));
    if (static_cast<unsigned>(value.simulated_effective) >= 4)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.simulated_effective));
    if (static_cast<unsigned>(value.last_known_effective) >= 4)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.last_known_effective));
    if (static_cast<unsigned>(value.route_state) >= 6)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.route_state));
    fields::Bool(out, value.network_available);
    fields::Bool(out, value.ready);
    fields::Bool(out, value.stopping);
    fields::Bool(out, value.linux_backend);
    fields::Text(out, value.reason, 64);
    fields::U64(out, value.network_generation);
    Write(out, value.wifi);
    Write(out, value.cellular);
    fields::Text(out, value.decision_id, 64);
    fields::Bool(out, value.decision_at.has_value());
    if (value.decision_at) {
        fields::I64(out, *value.decision_at);
    }
    fields::Bool(out, value.effect_not_before_at.has_value());
    if (value.effect_not_before_at) {
        fields::I64(out, *value.effect_not_before_at);
    }
    fields::Bool(out, value.effect_observed_at.has_value());
    if (value.effect_observed_at) {
        fields::I64(out, *value.effect_observed_at);
    }
    fields::Bool(out, value.verification_completed_at.has_value());
    if (value.verification_completed_at) {
        fields::I64(out, *value.verification_completed_at);
    }
    fields::Bool(out, value.published_at.has_value());
    if (value.published_at) {
        fields::I64(out, *value.published_at);
    }
    fields::Bool(out, value.timing_profile_missed);
    fields::Bool(out, value.parent_timing_proven);
    fields::Text(out, value.route_fingerprint, 64);
    fields::Text(out, value.interface_name, 64);
    fields::Text(out, value.source_address, 64);
    fields::Text(out, value.gate_generation, 64);
    fields::U64(out, value.gate_revision);
    if (static_cast<unsigned>(value.gate) >= 3)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.gate));
    fields::U64(out, value.override_revision);
    if (static_cast<unsigned>(value.override_target) >= 4)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.override_target));
    fields::Bool(out, value.override_expires_at.has_value());
    if (value.override_expires_at) {
        fields::I64(out, *value.override_expires_at);
    }
    fields::U64(out, value.rejected_calls);
    fields::U64(out, value.route_attempts);
    fields::Bool(out, value.counters_saturated);
}
NetworkSnapshot ReadNetworkSnapshot(fields::View& in) {
    NetworkSnapshot value;
    value.boot_id = fields::Text(in, 64);
    value.clock_id = fields::Text(in, 64);
    value.generation = fields::Text(in, 64);
    value.revision = fields::U64(in);
    value.evaluated_at = fields::I64(in);
    value.profile_ref = fields::Text(in, 64);
    const auto enum8 = fields::U8(in);
    if (enum8 >= 2)
        throw std::invalid_argument("Unknown enum");
    value.preference = static_cast<Preference>(enum8);
    const auto enum9 = fields::U8(in);
    if (enum9 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.selected = static_cast<Path>(enum9);
    const auto enum10 = fields::U8(in);
    if (enum10 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.verified_effective = static_cast<Path>(enum10);
    const auto enum11 = fields::U8(in);
    if (enum11 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.simulated_effective = static_cast<Path>(enum11);
    const auto enum12 = fields::U8(in);
    if (enum12 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.last_known_effective = static_cast<Path>(enum12);
    const auto enum13 = fields::U8(in);
    if (enum13 >= 6)
        throw std::invalid_argument("Unknown enum");
    value.route_state = static_cast<RouteState>(enum13);
    value.network_available = fields::Bool(in);
    value.ready = fields::Bool(in);
    value.stopping = fields::Bool(in);
    value.linux_backend = fields::Bool(in);
    value.reason = fields::Text(in, 64);
    value.network_generation = fields::U64(in);
    value.wifi = ReadPathStatus(in);
    value.cellular = ReadPathStatus(in);
    value.decision_id = fields::Text(in, 64);
    if (fields::Bool(in)) {
        std::int64_t optional14{};
        optional14 = fields::I64(in);
        value.decision_at = std::move(optional14);
    }
    if (fields::Bool(in)) {
        std::int64_t optional15{};
        optional15 = fields::I64(in);
        value.effect_not_before_at = std::move(optional15);
    }
    if (fields::Bool(in)) {
        std::int64_t optional16{};
        optional16 = fields::I64(in);
        value.effect_observed_at = std::move(optional16);
    }
    if (fields::Bool(in)) {
        std::int64_t optional17{};
        optional17 = fields::I64(in);
        value.verification_completed_at = std::move(optional17);
    }
    if (fields::Bool(in)) {
        std::int64_t optional18{};
        optional18 = fields::I64(in);
        value.published_at = std::move(optional18);
    }
    value.timing_profile_missed = fields::Bool(in);
    value.parent_timing_proven = fields::Bool(in);
    value.route_fingerprint = fields::Text(in, 64);
    value.interface_name = fields::Text(in, 64);
    value.source_address = fields::Text(in, 64);
    value.gate_generation = fields::Text(in, 64);
    value.gate_revision = fields::U64(in);
    const auto enum19 = fields::U8(in);
    if (enum19 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.gate = static_cast<Gate>(enum19);
    value.override_revision = fields::U64(in);
    const auto enum20 = fields::U8(in);
    if (enum20 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.override_target = static_cast<Path>(enum20);
    if (fields::Bool(in)) {
        std::int64_t optional21{};
        optional21 = fields::I64(in);
        value.override_expires_at = std::move(optional21);
    }
    value.rejected_calls = fields::U64(in);
    value.route_attempts = fields::U64(in);
    value.counters_saturated = fields::Bool(in);
    return value;
}
void Write(ipc::Bytes& out, const StatusResult& value) {
    Write(out, value.status);
    Write(out, value.snapshot);
}
StatusResult ReadStatusResult(fields::View& in) {
    StatusResult value;
    value.status = ReadStatus(in);
    value.snapshot = ReadNetworkSnapshot(in);
    return value;
}
void Write(ipc::Bytes& out, const PreferenceRequest& value) {
    Write(out, value.ctx);
    if (static_cast<unsigned>(value.preference) >= 2)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.preference));
    fields::U64(out, value.expected_config_revision);
}
PreferenceRequest ReadPreferenceRequest(fields::View& in) {
    PreferenceRequest value;
    value.ctx = ReadCallContext(in);
    const auto enum22 = fields::U8(in);
    if (enum22 >= 2)
        throw std::invalid_argument("Unknown enum");
    value.preference = static_cast<Preference>(enum22);
    value.expected_config_revision = fields::U64(in);
    return value;
}
void Write(ipc::Bytes& out, const OverrideRequest& value) {
    Write(out, value.ctx);
    fields::Text(out, value.operation_id, 64);
    fields::Text(out, value.owner_generation, 64);
    fields::Text(out, value.boot_id, 64);
    fields::Text(out, value.clock_id, 64);
    fields::U64(out, value.expected_revision);
    if (static_cast<unsigned>(value.target) >= 4)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.target));
    fields::I64(out, value.expires_at);
    fields::I64(out, value.not_after);
}
OverrideRequest ReadOverrideRequest(fields::View& in) {
    OverrideRequest value;
    value.ctx = ReadCallContext(in);
    value.operation_id = fields::Text(in, 64);
    value.owner_generation = fields::Text(in, 64);
    value.boot_id = fields::Text(in, 64);
    value.clock_id = fields::Text(in, 64);
    value.expected_revision = fields::U64(in);
    const auto enum23 = fields::U8(in);
    if (enum23 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.target = static_cast<Path>(enum23);
    value.expires_at = fields::I64(in);
    value.not_after = fields::I64(in);
    return value;
}
void Write(ipc::Bytes& out, const OverrideResult& value) {
    Write(out, value.status);
    fields::Text(out, value.operation_id, 64);
    fields::Bool(out, value.replayed);
    fields::Bool(out, value.currently_active);
    fields::U64(out, value.override_revision);
    fields::Bool(out, value.expires_at.has_value());
    if (value.expires_at) {
        fields::I64(out, *value.expires_at);
    }
}
OverrideResult ReadOverrideResult(fields::View& in) {
    OverrideResult value;
    value.status = ReadStatus(in);
    value.operation_id = fields::Text(in, 64);
    value.replayed = fields::Bool(in);
    value.currently_active = fields::Bool(in);
    value.override_revision = fields::U64(in);
    if (fields::Bool(in)) {
        std::int64_t optional24{};
        optional24 = fields::I64(in);
        value.expires_at = std::move(optional24);
    }
    return value;
}
void Write(ipc::Bytes& out, const OverrideQuery& value) {
    Write(out, value.ctx);
    fields::Text(out, value.operation_id, 64);
    fields::Text(out, value.owner_generation, 64);
}
OverrideQuery ReadOverrideQuery(fields::View& in) {
    OverrideQuery value;
    value.ctx = ReadCallContext(in);
    value.operation_id = fields::Text(in, 64);
    value.owner_generation = fields::Text(in, 64);
    return value;
}
void Write(ipc::Bytes& out, const GateUpdate& value) {
    Write(out, value.ctx);
    fields::Text(out, value.owner_generation, 64);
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
    value.owner_generation = fields::Text(in, 64);
    value.expected_gate_generation = fields::Text(in, 64);
    value.generation = fields::Text(in, 64);
    value.revision = fields::U64(in);
    value.boot_id = fields::Text(in, 64);
    value.clock_id = fields::Text(in, 64);
    const auto enum25 = fields::U8(in);
    if (enum25 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.gate = static_cast<Gate>(enum25);
    return value;
}
void Write(ipc::Bytes& out, const FixturePath& value) {
    Write(out, value.ctx);
    if (static_cast<unsigned>(value.path) >= 4)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.path));
    fields::Bool(out, value.link_up);
    fields::Bool(out, value.address_ready);
    fields::Bool(out, value.route_ready);
}
FixturePath ReadFixturePath(fields::View& in) {
    FixturePath value;
    value.ctx = ReadCallContext(in);
    const auto enum26 = fields::U8(in);
    if (enum26 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.path = static_cast<Path>(enum26);
    value.link_up = fields::Bool(in);
    value.address_ready = fields::Bool(in);
    value.route_ready = fields::Bool(in);
    return value;
}
void Write(ipc::Bytes& out, const FixtureRound& value) {
    Write(out, value.ctx);
    fields::Text(out, value.owner_generation, 64);
    if (static_cast<unsigned>(value.path) >= 4)
        throw std::invalid_argument("Unknown enum");
    fields::U8(out, static_cast<std::uint8_t>(value.path));
    fields::U64(out, value.round_id);
    fields::U64(out, value.candidate_revision);
    fields::I64(out, value.scheduled_at);
    fields::I64(out, value.completed_at);
    fields::Bool(out, value.target_a_success);
    fields::Bool(out, value.target_b_success);
}
FixtureRound ReadFixtureRound(fields::View& in) {
    FixtureRound value;
    value.ctx = ReadCallContext(in);
    value.owner_generation = fields::Text(in, 64);
    const auto enum27 = fields::U8(in);
    if (enum27 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.path = static_cast<Path>(enum27);
    value.round_id = fields::U64(in);
    value.candidate_revision = fields::U64(in);
    value.scheduled_at = fields::I64(in);
    value.completed_at = fields::I64(in);
    value.target_a_success = fields::Bool(in);
    value.target_b_success = fields::Bool(in);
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
    value.snapshot = ReadNetworkSnapshot(in);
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
    value.snapshot = ReadNetworkSnapshot(in);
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
ipc::Bytes EncodeSnapshot(const NetworkSnapshot& value) {
    ipc::Bytes out;
    Write(out, value);
    return out;
}
NetworkSnapshot DecodeSnapshot(const ipc::Bytes& bytes) {
    auto in = fields::Read(bytes);
    auto value = ReadNetworkSnapshot(in);
    fields::Finish(in);
    return value;
}
IConnectivityMgr::~IConnectivityMgr() = default;
StatusResult ConnectivityMgrProxy::GetNetworkStatus(const ReadRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(1, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadStatusResult(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Ack ConnectivityMgrProxy::SetPreference(const PreferenceRequest& request) {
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
OverrideResult ConnectivityMgrProxy::SetTestOverride(const OverrideRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(3, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadOverrideResult(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
OverrideResult ConnectivityMgrProxy::ClearTestOverride(const OverrideRequest& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(4, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadOverrideResult(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
OverrideResult ConnectivityMgrProxy::GetOverrideResult(const OverrideQuery& request) {
    ipc::Bytes body;
    fields::U16(body, 2);
    Write(body, request);
    const auto wire = transact(5, std::move(body), timing::Remaining(request.ctx.call_deadline));
    auto in = fields::Read(wire);
    if (fields::U16(in) != 2)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadOverrideResult(in);
    fields::Finish(in);
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Observation ConnectivityMgrProxy::ObservePathChange(const ObserveRequest& request) {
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
Ack ConnectivityMgrProxy::ActivateObservation(const ObservationControl& request) {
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
Ack ConnectivityMgrProxy::Unobserve(const ObservationControl& request) {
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
ObservationHealth ConnectivityMgrProxy::CheckObservation(const ObservationControl& request) {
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
ipc::rpc::Reply ConnectivityMgrStub::onTransact(ipc::OperationId operation,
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
        const auto request = ReadReadRequest(in);
        fields::Finish(in);
        Write(out, service_->GetNetworkStatus(request));
        break;
    }
    case 2: {
        const auto request = ReadPreferenceRequest(in);
        fields::Finish(in);
        Write(out, service_->SetPreference(request));
        break;
    }
    case 3: {
        const auto request = ReadOverrideRequest(in);
        fields::Finish(in);
        Write(out, service_->SetTestOverride(request));
        break;
    }
    case 4: {
        const auto request = ReadOverrideRequest(in);
        fields::Finish(in);
        Write(out, service_->ClearTestOverride(request));
        break;
    }
    case 5: {
        const auto request = ReadOverrideQuery(in);
        fields::Finish(in);
        Write(out, service_->GetOverrideResult(request));
        break;
    }
    case 6: {
        const auto request = ReadObserveRequest(in);
        fields::Finish(in);
        Write(out, service_->ObservePathChange(request));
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
IConnectivityFixture::~IConnectivityFixture() = default;
Ack ConnectivityFixtureProxy::SetPath(const FixturePath& request) {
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
Ack ConnectivityFixtureProxy::CompleteRound(const FixtureRound& request) {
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
Ack ConnectivityFixtureProxy::ResyncGate(const GateUpdate& request) {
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
Ack ConnectivityFixtureProxy::PushGate(const GateUpdate& request) {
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
Ack ConnectivityFixtureProxy::GateDisconnected(const ReadRequest& request) {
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
ipc::rpc::Reply ConnectivityFixtureStub::onTransact(ipc::OperationId operation,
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
        const auto request = ReadFixturePath(in);
        fields::Finish(in);
        Write(out, service_->SetPath(request));
        break;
    }
    case 2: {
        const auto request = ReadFixtureRound(in);
        fields::Finish(in);
        Write(out, service_->CompleteRound(request));
        break;
    }
    case 3: {
        const auto request = ReadGateUpdate(in);
        fields::Finish(in);
        Write(out, service_->ResyncGate(request));
        break;
    }
    case 4: {
        const auto request = ReadGateUpdate(in);
        fields::Finish(in);
        Write(out, service_->PushGate(request));
        break;
    }
    case 5: {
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
IConnectivityListener::~IConnectivityListener() = default;
Ack ConnectivityListenerProxy::OnChanged(const Change& request) {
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
ipc::rpc::Reply ConnectivityListenerStub::onTransact(ipc::OperationId operation,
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
} // namespace tcu::connectivity
