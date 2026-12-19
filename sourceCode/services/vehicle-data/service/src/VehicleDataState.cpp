#include "VehicleDataState.h"
#include "HostIdentity.h"
#include <algorithm>
#include <limits>
#include <set>
#include <tuple>

namespace tcu::vehicle::service {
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
bool ReadRole(const security::Peer& peer) {
    return peer.role == "TESTER" || peer.role == "TEST_ADMIN" || peer.role == "CORE_CONSUMER" ||
        peer.role == "SERVICE" || peer.role == "POWER_CLIENT" || peer.role == "POWER_SERVICE" ||
        peer.role == "VEHICLE_SERVICE" || peer.role == "CONNECTIVITY_SERVICE" ||
        peer.role == "DIAG_BRIDGE" || peer.role == "NETWORK_MANAGER";
}
} // namespace
Status CheckCall(const CallContext& ctx, const security::Peer& peer, support::Deadline now) {
    if (!ReadRole(peer))
        return Result(ctx, Error::AuthDenied, "Caller cannot read VehicleData");
    if (ctx.schema != 1)
        return Result(ctx, Error::UnsupportedVersion, "Expected schema1");
    if (!Identifier(ctx.request_id) || ctx.call_deadline <= now ||
        ctx.call_deadline - now > 1000 * ms)
        return Result(ctx, Error::InvalidRequest, "Request identity/deadline outside profile");
    return Result(ctx);
}
struct VehicleDataState::Impl {
    VehicleSnapshot state;
    std::uint64_t eventRevision = 1, lastSequence = 0;
    std::string sourceOwner;
    ipc::EndpointId sourcePeer = 0;
    std::set<std::string> retiredSources;
    double tokens = 256;
    support::Deadline bucketAt = 0;
    Impl(std::string boot, std::string generation) {
        state.boot_id = std::move(boot);
        state.clock_id = support::monotonicClockId;
        state.generation = std::move(generation);
        state.revision = 1;
        state.profile_ref = "VD-SIM-1/FIXED-V1";
        state.ready = true;
        state.speed.id = SignalId::Speed;
        state.speed.unit = "km/h";
        state.fuel.id = SignalId::Fuel;
        state.fuel.unit = "%";
        state.ignition.reason = "DEPENDENCY_UNAVAILABLE";
    }
    void Increment(std::uint64_t& value) {
        if (value == std::numeric_limits<std::uint64_t>::max())
            state.counters_saturated = true;
        else
            ++value;
    }
    void Changed(bool meaningful = true) {
        Increment(state.revision);
        if (meaningful)
            eventRevision = state.revision;
    }
    void Evaluate(support::Deadline now) {
        state.evaluated_at = now;
        bool changed = false;
        auto signal = [&](SignalView& value, support::Deadline threshold) {
            const auto previous = value.value_status;
            if (value.last_valid_received_at) {
                const auto age =
                    std::max<support::Deadline>(0, now - *value.last_valid_received_at);
                value.receive_age_ms = static_cast<std::uint64_t>(age / ms);
                value.value_status = age >= threshold ? ValueStatus::Stale : ValueStatus::Fresh;
            } else {
                value.receive_age_ms.reset();
                value.value_status = ValueStatus::Unavailable;
            }
            changed = changed || previous != value.value_status;
        };
        signal(state.speed, 500 * ms);
        signal(state.fuel, 3000 * ms);
        auto& projection = state.ignition;
        if (projection.last_known) {
            projection.source_observation_age_ms = static_cast<std::uint64_t>(
                std::max<support::Deadline>(0, now - projection.last_known->evaluated_at) / ms);
        }
        if (projection.current &&
            (!projection.cache_valid_until || now >= *projection.cache_valid_until)) {
            projection.current.reset();
            projection.authority = Authority::Unconfirmed;
            projection.reason = "CACHE_UNCONFIRMED";
            changed = true;
        }
        if (projection.current && projection.current->last_valid_received_at)
            projection.current_receive_age_ms = static_cast<std::uint64_t>(
                std::max<support::Deadline>(0, now - *projection.current->last_valid_received_at) /
                ms);
        else
            projection.current_receive_age_ms.reset();
        if (changed)
            Changed();
    }
};
VehicleDataState::VehicleDataState(std::string boot, std::string generation)
    : impl_(std::make_unique<Impl>(std::move(boot), std::move(generation))) {
}
VehicleDataState::~VehicleDataState() = default;
VehicleSnapshot VehicleDataState::Snapshot(support::Deadline now) {
    impl_->Evaluate(now);
    return impl_->state;
}
std::uint64_t VehicleDataState::EventRevision() const {
    return impl_->eventRevision;
}
SnapshotResult VehicleDataState::Read(const ReadRequest& request,
                                      const security::Peer& peer,
                                      support::Deadline now) {
    auto status = CheckCall(request.ctx, peer, now);
    if (status.error != Error::Ok)
        return {status, {}};
    return {status, Snapshot(now)};
}
SignalResult VehicleDataState::Signal(const SignalRequest& request,
                                      const security::Peer& peer,
                                      support::Deadline now) {
    auto status = CheckCall(request.ctx, peer, now);
    if (status.error != Error::Ok)
        return {status, {}};
    if (request.signal == SignalId::Unknown)
        return {Result(request.ctx, Error::UnknownSignal, "Unknown catalog signal"), {}};
    return {status, Snapshot(now)};
}
Ack VehicleDataState::Source(const SourceUpdate& request,
                             const security::Peer& peer,
                             support::Deadline now) {
    auto status = CheckCall(request.ctx, peer, now);
    auto& state = impl_->state;
    if (status.error != Error::Ok)
        return {status};
    if (peer.role != "TEST_ADMIN")
        return {Result(request.ctx, Error::AuthDenied, "CAN fixture privilege required")};
    if (state.stopping)
        return {Result(request.ctx, Error::Stopping, "VehicleData stopping")};
    if (!Identifier(request.generation))
        return {Result(request.ctx, Error::InvalidRequest, "Invalid adapter generation")};
    if (request.expected_generation != state.source_generation ||
        impl_->retiredSources.count(request.generation))
        return {Result(request.ctx, Error::StaleContext, "Source resync fence/retired generation")};
    if (request.generation != state.source_generation) {
        if (!state.source_generation.empty()) {
            if (impl_->retiredSources.size() >= 64)
                return {Result(
                    request.ctx, Error::ResourceExhausted, "Adapter generation history full")};
            impl_->retiredSources.insert(state.source_generation);
        }
        state.source_generation = request.generation;
        impl_->lastSequence = 0;
        // A new adapter session does not manufacture a new valid measurement.
    }
    impl_->sourceOwner = peer.instance;
    impl_->sourcePeer = peer.endpoint;
    state.endpoint = request.connected ? EndpointState::Connected : EndpointState::Disconnected;
    impl_->Changed();
    impl_->Evaluate(now);
    return {status};
}
Ack VehicleDataState::Frame(const FrameRequest& request,
                            const security::Peer& peer,
                            support::Deadline ingress,
                            support::Deadline now) {
    auto status = CheckCall(request.ctx, peer, now);
    auto& state = impl_->state;
    if (status.error != Error::Ok)
        return {status};
    if (peer.role != "TEST_ADMIN")
        return {Result(request.ctx, Error::AuthDenied, "CAN fixture privilege required")};
    if (state.stopping)
        return {Result(request.ctx, Error::Stopping, "VehicleData stopping")};
    if (state.endpoint != EndpointState::Connected ||
        request.generation != state.source_generation || peer.instance != impl_->sourceOwner ||
        peer.endpoint != impl_->sourcePeer || request.sequence <= impl_->lastSequence)
        return {Result(
            request.ctx, Error::StaleContext, "Active adapter/fresh local sequence required")};
    impl_->lastSequence = request.sequence;
    if (!impl_->bucketAt)
        impl_->bucketAt = ingress;
    impl_->tokens = std::min(
        256.0,
        impl_->tokens + std::max<support::Deadline>(0, ingress - impl_->bucketAt) / 1000000.0);
    // Several native workers may acquire the lock in a different order from
    // their pinned ingress times. An older arrival must never mint refill time.
    impl_->bucketAt = std::max(impl_->bucketAt, ingress);
    if (impl_->tokens < 1) {
        impl_->Increment(state.dropped_frames);
        impl_->Changed(false);
        return {
            Result(request.ctx, Error::ResourceExhausted, "Ingress1000frames/s burst256 exceeded")};
    }
    impl_->tokens -= 1;
    if (ingress < 0 || ingress > now)
        return {Result(request.ctx, Error::InvalidRequest, "Invalid adapter ingress time")};
    impl_->Evaluate(now);
    SignalView* signal = nullptr;
    std::string reason;
    if (request.flags || request.can_id > 0x7ff)
        reason = "UNSUPPORTED_ENVELOPE";
    else if (request.can_id != 0x321 && request.can_id != 0x322) {
        reason = "UNKNOWN_ID";
        impl_->Increment(state.unmapped_frames);
    } else {
        signal = request.can_id == 0x321 ? &state.speed : &state.fuel;
        if (request.dlc != 8 || request.data.size() != 8)
            reason = "MALFORMED_LENGTH";
        else if (std::any_of(request.data.begin() + 3, request.data.end(), [](std::uint8_t value) {
                     return value != 0;
                 }))
            reason = "RESERVED_NONZERO";
        else if (request.data[2])
            reason = request.data[2] == 1 ? "SENSOR_INVALID"
                : request.data[2] == 2    ? "SOURCE_NOT_AVAILABLE"
                                          : "RESERVED_STATUS";
        else {
            const auto raw = request.can_id == 0x321
                ? static_cast<unsigned>(request.data[0]) +
                    (static_cast<unsigned>(request.data[1]) << 8)
                : (static_cast<unsigned>(request.data[0]) << 8) + request.data[1];
            if (raw == 0xffff)
                reason = "NO_SAMPLE";
            else if (raw > (request.can_id == 0x321 ? 25000U : 10000U))
                reason = "OUT_OF_RANGE";
            else {
                const auto value = raw / 100.0;
                const bool meaningful = signal->value != value ||
                    signal->last_input_status != InputStatus::Valid ||
                    signal->value_status != ValueStatus::Fresh;
                signal->value = value;
                signal->last_valid_received_at = ingress;
                signal->last_valid_source_generation = request.generation;
                signal->last_input_status = InputStatus::Valid;
                signal->value_status = ValueStatus::Fresh;
                signal->reason.clear();
                impl_->Increment(state.accepted_frames);
                impl_->Changed(meaningful);
                impl_->Evaluate(now);
                return {status};
            }
        }
    }
    impl_->Increment(state.rejected_frames);
    state.last_reject_reason = reason;
    if (signal) {
        const bool meaningful =
            signal->last_input_status != InputStatus::Invalid || signal->reason != reason;
        signal->last_input_status = InputStatus::Invalid;
        signal->reason = reason;
        impl_->Changed(meaningful);
    }
    if (!signal)
        impl_->Changed(false);
    impl_->Evaluate(now);
    return {status};
}
bool VehicleDataState::AcceptPower(const tcu::power::PowerSnapshot& power,
                                   support::Deadline observed) {
    auto& state = impl_->state;
    auto& projection = state.ignition;
    const auto inconsistent = [&] {
        PowerUnavailable("INVALID_OWNER_CONTEXT", observed);
        return false;
    };
    if (power.boot_id != state.boot_id || power.clock_id != state.clock_id ||
        power.evaluated_at < 0 || power.evaluated_at > observed || !Identifier(power.generation) ||
        !power.revision)
        return inconsistent();
    if (power.last_valid_received_at) {
        if (*power.last_valid_received_at < 0 ||
            *power.last_valid_received_at > power.evaluated_at ||
            power.ignition == tcu::power::Ignition::Unavailable)
            return inconsistent();
        const auto age = power.evaluated_at - *power.last_valid_received_at;
        const auto expected =
            age >= 3000 * ms ? tcu::power::ValueStatus::Stale : tcu::power::ValueStatus::Fresh;
        if (power.value_status != expected || !power.receive_age_ms ||
            *power.receive_age_ms != static_cast<std::uint64_t>(age / ms))
            return inconsistent();
    } else if (power.value_status != tcu::power::ValueStatus::Unavailable ||
               power.ignition != tcu::power::Ignition::Unavailable || power.receive_age_ms)
        return inconsistent();
    if (projection.last_known && projection.last_known->generation == power.generation) {
        const auto& previous = *projection.last_known;
        if (power.revision < previous.revision || power.evaluated_at < previous.evaluated_at)
            return inconsistent();
        if (power.revision == previous.revision &&
            std::tie(power.input_generation,
                     power.input_revision,
                     power.ignition,
                     power.value_status,
                     power.last_input_status,
                     power.last_valid_received_at) !=
                std::tie(previous.input_generation,
                         previous.input_revision,
                         previous.ignition,
                         previous.value_status,
                         previous.last_input_status,
                         previous.last_valid_received_at))
            return inconsistent();
    }
    const bool meaningful = !projection.last_known ||
        projection.authority != Authority::Confirmed ||
        projection.last_known->generation != power.generation ||
        projection.last_known->input_generation != power.input_generation ||
        projection.last_known->ignition != power.ignition ||
        projection.last_known->value_status != power.value_status ||
        projection.last_known->last_input_status != power.last_input_status;
    projection.last_known = power;
    projection.current = power;
    projection.owner_observed_at = observed;
    projection.cache_valid_until = power.evaluated_at + 500 * ms;
    if (power.value_status == tcu::power::ValueStatus::Fresh)
        projection.cache_valid_until =
            std::min(*projection.cache_valid_until, *power.last_valid_received_at + 3000 * ms);
    projection.authority = Authority::Confirmed;
    projection.reason = "CURRENT_OWNER_ASSESSMENT";
    impl_->Changed(meaningful);
    impl_->Evaluate(observed);
    return true;
}
void VehicleDataState::PowerUnavailable(const std::string& reason, support::Deadline now) {
    auto& projection = impl_->state.ignition;
    const bool meaningful = projection.current.has_value() || projection.reason != reason ||
        projection.authority != Authority::Unconfirmed;
    projection.current.reset();
    projection.authority = Authority::Unconfirmed;
    projection.reason = reason;
    projection.cache_valid_until.reset();
    if (meaningful)
        impl_->Changed();
    impl_->Evaluate(now);
}
bool VehicleDataState::NeedsPowerRefresh(support::Deadline now) const {
    const auto& projection = impl_->state.ignition;
    return !projection.current || !projection.cache_valid_until ||
        now >= *projection.cache_valid_until;
}
void VehicleDataState::PeerDisconnected(ipc::EndpointId peer, support::Deadline now) {
    if (!peer || peer == impl_->sourcePeer) {
        impl_->state.endpoint = EndpointState::Disconnected;
        impl_->Changed();
        impl_->Evaluate(now);
    }
}
void VehicleDataState::Stop(support::Deadline now) {
    if (!impl_->state.stopping) {
        impl_->state.stopping = true;
        impl_->Changed();
        impl_->Evaluate(now);
    }
}
} // namespace tcu::vehicle::service
