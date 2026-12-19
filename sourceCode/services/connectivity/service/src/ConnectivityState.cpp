#include "ConnectivityState.h"
#include "BinaryCodec.h"
#include "HostIdentity.h"
#include <algorithm>
#include <limits>
#include <map>
#include <set>
#include <utility>
namespace tcu::connectivity::service {
namespace {
constexpr support::Deadline ms = 1000000;
Status Result(const CallContext& ctx, Error code = Error::Ok, const std::string& detail = {}) {
    return {code, detail, ctx.request_id};
}
bool Identifier(const std::string& text) {
    return !text.empty() && text.size() <= 64 &&
        std::all_of(
            text.begin(), text.end(), [](unsigned char c) { return c >= 0x21 && c <= 0x7e; });
}
bool Target(Path path) {
    return path == Path::Wifi || path == Path::Cellular;
}
bool ReadRole(const security::Peer& peer) {
    return peer.role == "TESTER" || peer.role == "TEST_ADMIN" || peer.role == "CORE_CONSUMER" ||
        peer.role == "SERVICE" || peer.role == "POWER_CLIENT" || peer.role == "POWER_SERVICE" ||
        peer.role == "VEHICLE_SERVICE" || peer.role == "CONNECTIVITY_SERVICE" ||
        peer.role == "NETWORK_MANAGER" || peer.role == "DIAG_BRIDGE";
}
std::string Fingerprint(const OverrideRequest& request, bool clear) {
    support::Writer out;
    out.Bool(clear);
    out.Text(request.operation_id);
    out.Text(request.owner_generation);
    out.Text(request.boot_id);
    out.Text(request.clock_id);
    out.U64(request.expected_revision);
    out.U8(static_cast<std::uint8_t>(request.target));
    out.I64(request.expires_at);
    out.I64(request.not_after);
    return support::Digest(out.bytes);
}
} // namespace
Status CheckCall(const CallContext& ctx, const security::Peer& peer, support::Deadline now) {
    if (!ReadRole(peer))
        return Result(ctx, Error::AuthDenied, "Caller cannot access Connectivity");
    if (ctx.schema != 1)
        return Result(ctx, Error::UnsupportedVersion, "Expected schema1");
    if (!Identifier(ctx.request_id) || ctx.call_deadline <= now ||
        ctx.call_deadline - now > 1000 * ms)
        return Result(ctx, Error::InvalidRequest, "Request identity/deadline outside profile");
    return Result(ctx);
}
struct ConnectivityState::Impl {
    struct Receipt {
        std::string fingerprint;
        OverrideResult original;
        support::Deadline retain_until = 0;
    };
    NetworkSnapshot state;
    std::uint64_t eventRevision = 1;
    std::map<std::pair<std::string, std::string>, Receipt> receipts;
    std::string activeOperation, activeOwner, gateOwner;
    ipc::EndpointId gatePeer = 0;
    bool gateStopped = false, routePending = false, mutationBlocked = false;
    Gate lastKnownGate = Gate::Unknown;
    std::set<std::string> retiredGates;
    Impl(std::string boot, std::string generation) {
        state.boot_id = std::move(boot);
        state.clock_id = support::monotonicClockId;
        state.generation = std::move(generation);
        state.revision = 1;
        state.preference = Preference::WifiFirst;
        state.profile_ref = "NET-POLICY-FIXTURE/STATIC-WIFI-FIRST";
        state.wifi.path = Path::Wifi;
        state.cellular.path = Path::Cellular;
        state.wifi.candidate_revision = state.cellular.candidate_revision = 1;
        state.reason = "STARTUP_UNKNOWN";
    }
    void Increment(std::uint64_t& value) {
        if (value == std::numeric_limits<std::uint64_t>::max())
            state.counters_saturated = true;
        else
            ++value;
    }
    void Changed() {
        Increment(state.revision);
        eventRevision = state.revision;
    }
    PathStatus& PathFor(Path path) {
        return path == Path::Wifi ? state.wifi : state.cellular;
    }
    const PathStatus& PathFor(Path path) const {
        return path == Path::Wifi ? state.wifi : state.cellular;
    }
    bool Usable(Path path, support::Deadline now) const {
        if (!Target(path))
            return false;
        const auto& value = PathFor(path);
        return value.link_up && value.address_ready && value.route_ready &&
            value.health == Health::Healthy && value.evidence_valid_until &&
            now < *value.evidence_valid_until;
    }
    void Evaluate(support::Deadline now) {
        state.evaluated_at = now;
        bool changed = false;
        for (auto* path : {&state.wifi, &state.cellular}) {
            if (path->evidence_valid_until && now >= *path->evidence_valid_until) {
                path->evidence_valid_until.reset();
                path->stable_since.reset();
                path->failure_streak = 0;
                path->health = Health::Unknown;
                path->reason = "PROBE_EVIDENCE_EXPIRED";
                Increment(path->missing_rounds);
                changed = true;
            }
        }
        for (auto it = receipts.begin(); it != receipts.end();)
            if (now >= it->second.retain_until)
                it = receipts.erase(it);
            else
                ++it;
        if (state.override_expires_at && now >= *state.override_expires_at) {
            state.override_expires_at.reset();
            state.override_target = Path::None;
            activeOperation.clear();
            activeOwner.clear();
            Increment(state.override_revision);
            changed = true;
        }
        Path selected = Path::None;
        const auto preferred =
            state.preference == Preference::WifiFirst ? Path::Wifi : Path::Cellular;
        const auto alternate = preferred == Path::Wifi ? Path::Cellular : Path::Wifi;
        const auto current =
            Target(state.verified_effective) ? state.verified_effective : state.simulated_effective;
        if (state.override_expires_at && Usable(state.override_target, now))
            selected = state.override_target;
        else if (Usable(current, now)) {
            selected = current;
            if (current != preferred && Usable(preferred, now)) {
                const auto& value = PathFor(preferred);
                if (value.stable_since && now - *value.stable_since >= 30000 * ms)
                    selected = preferred;
            }
        } else if (Usable(preferred, now))
            selected = preferred;
        else if (Usable(alternate, now))
            selected = alternate;
        else if (state.wifi.health == Health::Unknown && state.cellular.health == Health::Unknown)
            selected = Path::Unknown;
        if (state.selected != selected) {
            state.selected = selected;
            changed = true;
        }
        const bool available =
            state.route_state == RouteState::Verified && Usable(state.verified_effective, now);
        if (state.network_available != available) {
            state.network_available = available;
            changed = true;
        }
        if (changed)
            Changed();
    }
    OverrideResult Override(const OverrideRequest& request,
                            const security::Peer& peer,
                            support::Deadline now,
                            bool clear) {
        Evaluate(now);
        OverrideResult result;
        result.status = CheckCall(request.ctx, peer, now);
        result.operation_id = request.operation_id;
        result.override_revision = state.override_revision;
        auto fail = [&](Error code, const char* detail) {
            result.status = Result(request.ctx, code, detail);
            return result;
        };
        if (result.status.error != Error::Ok)
            return result;
        if (peer.role != "TEST_ADMIN")
            return fail(Error::AuthDenied, "Test override privilege required");
        if (request.owner_generation != state.generation)
            return fail(Error::StaleContext, "Connectivity instance changed");
        if (request.boot_id != state.boot_id || request.clock_id != state.clock_id)
            return fail(Error::ClockDomainMismatch, "Override clock mismatch");
        if (!Identifier(request.operation_id))
            return fail(Error::InvalidRequest, "Invalid operation identity");
        const auto key = std::make_pair(peer.instance, request.operation_id);
        const auto fp = Fingerprint(request, clear);
        const auto old = receipts.find(key);
        if (old != receipts.end()) {
            if (old->second.fingerprint != fp)
                return fail(Error::Conflict, "Operation identity content changed");
            result = old->second.original;
            result.status.request_id = request.ctx.request_id;
            result.replayed = true;
            result.currently_active = !clear && activeOwner == peer.instance &&
                activeOperation == request.operation_id && state.override_expires_at &&
                now < *state.override_expires_at;
            return result;
        }
        if (request.not_after <= now)
            return fail(Error::AdmissionExpired, "Immutable admission deadline expired");
        if (request.not_after - now > 1000 * ms ||
            (!clear &&
             (!Target(request.target) || request.expires_at <= now ||
              request.expires_at - now > 60000 * ms)) ||
            (clear && (request.target != Path::None || request.expires_at)))
            return fail(Error::InvalidRequest, "Invalid override target/deadline");
        if (receipts.size() >= 16)
            return fail(Error::ResourceExhausted, "Override history full; no mutation");
        auto incomplete = result;
        incomplete.status = Result(request.ctx, Error::OutcomeUncertain, "Outcome not committed");
        auto record = receipts.emplace(key, Receipt{fp, incomplete, now + 120000 * ms}).first;
        if (state.stopping)
            result.status = Result(request.ctx, Error::Stopping, "Connectivity stopping");
        else if (state.gate != Gate::Running)
            result.status =
                Result(request.ctx,
                       state.gate == Gate::Stopping ? Error::Stopping : Error::GateUnavailable,
                       "Lifecycle authority not RUNNING");
        else if (request.expected_revision != state.override_revision)
            result.status = Result(request.ctx, Error::Conflict, "Override revision conflict");
        else if (!clear && !Usable(request.target, now))
            result.status =
                Result(request.ctx, Error::NotUsable, "Override target not currently usable");
        else {
            Increment(state.override_revision);
            if (clear) {
                state.override_expires_at.reset();
                state.override_target = Path::None;
                activeOperation.clear();
                activeOwner.clear();
            } else {
                state.override_target = request.target;
                state.override_expires_at = request.expires_at;
                activeOperation = request.operation_id;
                activeOwner = peer.instance;
            }
            Changed();
            Evaluate(now);
            result.override_revision = state.override_revision;
            result.expires_at = state.override_expires_at;
            result.currently_active = !clear;
        }
        record->second.original = OverrideResult(result);
        return result;
    }
};
ConnectivityState::ConnectivityState(std::string boot, std::string generation)
    : impl_(std::make_unique<Impl>(std::move(boot), std::move(generation))) {
}
ConnectivityState::~ConnectivityState() = default;
NetworkSnapshot ConnectivityState::Snapshot(support::Deadline now) {
    impl_->Evaluate(now);
    return impl_->state;
}
std::uint64_t ConnectivityState::EventRevision() const {
    return impl_->eventRevision;
}
StatusResult ConnectivityState::Read(const ReadRequest& request,
                                     const security::Peer& peer,
                                     support::Deadline now) {
    auto status = CheckCall(request.ctx, peer, now);
    if (status.error != Error::Ok)
        return {status, {}};
    return {status, Snapshot(now)};
}
Ack ConnectivityState::PreferenceChange(const PreferenceRequest& request,
                                        const security::Peer& peer,
                                        support::Deadline now) {
    auto status = CheckCall(request.ctx, peer, now);
    if (status.error != Error::Ok)
        return {status};
    if (peer.role != "TEST_ADMIN")
        return {Result(request.ctx, Error::AuthDenied, "Configuration writer capability required")};
    return {Result(request.ctx,
                   Error::DependencyUnavailable,
                   "ConfigMgr runtime/CAS adoption not implemented; fixed policy unchanged")};
}
OverrideResult ConnectivityState::SetOverride(const OverrideRequest& r,
                                              const security::Peer& p,
                                              support::Deadline n) {
    return impl_->Override(r, p, n, false);
}
OverrideResult ConnectivityState::ClearOverride(const OverrideRequest& r,
                                                const security::Peer& p,
                                                support::Deadline n) {
    return impl_->Override(r, p, n, true);
}
OverrideResult ConnectivityState::QueryOverride(const OverrideQuery& request,
                                                const security::Peer& peer,
                                                support::Deadline now) {
    impl_->Evaluate(now);
    OverrideResult result;
    result.operation_id = request.operation_id;
    result.status = CheckCall(request.ctx, peer, now);
    if (result.status.error != Error::Ok)
        return result;
    if (peer.role != "TEST_ADMIN") {
        result.status = Result(request.ctx, Error::AuthDenied, "Test override privilege required");
        return result;
    }
    if (request.owner_generation != impl_->state.generation) {
        result.status = Result(request.ctx, Error::StaleContext, "Connectivity instance changed");
        return result;
    }
    const auto found = impl_->receipts.find({peer.instance, request.operation_id});
    if (found == impl_->receipts.end()) {
        result.status = Result(
            request.ctx, Error::StaleContext, "UNKNOWN/HISTORY_EXPIRED does not prove no effect");
        return result;
    }
    result = found->second.original;
    result.status.request_id = request.ctx.request_id;
    result.replayed = true;
    result.currently_active = impl_->activeOwner == peer.instance &&
        impl_->activeOperation == request.operation_id && impl_->state.override_expires_at &&
        now < *impl_->state.override_expires_at;
    return result;
}
Ack ConnectivityState::GateInput(const GateUpdate& request,
                                 const security::Peer& peer,
                                 support::Deadline now,
                                 bool resync) {
    auto status = CheckCall(request.ctx, peer, now);
    auto& state = impl_->state;
    if (status.error != Error::Ok)
        return {status};
    if (peer.role != "TEST_ADMIN")
        return {Result(request.ctx, Error::AuthDenied, "Lifecycle fixture privilege required")};
    if (state.stopping)
        return {Result(request.ctx, Error::Stopping, "Connectivity stopping")};
    if (request.owner_generation != state.generation)
        return {Result(request.ctx, Error::StaleContext, "Connectivity instance changed")};
    if (request.boot_id != state.boot_id || request.clock_id != state.clock_id)
        return {Result(request.ctx, Error::ClockDomainMismatch, "Gate clock mismatch")};
    if (!Identifier(request.generation) || !request.revision)
        return {Result(request.ctx, Error::InvalidRequest, "Invalid gate identity/revision")};
    if (resync) {
        if (request.expected_gate_generation != state.gate_generation ||
            impl_->retiredGates.count(request.generation))
            return {Result(request.ctx, Error::StaleContext, "Gate fence/retired generation")};
        if (request.generation == state.gate_generation &&
            (request.revision < state.gate_revision ||
             (request.revision == state.gate_revision && request.gate != impl_->lastKnownGate)))
            return {
                Result(request.ctx, Error::StaleContext, "Obsolete/inconsistent gate snapshot")};
        if (request.generation != state.gate_generation) {
            if (!state.gate_generation.empty()) {
                if (impl_->retiredGates.size() >= 64)
                    return {Result(request.ctx, Error::ResourceExhausted, "Gate history full")};
                impl_->retiredGates.insert(state.gate_generation);
            }
            state.gate_generation = request.generation;
            state.gate_revision = 0;
            state.gate = Gate::Unknown;
            impl_->gateStopped = false;
            impl_->lastKnownGate = Gate::Unknown;
        }
        impl_->gateOwner = peer.instance;
        impl_->gatePeer = peer.endpoint;
        if (request.revision == state.gate_revision) {
            state.gate = impl_->lastKnownGate;
            impl_->Changed();
            impl_->Evaluate(now);
            return {status};
        }
    } else if (request.generation != state.gate_generation || peer.instance != impl_->gateOwner ||
               peer.endpoint != impl_->gatePeer)
        return {Result(request.ctx, Error::StaleContext, "Gate resync required")};
    if (request.revision <= state.gate_revision)
        return {status};
    if (impl_->gateStopped && request.gate == Gate::Running)
        return {Result(request.ctx, Error::Stopping, "STOPPING latched in current generation")};
    state.gate_revision = request.revision;
    state.gate = request.gate;
    impl_->lastKnownGate = request.gate;
    if (request.gate == Gate::Stopping)
        impl_->gateStopped = true;
    impl_->Changed();
    impl_->Evaluate(now);
    return {status};
}
Ack ConnectivityState::GateDisconnected(const ReadRequest& request,
                                        const security::Peer& peer,
                                        support::Deadline now) {
    auto status = CheckCall(request.ctx, peer, now);
    if (status.error != Error::Ok)
        return {status};
    if (peer.role != "TEST_ADMIN")
        return {Result(request.ctx, Error::AuthDenied, "Lifecycle fixture privilege required")};
    ControlUnavailable(now);
    return {status};
}
void ConnectivityState::ControlUnavailable(support::Deadline now) {
    if (impl_->state.gate != Gate::Unknown) {
        impl_->state.gate = Gate::Unknown;
        impl_->Changed();
        impl_->Evaluate(now);
    }
}
Ack ConnectivityState::FixtureSetPath(const FixturePath& request,
                                      const security::Peer& peer,
                                      support::Deadline now) {
    auto status = CheckCall(request.ctx, peer, now);
    if (status.error != Error::Ok)
        return {status};
    if (peer.role != "TEST_ADMIN" || impl_->state.linux_backend)
        return {Result(
            request.ctx, Error::AuthDenied, "Path injection only in policy-fixture backend")};
    if (impl_->state.stopping)
        return {Result(request.ctx, Error::Stopping, "Connectivity stopping")};
    if (!Target(request.path))
        return {Result(request.ctx, Error::InvalidRequest, "Expected WIFI/CELLULAR")};
    ObservePath(
        {request.path, request.link_up, request.address_ready, request.route_ready, "FIXTURE"},
        now);
    return {status};
}
Ack ConnectivityState::FixtureCompleteRound(const FixtureRound& request,
                                            const security::Peer& peer,
                                            support::Deadline now) {
    auto status = CheckCall(request.ctx, peer, now);
    if (status.error != Error::Ok)
        return {status};
    if (peer.role != "TEST_ADMIN" || impl_->state.linux_backend)
        return {Result(
            request.ctx, Error::AuthDenied, "Round injection only in policy-fixture backend")};
    if (impl_->state.stopping)
        return {Result(request.ctx, Error::Stopping, "Connectivity stopping")};
    if (request.owner_generation != impl_->state.generation)
        return {Result(request.ctx, Error::StaleContext, "Connectivity instance changed")};
    if (!CompleteRound(request, now))
        return {Result(request.ctx, Error::StaleContext, "Stale/late/incomplete probe round")};
    return {status};
}
void ConnectivityState::ObservePath(const PathObservation& input, support::Deadline now) {
    if (!Target(input.path))
        return;
    auto& value = impl_->PathFor(input.path);
    const bool changed = value.link_up != input.link_up ||
        value.address_ready != input.address_ready || value.route_ready != input.route_ready;
    value.link_up = input.link_up;
    value.address_ready = input.address_ready;
    value.route_ready = input.route_ready;
    if (changed) {
        impl_->Increment(value.candidate_revision);
        value.health = Health::Unknown;
        value.evidence_valid_until.reset();
        value.stable_since.reset();
        value.failure_streak = 0;
        value.reason = !input.link_up ? "LINK_DOWN"
            : !input.address_ready    ? "ADDRESS_MISSING"
            : !input.route_ready      ? "PATH_ROUTE_MISSING"
                                      : "WAIT_PROBE";
        if (!input.link_up || !input.address_ready || !input.route_ready)
            value.health = Health::Unhealthy;
        impl_->Changed();
    }
    impl_->Evaluate(now);
}
bool ConnectivityState::CompleteRound(const FixtureRound& input, support::Deadline now) {
    if (!Target(input.path))
        return false;
    auto& value = impl_->PathFor(input.path);
    if (input.candidate_revision != value.candidate_revision || input.round_id <= value.round_id ||
        input.scheduled_at < 0 || input.completed_at < input.scheduled_at ||
        input.completed_at > input.scheduled_at + 500 * ms || input.completed_at > now ||
        now >= input.scheduled_at + 1500 * ms ||
        (value.scheduled_at && input.scheduled_at <= *value.scheduled_at) || !value.link_up ||
        !value.address_ready || !value.route_ready) {
        impl_->Increment(value.late_rounds);
        return false;
    }
    if (value.evidence_valid_until && input.scheduled_at > *value.evidence_valid_until - 500 * ms) {
        value.stable_since.reset();
        value.failure_streak = 0;
        value.health = Health::Unknown;
        impl_->Increment(value.missing_rounds);
    }
    value.round_id = input.round_id;
    value.scheduled_at = input.scheduled_at;
    value.completed_at = input.completed_at;
    value.evidence_valid_until = input.scheduled_at + 1500 * ms;
    value.target_a_success = input.target_a_success;
    value.target_b_success = input.target_b_success;
    if (input.target_a_success || input.target_b_success) {
        if (!value.stable_since)
            value.stable_since = input.completed_at;
        value.failure_streak = 0;
        value.health = Health::Healthy;
        value.reason = "ON_TIME_REACHABLE";
    } else {
        value.stable_since.reset();
        if (value.failure_streak < 3)
            ++value.failure_streak;
        if (value.failure_streak >= 3)
            value.health = Health::Unhealthy;
        value.reason =
            value.failure_streak >= 3 ? "THREE_FAILED_ROUNDS" : "FAILED_ROUND_PENDING_THRESHOLD";
    }
    impl_->Changed();
    impl_->Evaluate(now);
    return true;
}
void ConnectivityState::BackendMode(bool linux_backend) {
    impl_->state.linux_backend = linux_backend;
    impl_->state.profile_ref =
        linux_backend ? "NET-SIM-1/SCOPED-LINUX" : "NET-POLICY-FIXTURE/STATIC-WIFI-FIRST";
    impl_->Changed();
}
void ConnectivityState::Inspection(const NetworkInspection& input, support::Deadline now) {
    auto& state = impl_->state;
    if (state.ready != input.ready || state.reason != input.reason) {
        state.ready = input.ready;
        state.reason = input.reason;
        impl_->Changed();
    }
    if (input.owner_conflict) {
        state.route_state = RouteState::Conflict;
        state.verified_effective = Path::Unknown;
        state.network_available = false;
        impl_->Changed();
    }
    if (input.ready)
        state.route_fingerprint = input.fingerprint;
    impl_->Evaluate(now);
}
std::optional<RouteDecision> ConnectivityState::NextRoute(support::Deadline now) {
    impl_->Evaluate(now);
    auto& state = impl_->state;
    if (impl_->routePending || impl_->mutationBlocked || !state.ready || state.stopping ||
        state.gate != Gate::Running || state.route_state == RouteState::Conflict ||
        !impl_->Usable(state.selected, now))
        return {};
    if (state.route_state == RouteState::Verified && state.verified_effective == state.selected)
        return {};
    if (!state.linux_backend && state.route_state == RouteState::Simulated &&
        state.simulated_effective == state.selected)
        return {};
    RouteDecision decision;
    decision.id = support::Uuid();
    decision.expected_fingerprint = state.route_fingerprint;
    decision.candidate = state.selected;
    decision.decided_at = now;
    decision.not_after =
        std::min(now + 2000 * ms, *impl_->PathFor(decision.candidate).evidence_valid_until);
    if (state.override_expires_at)
        decision.not_after = std::min(decision.not_after, *state.override_expires_at);
    decision.candidate_revision = impl_->PathFor(decision.candidate).candidate_revision;
    decision.override_revision = state.override_revision;
    decision.gate_generation = state.gate_generation;
    decision.gate_revision = state.gate_revision;
    state.decision_id = decision.id;
    state.decision_at = now;
    impl_->routePending = true;
    impl_->Increment(state.route_attempts);
    impl_->Changed();
    return decision;
}
bool ConnectivityState::DecisionCurrent(const RouteDecision& decision, support::Deadline now) {
    impl_->Evaluate(now);
    const auto& state = impl_->state;
    return !state.stopping && state.gate == Gate::Running &&
        state.gate_generation == decision.gate_generation &&
        state.gate_revision == decision.gate_revision &&
        state.override_revision == decision.override_revision && state.decision_id == decision.id &&
        state.selected == decision.candidate &&
        impl_->PathFor(decision.candidate).candidate_revision == decision.candidate_revision &&
        impl_->Usable(decision.candidate, now) && now < decision.not_after;
}
void ConnectivityState::RouteCompleted(const RouteDecision& decision,
                                       const RouteOutcome& outcome,
                                       support::Deadline published) {
    auto& state = impl_->state;
    if (decision.id != state.decision_id)
        return;
    impl_->routePending = false;
    impl_->mutationBlocked = outcome.uncertain || outcome.owner_conflict;
    state.published_at = published;
    state.effect_not_before_at = outcome.effect_not_before
        ? std::optional<support::Deadline>(outcome.effect_not_before)
        : std::nullopt;
    state.effect_observed_at =
        outcome.observed_at ? std::optional<support::Deadline>(outcome.observed_at) : std::nullopt;
    state.verification_completed_at =
        outcome.verified_at ? std::optional<support::Deadline>(outcome.verified_at) : std::nullopt;
    state.timing_profile_missed = published > decision.decided_at + 2000 * ms ||
        (outcome.effect_not_before && published > outcome.effect_not_before + 500 * ms);
    state.parent_timing_proven =
        outcome.verified && outcome.effect_not_before && !state.timing_profile_missed;
    state.reason = outcome.reason;
    if (outcome.owner_conflict) {
        state.route_state = RouteState::Conflict;
        state.verified_effective = Path::Unknown;
    } else if (outcome.simulated) {
        state.route_state = RouteState::Simulated;
        state.simulated_effective = outcome.actual;
        state.verified_effective = Path::Unknown;
        state.parent_timing_proven = false;
    } else if (outcome.verified) {
        if (state.verified_effective != outcome.actual ||
            state.route_fingerprint != outcome.fingerprint)
            impl_->Increment(state.network_generation);
        state.route_state = RouteState::Verified;
        state.verified_effective = outcome.actual;
        state.last_known_effective = outcome.actual;
        state.route_fingerprint = outcome.fingerprint;
        state.interface_name = outcome.interface_name;
        state.source_address = outcome.source_address;
    } else {
        state.verified_effective = Path::Unknown;
        state.route_state = outcome.uncertain ? RouteState::Unknown : RouteState::VerifyFailed;
    }
    impl_->Changed();
    impl_->Evaluate(published);
}
void ConnectivityState::PeerDisconnected(ipc::EndpointId peer, support::Deadline now) {
    if (!peer || peer == impl_->gatePeer)
        ControlUnavailable(now);
}
void ConnectivityState::Stop(support::Deadline now) {
    if (!impl_->state.stopping) {
        impl_->state.stopping = true;
        impl_->Changed();
        impl_->Evaluate(now);
    }
}
} // namespace tcu::connectivity::service
