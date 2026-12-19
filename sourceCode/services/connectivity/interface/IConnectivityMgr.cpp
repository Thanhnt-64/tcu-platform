#include "IConnectivityMgr.h"
#include "BinaryCodec.h"
#include "BinderAuth.h"
#include <stdexcept>
namespace tcu::connectivity {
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
void Write(Writer&, const PathStatus&);
PathStatus ReadPathStatus(Reader&);
void Write(Writer&, const NetworkSnapshot&);
NetworkSnapshot ReadNetworkSnapshot(Reader&);
void Write(Writer&, const StatusResult&);
StatusResult ReadStatusResult(Reader&);
void Write(Writer&, const PreferenceRequest&);
PreferenceRequest ReadPreferenceRequest(Reader&);
void Write(Writer&, const OverrideRequest&);
OverrideRequest ReadOverrideRequest(Reader&);
void Write(Writer&, const OverrideResult&);
OverrideResult ReadOverrideResult(Reader&);
void Write(Writer&, const OverrideQuery&);
OverrideQuery ReadOverrideQuery(Reader&);
void Write(Writer&, const GateUpdate&);
GateUpdate ReadGateUpdate(Reader&);
void Write(Writer&, const FixturePath&);
FixturePath ReadFixturePath(Reader&);
void Write(Writer&, const FixtureRound&);
FixtureRound ReadFixtureRound(Reader&);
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
void Write(Writer& out, const PathStatus& value) {
    if (static_cast<unsigned>(value.path) >= 4)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.path));
    out.U64(value.candidate_revision);
    out.Bool(value.link_up);
    out.Bool(value.address_ready);
    out.Bool(value.route_ready);
    if (static_cast<unsigned>(value.health) >= 3)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.health));
    out.U32(value.failure_streak);
    out.Bool(value.stable_since.has_value());
    if (value.stable_since) {
        out.I64(*value.stable_since);
    }
    out.Bool(value.evidence_valid_until.has_value());
    if (value.evidence_valid_until) {
        out.I64(*value.evidence_valid_until);
    }
    out.U64(value.round_id);
    out.Bool(value.scheduled_at.has_value());
    if (value.scheduled_at) {
        out.I64(*value.scheduled_at);
    }
    out.Bool(value.completed_at.has_value());
    if (value.completed_at) {
        out.I64(*value.completed_at);
    }
    out.Bool(value.target_a_success);
    out.Bool(value.target_b_success);
    out.U64(value.missing_rounds);
    out.U64(value.late_rounds);
    out.Text(value.reason, 64);
}
PathStatus ReadPathStatus(Reader& in) {
    PathStatus value;
    const auto enum2 = in.U8();
    if (enum2 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.path = static_cast<Path>(enum2);
    value.candidate_revision = in.U64();
    value.link_up = in.Bool();
    value.address_ready = in.Bool();
    value.route_ready = in.Bool();
    const auto enum3 = in.U8();
    if (enum3 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.health = static_cast<Health>(enum3);
    value.failure_streak = in.U32();
    if (in.Bool()) {
        std::int64_t optional4{};
        optional4 = in.I64();
        value.stable_since = std::move(optional4);
    }
    if (in.Bool()) {
        std::int64_t optional5{};
        optional5 = in.I64();
        value.evidence_valid_until = std::move(optional5);
    }
    value.round_id = in.U64();
    if (in.Bool()) {
        std::int64_t optional6{};
        optional6 = in.I64();
        value.scheduled_at = std::move(optional6);
    }
    if (in.Bool()) {
        std::int64_t optional7{};
        optional7 = in.I64();
        value.completed_at = std::move(optional7);
    }
    value.target_a_success = in.Bool();
    value.target_b_success = in.Bool();
    value.missing_rounds = in.U64();
    value.late_rounds = in.U64();
    value.reason = in.Text(64);
    return value;
}
void Write(Writer& out, const NetworkSnapshot& value) {
    out.Text(value.boot_id, 64);
    out.Text(value.clock_id, 64);
    out.Text(value.generation, 64);
    out.U64(value.revision);
    out.I64(value.evaluated_at);
    out.Text(value.profile_ref, 64);
    if (static_cast<unsigned>(value.preference) >= 2)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.preference));
    if (static_cast<unsigned>(value.selected) >= 4)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.selected));
    if (static_cast<unsigned>(value.verified_effective) >= 4)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.verified_effective));
    if (static_cast<unsigned>(value.simulated_effective) >= 4)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.simulated_effective));
    if (static_cast<unsigned>(value.last_known_effective) >= 4)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.last_known_effective));
    if (static_cast<unsigned>(value.route_state) >= 6)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.route_state));
    out.Bool(value.network_available);
    out.Bool(value.ready);
    out.Bool(value.stopping);
    out.Bool(value.linux_backend);
    out.Text(value.reason, 64);
    out.U64(value.network_generation);
    Write(out, value.wifi);
    Write(out, value.cellular);
    out.Text(value.decision_id, 64);
    out.Bool(value.decision_at.has_value());
    if (value.decision_at) {
        out.I64(*value.decision_at);
    }
    out.Bool(value.effect_not_before_at.has_value());
    if (value.effect_not_before_at) {
        out.I64(*value.effect_not_before_at);
    }
    out.Bool(value.effect_observed_at.has_value());
    if (value.effect_observed_at) {
        out.I64(*value.effect_observed_at);
    }
    out.Bool(value.verification_completed_at.has_value());
    if (value.verification_completed_at) {
        out.I64(*value.verification_completed_at);
    }
    out.Bool(value.published_at.has_value());
    if (value.published_at) {
        out.I64(*value.published_at);
    }
    out.Bool(value.timing_profile_missed);
    out.Bool(value.parent_timing_proven);
    out.Text(value.route_fingerprint, 64);
    out.Text(value.interface_name, 64);
    out.Text(value.source_address, 64);
    out.Text(value.gate_generation, 64);
    out.U64(value.gate_revision);
    if (static_cast<unsigned>(value.gate) >= 3)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.gate));
    out.U64(value.override_revision);
    if (static_cast<unsigned>(value.override_target) >= 4)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.override_target));
    out.Bool(value.override_expires_at.has_value());
    if (value.override_expires_at) {
        out.I64(*value.override_expires_at);
    }
    out.U64(value.rejected_calls);
    out.U64(value.route_attempts);
    out.Bool(value.counters_saturated);
}
NetworkSnapshot ReadNetworkSnapshot(Reader& in) {
    NetworkSnapshot value;
    value.boot_id = in.Text(64);
    value.clock_id = in.Text(64);
    value.generation = in.Text(64);
    value.revision = in.U64();
    value.evaluated_at = in.I64();
    value.profile_ref = in.Text(64);
    const auto enum8 = in.U8();
    if (enum8 >= 2)
        throw std::invalid_argument("Unknown enum");
    value.preference = static_cast<Preference>(enum8);
    const auto enum9 = in.U8();
    if (enum9 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.selected = static_cast<Path>(enum9);
    const auto enum10 = in.U8();
    if (enum10 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.verified_effective = static_cast<Path>(enum10);
    const auto enum11 = in.U8();
    if (enum11 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.simulated_effective = static_cast<Path>(enum11);
    const auto enum12 = in.U8();
    if (enum12 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.last_known_effective = static_cast<Path>(enum12);
    const auto enum13 = in.U8();
    if (enum13 >= 6)
        throw std::invalid_argument("Unknown enum");
    value.route_state = static_cast<RouteState>(enum13);
    value.network_available = in.Bool();
    value.ready = in.Bool();
    value.stopping = in.Bool();
    value.linux_backend = in.Bool();
    value.reason = in.Text(64);
    value.network_generation = in.U64();
    value.wifi = ReadPathStatus(in);
    value.cellular = ReadPathStatus(in);
    value.decision_id = in.Text(64);
    if (in.Bool()) {
        std::int64_t optional14{};
        optional14 = in.I64();
        value.decision_at = std::move(optional14);
    }
    if (in.Bool()) {
        std::int64_t optional15{};
        optional15 = in.I64();
        value.effect_not_before_at = std::move(optional15);
    }
    if (in.Bool()) {
        std::int64_t optional16{};
        optional16 = in.I64();
        value.effect_observed_at = std::move(optional16);
    }
    if (in.Bool()) {
        std::int64_t optional17{};
        optional17 = in.I64();
        value.verification_completed_at = std::move(optional17);
    }
    if (in.Bool()) {
        std::int64_t optional18{};
        optional18 = in.I64();
        value.published_at = std::move(optional18);
    }
    value.timing_profile_missed = in.Bool();
    value.parent_timing_proven = in.Bool();
    value.route_fingerprint = in.Text(64);
    value.interface_name = in.Text(64);
    value.source_address = in.Text(64);
    value.gate_generation = in.Text(64);
    value.gate_revision = in.U64();
    const auto enum19 = in.U8();
    if (enum19 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.gate = static_cast<Gate>(enum19);
    value.override_revision = in.U64();
    const auto enum20 = in.U8();
    if (enum20 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.override_target = static_cast<Path>(enum20);
    if (in.Bool()) {
        std::int64_t optional21{};
        optional21 = in.I64();
        value.override_expires_at = std::move(optional21);
    }
    value.rejected_calls = in.U64();
    value.route_attempts = in.U64();
    value.counters_saturated = in.Bool();
    return value;
}
void Write(Writer& out, const StatusResult& value) {
    Write(out, value.status);
    Write(out, value.snapshot);
}
StatusResult ReadStatusResult(Reader& in) {
    StatusResult value;
    value.status = ReadStatus(in);
    value.snapshot = ReadNetworkSnapshot(in);
    return value;
}
void Write(Writer& out, const PreferenceRequest& value) {
    Write(out, value.ctx);
    if (static_cast<unsigned>(value.preference) >= 2)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.preference));
    out.U64(value.expected_config_revision);
}
PreferenceRequest ReadPreferenceRequest(Reader& in) {
    PreferenceRequest value;
    value.ctx = ReadCallContext(in);
    const auto enum22 = in.U8();
    if (enum22 >= 2)
        throw std::invalid_argument("Unknown enum");
    value.preference = static_cast<Preference>(enum22);
    value.expected_config_revision = in.U64();
    return value;
}
void Write(Writer& out, const OverrideRequest& value) {
    Write(out, value.ctx);
    out.Text(value.operation_id, 64);
    out.Text(value.owner_generation, 64);
    out.Text(value.boot_id, 64);
    out.Text(value.clock_id, 64);
    out.U64(value.expected_revision);
    if (static_cast<unsigned>(value.target) >= 4)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.target));
    out.I64(value.expires_at);
    out.I64(value.not_after);
}
OverrideRequest ReadOverrideRequest(Reader& in) {
    OverrideRequest value;
    value.ctx = ReadCallContext(in);
    value.operation_id = in.Text(64);
    value.owner_generation = in.Text(64);
    value.boot_id = in.Text(64);
    value.clock_id = in.Text(64);
    value.expected_revision = in.U64();
    const auto enum23 = in.U8();
    if (enum23 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.target = static_cast<Path>(enum23);
    value.expires_at = in.I64();
    value.not_after = in.I64();
    return value;
}
void Write(Writer& out, const OverrideResult& value) {
    Write(out, value.status);
    out.Text(value.operation_id, 64);
    out.Bool(value.replayed);
    out.Bool(value.currently_active);
    out.U64(value.override_revision);
    out.Bool(value.expires_at.has_value());
    if (value.expires_at) {
        out.I64(*value.expires_at);
    }
}
OverrideResult ReadOverrideResult(Reader& in) {
    OverrideResult value;
    value.status = ReadStatus(in);
    value.operation_id = in.Text(64);
    value.replayed = in.Bool();
    value.currently_active = in.Bool();
    value.override_revision = in.U64();
    if (in.Bool()) {
        std::int64_t optional24{};
        optional24 = in.I64();
        value.expires_at = std::move(optional24);
    }
    return value;
}
void Write(Writer& out, const OverrideQuery& value) {
    Write(out, value.ctx);
    out.Text(value.operation_id, 64);
    out.Text(value.owner_generation, 64);
}
OverrideQuery ReadOverrideQuery(Reader& in) {
    OverrideQuery value;
    value.ctx = ReadCallContext(in);
    value.operation_id = in.Text(64);
    value.owner_generation = in.Text(64);
    return value;
}
void Write(Writer& out, const GateUpdate& value) {
    Write(out, value.ctx);
    out.Text(value.owner_generation, 64);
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
    value.owner_generation = in.Text(64);
    value.expected_gate_generation = in.Text(64);
    value.generation = in.Text(64);
    value.revision = in.U64();
    value.boot_id = in.Text(64);
    value.clock_id = in.Text(64);
    const auto enum25 = in.U8();
    if (enum25 >= 3)
        throw std::invalid_argument("Unknown enum");
    value.gate = static_cast<Gate>(enum25);
    return value;
}
void Write(Writer& out, const FixturePath& value) {
    Write(out, value.ctx);
    if (static_cast<unsigned>(value.path) >= 4)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.path));
    out.Bool(value.link_up);
    out.Bool(value.address_ready);
    out.Bool(value.route_ready);
}
FixturePath ReadFixturePath(Reader& in) {
    FixturePath value;
    value.ctx = ReadCallContext(in);
    const auto enum26 = in.U8();
    if (enum26 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.path = static_cast<Path>(enum26);
    value.link_up = in.Bool();
    value.address_ready = in.Bool();
    value.route_ready = in.Bool();
    return value;
}
void Write(Writer& out, const FixtureRound& value) {
    Write(out, value.ctx);
    out.Text(value.owner_generation, 64);
    if (static_cast<unsigned>(value.path) >= 4)
        throw std::invalid_argument("Unknown enum");
    out.U8(static_cast<std::uint8_t>(value.path));
    out.U64(value.round_id);
    out.U64(value.candidate_revision);
    out.I64(value.scheduled_at);
    out.I64(value.completed_at);
    out.Bool(value.target_a_success);
    out.Bool(value.target_b_success);
}
FixtureRound ReadFixtureRound(Reader& in) {
    FixtureRound value;
    value.ctx = ReadCallContext(in);
    value.owner_generation = in.Text(64);
    const auto enum27 = in.U8();
    if (enum27 >= 4)
        throw std::invalid_argument("Unknown enum");
    value.path = static_cast<Path>(enum27);
    value.round_id = in.U64();
    value.candidate_revision = in.U64();
    value.scheduled_at = in.I64();
    value.completed_at = in.I64();
    value.target_a_success = in.Bool();
    value.target_b_success = in.Bool();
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
    value.snapshot = ReadNetworkSnapshot(in);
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
    value.snapshot = ReadNetworkSnapshot(in);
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
ipc::Bytes EncodeSnapshot(const NetworkSnapshot& value) {
    Writer out;
    Write(out, value);
    return std::move(out.bytes);
}
NetworkSnapshot DecodeSnapshot(const ipc::Bytes& bytes) {
    Reader in(bytes);
    auto value = ReadNetworkSnapshot(in);
    in.Finish();
    return value;
}
IConnectivityMgr::~IConnectivityMgr() = default;
StatusResult ConnectivityMgrProxy::GetNetworkStatus(const ReadRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              ConnectivityMgrApi::id,
                                              ConnectivityMgrApi::name,
                                              1,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(1, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadStatusResult(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Ack ConnectivityMgrProxy::SetPreference(const PreferenceRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              ConnectivityMgrApi::id,
                                              ConnectivityMgrApi::name,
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
OverrideResult ConnectivityMgrProxy::SetTestOverride(const OverrideRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              ConnectivityMgrApi::id,
                                              ConnectivityMgrApi::name,
                                              3,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(3, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadOverrideResult(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
OverrideResult ConnectivityMgrProxy::ClearTestOverride(const OverrideRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              ConnectivityMgrApi::id,
                                              ConnectivityMgrApi::name,
                                              4,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(4, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadOverrideResult(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
OverrideResult ConnectivityMgrProxy::GetOverrideResult(const OverrideQuery& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              ConnectivityMgrApi::id,
                                              ConnectivityMgrApi::name,
                                              5,
                                              request.ctx.call_deadline,
                                              body.bytes);
    const auto wire = transact(5, call.wire, support::Remaining(request.ctx.call_deadline));
    const auto payload = security::DecodeReply(call, wire);
    Reader in(payload);
    if (in.U16() != 1)
        throw std::invalid_argument("Unsupported payload schema");
    auto reply = ReadOverrideResult(in);
    in.Finish();
    if (reply.status.request_id != request.ctx.request_id)
        throw std::invalid_argument("Reply identity mismatch");
    return reply;
}
Observation ConnectivityMgrProxy::ObservePathChange(const ObserveRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              ConnectivityMgrApi::id,
                                              ConnectivityMgrApi::name,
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
Ack ConnectivityMgrProxy::ActivateObservation(const ObservationControl& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              ConnectivityMgrApi::id,
                                              ConnectivityMgrApi::name,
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
Ack ConnectivityMgrProxy::Unobserve(const ObservationControl& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              ConnectivityMgrApi::id,
                                              ConnectivityMgrApi::name,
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
ObservationHealth ConnectivityMgrProxy::CheckObservation(const ObservationControl& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              ConnectivityMgrApi::id,
                                              ConnectivityMgrApi::name,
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
ipc::rpc::Reply ConnectivityMgrStub::onTransact(ipc::OperationId operation,
                                                const ipc::Bytes& wire) {
    try {
        if (wire.size() > 4096)
            return {ipc::Status::InvalidRequest, {}};
        const auto call =
            security::DecodeRequest(context(), ConnectivityMgrApi::name, operation, wire);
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
            Write(out, service_->GetNetworkStatus(request));
            break;
        }
        case 2: {
            const auto request = ReadPreferenceRequest(in);
            in.Finish();
            Write(out, service_->SetPreference(request));
            break;
        }
        case 3: {
            const auto request = ReadOverrideRequest(in);
            in.Finish();
            Write(out, service_->SetTestOverride(request));
            break;
        }
        case 4: {
            const auto request = ReadOverrideRequest(in);
            in.Finish();
            Write(out, service_->ClearTestOverride(request));
            break;
        }
        case 5: {
            const auto request = ReadOverrideQuery(in);
            in.Finish();
            Write(out, service_->GetOverrideResult(request));
            break;
        }
        case 6: {
            const auto request = ReadObserveRequest(in);
            in.Finish();
            Write(out, service_->ObservePathChange(request));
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
IConnectivityFixture::~IConnectivityFixture() = default;
Ack ConnectivityFixtureProxy::SetPath(const FixturePath& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              ConnectivityFixtureApi::id,
                                              ConnectivityFixtureApi::name,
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
Ack ConnectivityFixtureProxy::CompleteRound(const FixtureRound& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              ConnectivityFixtureApi::id,
                                              ConnectivityFixtureApi::name,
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
Ack ConnectivityFixtureProxy::ResyncGate(const GateUpdate& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              ConnectivityFixtureApi::id,
                                              ConnectivityFixtureApi::name,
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
Ack ConnectivityFixtureProxy::PushGate(const GateUpdate& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              ConnectivityFixtureApi::id,
                                              ConnectivityFixtureApi::name,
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
Ack ConnectivityFixtureProxy::GateDisconnected(const ReadRequest& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              ConnectivityFixtureApi::id,
                                              ConnectivityFixtureApi::name,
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
ipc::rpc::Reply ConnectivityFixtureStub::onTransact(ipc::OperationId operation,
                                                    const ipc::Bytes& wire) {
    try {
        if (wire.size() > 4096)
            return {ipc::Status::InvalidRequest, {}};
        const auto call =
            security::DecodeRequest(context(), ConnectivityFixtureApi::name, operation, wire);
        security::CallingPeerScope scope(call.caller);
        Reader in(call.payload);
        if (in.U16() != 1)
            throw std::invalid_argument("Unsupported payload schema");
        Writer out;
        out.U16(1);
        switch (operation) {
        case 1: {
            const auto request = ReadFixturePath(in);
            in.Finish();
            Write(out, service_->SetPath(request));
            break;
        }
        case 2: {
            const auto request = ReadFixtureRound(in);
            in.Finish();
            Write(out, service_->CompleteRound(request));
            break;
        }
        case 3: {
            const auto request = ReadGateUpdate(in);
            in.Finish();
            Write(out, service_->ResyncGate(request));
            break;
        }
        case 4: {
            const auto request = ReadGateUpdate(in);
            in.Finish();
            Write(out, service_->PushGate(request));
            break;
        }
        case 5: {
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
IConnectivityListener::~IConnectivityListener() = default;
Ack ConnectivityListenerProxy::OnChanged(const Change& request) {
    Writer body;
    body.U16(1);
    Write(body, request);
    const auto call = security::EncodeRequest(remote().localIdentity(),
                                              remote().address().endpoint,
                                              ConnectivityListenerApi::id,
                                              ConnectivityListenerApi::name,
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
ipc::rpc::Reply ConnectivityListenerStub::onTransact(ipc::OperationId operation,
                                                     const ipc::Bytes& wire) {
    try {
        if (wire.size() > 16384)
            return {ipc::Status::InvalidRequest, {}};
        const auto call =
            security::DecodeRequest(context(), ConnectivityListenerApi::name, operation, wire);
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
} // namespace tcu::connectivity
