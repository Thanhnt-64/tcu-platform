#include "ConnectivityState.h"
#include "HostIdentity.h"
#include <iostream>
#include <stdexcept>
using namespace tcu::connectivity;
using namespace tcu::connectivity::service;
namespace {
constexpr tcu::support::Deadline ms = 1000000;
void Check(bool value, const char* detail) {
    if (!value)
        throw std::runtime_error(detail);
}
struct Fixture {
    tcu::support::Deadline now = 1000 * ms;
    ConnectivityState state{"boot-A", "network-A"};
    tcu::ipccontext::Peer admin{"admin-A", 11};
    std::uint64_t calls = 0, round = 0;
    CallContext Context() {
        return {"rpc-" + std::to_string(++calls), now + 1000 * ms, 1};
    }
    NetworkSnapshot Snapshot() {
        return state.Snapshot(now);
    }
    Fixture() {
        NetworkInspection inspect;
        inspect.ready = true;
        inspect.reason = "POLICY_FIXTURE";
        inspect.fingerprint = "fixture-fingerprint";
        state.Inspection(inspect, now);
    }
    void GateRunning() {
        GateUpdate gate;
        gate.ctx = Context();
        gate.owner_generation = "network-A";
        gate.generation = "gate-A";
        gate.revision = 1;
        gate.boot_id = "boot-A";
        gate.clock_id = tcu::support::monotonicClockId;
        gate.gate = Gate::Running;
        Check(state.GateInput(gate, admin, now, true).status.error == Error::Ok,
              "Gate setup failed");
    }
    void Up(Path path) {
        FixturePath request;
        request.ctx = Context();
        request.path = path;
        request.link_up = request.address_ready = request.route_ready = true;
        Check(state.FixtureSetPath(request, admin, now).status.error == Error::Ok,
              "Path setup failed");
    }
    FixtureRound Evidence(Path path, bool a = true, bool b = true) {
        auto snap = Snapshot();
        FixtureRound value;
        value.ctx = Context();
        value.owner_generation = "network-A";
        value.path = path;
        value.round_id = ++round;
        value.candidate_revision =
            path == Path::Wifi ? snap.wifi.candidate_revision : snap.cellular.candidate_revision;
        value.scheduled_at = now;
        value.completed_at = now;
        value.target_a_success = a;
        value.target_b_success = b;
        return value;
    }
    void Round(Path path, bool a = true, bool b = true) {
        auto value = Evidence(path, a, b);
        Check(state.FixtureCompleteRound(value, admin, now).status.error == Error::Ok,
              "Round fixture rejected");
    }
    void SimulateRoute() {
        auto decision = state.NextRoute(now);
        Check(decision.has_value(), "Expected route decision");
        RouteOutcome outcome;
        outcome.simulated = true;
        outcome.actual = decision->candidate;
        outcome.reason = "SIMULATED";
        state.RouteCompleted(*decision, outcome, now);
    }
    OverrideRequest Override(Path target, unsigned ttl = 1000) {
        auto snap = Snapshot();
        OverrideRequest request;
        request.ctx = Context();
        request.operation_id = "operation-" + std::to_string(++calls);
        request.owner_generation = "network-A";
        request.boot_id = "boot-A";
        request.clock_id = tcu::support::monotonicClockId;
        request.expected_revision = snap.override_revision;
        request.target = target;
        request.expires_at = now + ttl * ms;
        request.not_after = now + 1000 * ms;
        return request;
    }
};
void HealthAndNoFakeRoute() {
    Fixture f;
    Check(f.Snapshot().selected == Path::Unknown && !f.Snapshot().network_available,
          "Startup fabricated network");
    f.Up(Path::Wifi);
    f.Up(Path::Cellular);
    f.Round(Path::Wifi, true, false);
    f.Round(Path::Cellular);
    Check(f.Snapshot().selected == Path::Wifi && !f.state.NextRoute(f.now),
          "GateUNKNOWN allowed mutation");
    f.GateRunning();
    f.SimulateRoute();
    Check(f.Snapshot().route_state == RouteState::Simulated &&
              f.Snapshot().simulated_effective == Path::Wifi &&
              f.Snapshot().verified_effective == Path::Unknown && !f.Snapshot().network_available &&
              !f.Snapshot().parent_timing_proven,
          "Policy fixture fabricated Linux effect/proof");
    for (unsigned index = 1; index <= 3; ++index) {
        f.now += 1000 * ms;
        f.Round(Path::Wifi, false, false);
        f.Round(Path::Cellular);
        Check(f.Snapshot().selected == (index < 3 ? Path::Wifi : Path::Cellular),
              "Three all-fail threshold wrong");
    }
    f.SimulateRoute();
    const auto latest = f.Snapshot();
    f.now = *latest.cellular.evidence_valid_until;
    Check(f.Snapshot().cellular.health == Health::Unknown &&
              f.Snapshot().cellular.failure_streak == 0 && !f.Snapshot().cellular.stable_since,
          "Missing slot kept healthy/stability");
    auto late = f.Evidence(Path::Cellular);
    late.scheduled_at = f.now - 2000 * ms;
    late.completed_at = late.scheduled_at + 100 * ms;
    Check(f.state.FixtureCompleteRound(late, f.admin, f.now).status.error == Error::StaleContext,
          "Late old result refreshed evidence");
    std::cout << "PASS Connectivity independent targets/3rounds/expiry/missing slots/no fake Linux "
                 "proof\n";
}
void RecoveryAndRevisionFence() {
    Fixture f;
    f.GateRunning();
    f.Up(Path::Wifi);
    f.Up(Path::Cellular);
    f.Round(Path::Cellular);
    f.SimulateRoute();
    const auto start = f.now;
    for (unsigned seconds = 1; seconds < 30; ++seconds) {
        f.now = start + seconds * 1000 * ms;
        f.Round(Path::Wifi);
        f.Round(Path::Cellular);
        Check(f.Snapshot().selected == Path::Cellular, "Preferred path preempted before30s");
    }
    // The first Wi-Fi success occurred at start+1s, so31s is the boundary.
    f.now = start + 30000 * ms;
    f.Round(Path::Wifi);
    f.Round(Path::Cellular);
    Check(f.Snapshot().selected == Path::Cellular, "Recovery stable interval off by one round");
    f.now = start + 31000 * ms;
    f.Round(Path::Wifi);
    f.Round(Path::Cellular);
    Check(f.Snapshot().selected == Path::Wifi,
          "Preferred path failed to preempt after30s continuous evidence");
    auto decision = f.state.NextRoute(f.now);
    Check(decision && f.state.DecisionCurrent(*decision, f.now), "Expected fenced route plan");
    auto override = f.Override(Path::Cellular);
    Check(f.state.SetOverride(override, f.admin, f.now).status.error == Error::Ok,
          "Override failed");
    Check(!f.state.DecisionCurrent(*decision, f.now),
          "Changed override revision left old decision valid");
    RouteOutcome noEffect;
    noEffect.reason = "FENCE_CHANGED";
    f.state.RouteCompleted(*decision, noEffect, f.now);
    auto stale = f.Evidence(Path::Wifi);
    FixturePath down;
    down.ctx = f.Context();
    down.path = Path::Wifi;
    f.state.FixtureSetPath(down, f.admin, f.now);
    f.Up(Path::Wifi);
    Check(f.state.FixtureCompleteRound(stale, f.admin, f.now).status.error == Error::StaleContext,
          "Retired candidate generation accepted");
    std::cout << "PASS Connectivity30s recovery/override and candidate fences\n";
}
void Overrides() {
    Fixture f;
    f.GateRunning();
    f.Up(Path::Wifi);
    f.Up(Path::Cellular);
    f.Round(Path::Wifi);
    f.Round(Path::Cellular);
    f.SimulateRoute();
    auto request = f.Override(Path::Cellular, 500);
    const auto first = f.state.SetOverride(request, f.admin, f.now);
    Check(first.status.error == Error::Ok && first.currently_active, "Override not installed");
    f.now += 100 * ms;
    request.ctx = f.Context();
    const auto replay = f.state.SetOverride(request, f.admin, f.now);
    Check(replay.replayed && replay.expires_at == first.expires_at,
          "Retry extended override expiry");
    auto changed = request;
    changed.expires_at += ms;
    Check(f.state.SetOverride(changed, f.admin, f.now).status.error == Error::Conflict,
          "Changed immutable override accepted");
    f.now = *first.expires_at;
    Check(f.Snapshot().override_target == Path::None, "Override did not expire exactly");
    request.ctx = f.Context();
    const auto historical = f.state.SetOverride(request, f.admin, f.now);
    Check(historical.replayed && historical.status.error == Error::Ok &&
              !historical.currently_active,
          "Historical override resurrected");
    tcu::ipccontext::Peer reader{"reader", 22};
    auto denied = f.Override(Path::Wifi);
    denied.owner_generation = "old-provider";
    Check(f.state.SetOverride(denied, reader, f.now).status.error == Error::StaleContext,
          "Old provider context mutated override");
    PreferenceRequest preference;
    preference.ctx = f.Context();
    preference.preference = Preference::CellularFirst;
    Check(f.state.PreferenceChange(preference, f.admin, f.now).status.error ==
                  Error::DependencyUnavailable &&
              f.Snapshot().preference == Preference::WifiFirst,
          "Preference bypassed ConfigMgr");
    Fixture full;
    full.GateRunning();
    full.Up(Path::Wifi);
    full.Round(Path::Wifi);
    for (unsigned i = 0; i < 16; ++i) {
        auto set = full.Override(Path::Wifi);
        Check(full.state.SetOverride(set, full.admin, full.now).status.error == Error::Ok,
              "Receipt fill failed");
    }
    auto extra = full.Override(Path::Wifi);
    Check(full.state.SetOverride(extra, full.admin, full.now).status.error ==
              Error::ResourceExhausted,
          "17th retained receipt admitted");
    std::cout
        << "PASS Connectivity immutable overrides/CAS/expiry/16receipt cap/no Config bypass\n";
}
void GateResync() {
    Fixture f;
    f.GateRunning();
    f.state.ControlUnavailable(f.now);
    GateUpdate gate;
    gate.ctx = f.Context();
    gate.owner_generation = "network-A";
    gate.expected_gate_generation = gate.generation = "gate-A";
    gate.revision = 1;
    gate.boot_id = "boot-A";
    gate.clock_id = tcu::support::monotonicClockId;
    gate.gate = Gate::Running;
    Check(f.state.GateInput(gate, f.admin, f.now, true).status.error == Error::Ok &&
              f.Snapshot().gate == Gate::Running,
          "Current gate snapshot did not restore Connectivity authority");
    gate.ctx = f.Context();
    gate.revision = 2;
    gate.gate = Gate::Stopping;
    f.state.GateInput(gate, f.admin, f.now, false);
    f.state.ControlUnavailable(f.now);
    gate.ctx = f.Context();
    gate.revision = 1;
    gate.gate = Gate::Running;
    Check(f.state.GateInput(gate, f.admin, f.now, true).status.error == Error::StaleContext &&
              f.Snapshot().gate == Gate::Unknown,
          "Old RUNNING resync reopened stop gate");
    std::cout << "PASS Connectivity current/obsolete gate resync fencing\n";
}
void EffectTimingAndUncertainty() {
    Fixture f;
    f.GateRunning();
    f.Up(Path::Wifi);
    f.Round(Path::Wifi);
    auto decision = f.state.NextRoute(f.now);
    Check(decision.has_value(), "Route plan absent");
    RouteOutcome unknown;
    unknown.uncertain = true;
    unknown.effect_not_before = f.now;
    unknown.reason = "ACK_LOST";
    f.state.RouteCompleted(*decision, unknown, f.now + 100 * ms);
    Check(!f.state.NextRoute(f.now + 200 * ms), "Unknown kernel outcome was blindly replayed");
    RouteOutcome actual;
    actual.verified = true;
    actual.actual = Path::Wifi;
    actual.effect_not_before = f.now;
    actual.observed_at = f.now + 600 * ms;
    actual.verified_at = f.now + 650 * ms;
    actual.fingerprint = "owned-route";
    actual.reason = "LATE_VERIFIED";
    f.state.RouteCompleted(*decision, actual, f.now + 650 * ms);
    auto snapshot = f.state.Snapshot(f.now + 650 * ms);
    Check(snapshot.verified_effective == Path::Wifi && snapshot.timing_profile_missed &&
              !snapshot.parent_timing_proven && snapshot.network_generation == 1,
          "Late verify reset effect clock or hid actual route");
    auto bytes = EncodeSnapshot(snapshot);
    auto decoded = DecodeSnapshot(bytes);
    Check(decoded.network_generation == 1 && decoded.effect_not_before_at == f.now,
          "Typed timing snapshot mismatch");
    f.state.ControlUnavailable(f.now);
    Check(!f.state.NextRoute(f.now), "Gate loss allowed new route write");
    f.state.Stop(f.now);
    ReadRequest read{f.Context()};
    Check(f.state.Read(read, f.admin, f.now).snapshot.stopping, "Stop status lost");
    std::cout << "PASS Connectivity uncertain-write latch/original effect bound/late proof/stop\n";
}
} // namespace
int main() {
    try {
        HealthAndNoFakeRoute();
        RecoveryAndRevisionFence();
        Overrides();
        GateResync();
        EffectTimingAndUncertainty();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
