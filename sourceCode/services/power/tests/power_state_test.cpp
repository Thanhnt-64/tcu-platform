#include "HostIdentity.h"
#include "PowerState.h"
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace tcu::power;
using tcu::power::service::PowerState;
namespace {
constexpr tcu::support::Deadline ms = 1000000;
void Check(bool value, const char* text) {
    if (!value)
        throw std::runtime_error(text);
}
struct Fixture {
    tcu::support::Deadline now = 1000 * ms;
    PowerState state{"boot-A", "power-A"};
    tcu::security::Peer admin{"TEST_ADMIN", "admin-A", 11}, owner{"POWER_CLIENT", "owner-A", 22};
    std::uint64_t revision = 0, operation = 0;
    CallContext Context() {
        return {"rpc-" + std::to_string(++operation), now + 1000 * ms, 1};
    }
    PowerSnapshot Snapshot() {
        return state.Snapshot(now);
    }
    void Input(Ignition ignition,
               bool valid = true,
               bool resync = false,
               const std::string& gen = "source-A") {
        const auto before = Snapshot();
        InputUpdate request;
        request.ctx = Context();
        request.power_generation = "power-A";
        request.expected_input_generation = before.input_generation;
        request.generation = gen;
        request.revision = ++revision;
        request.boot_id = "boot-A";
        request.clock_id = tcu::support::monotonicClockId;
        request.connected = true;
        request.source_present = true;
        request.source = Supply::Available;
        request.ignition_present = true;
        request.ignition_valid = valid;
        request.ignition = ignition;
        request.received_at = now;
        Check(state.Input(request, admin, now, resync || before.input_generation.empty())
                      .status.error == Error::Ok,
              "Input fixture failed");
    }
    void GateRunning() {
        GateUpdate request;
        request.ctx = Context();
        request.power_generation = "power-A";
        request.generation = "gate-A";
        request.revision = 1;
        request.boot_id = "boot-A";
        request.clock_id = tcu::support::monotonicClockId;
        request.gate = Gate::Running;
        Check(state.GateInput(request, admin, now, true).status.error == Error::Ok,
              "Gate fixture failed");
    }
    void Park() {
        GateRunning();
        Input(Ignition::On);
        now += ms;
        Input(Ignition::Off);
    }
    HoldRequest Request(const std::string& work = "work", unsigned ttl = 15000) {
        HoldRequest request;
        request.ctx = Context();
        request.operation_id = "operation-" + std::to_string(++operation);
        request.power_generation = "power-A";
        request.boot_id = "boot-A";
        request.clock_id = tcu::support::monotonicClockId;
        request.epoch_id = Snapshot().epoch_id;
        request.work_key = work;
        request.ttl_ms = ttl;
        request.not_after = now + 1000 * ms;
        return request;
    }
};
void QualityAndGeneration() {
    Fixture f;
    auto initial = f.Snapshot();
    Check(initial.supply == Supply::Unknown && initial.ignition == Ignition::Unavailable &&
              !initial.last_valid_received_at,
          "Startup fabricated signal");
    f.GateRunning();
    f.Input(Ignition::Off);
    Check(!f.Snapshot().epoch_open, "StartupOFF created budget");
    auto request = f.Request();
    Check(f.state.Acquire(request, f.owner, f.now).status.error == Error::HoldBudgetUnavailable,
          "StartupOFF must report no hold budget");
    f.Input(Ignition::On);
    f.now += ms;
    f.Input(Ignition::Off);
    const auto epoch = f.Snapshot().epoch_id;
    const auto origin = f.Snapshot().last_valid_received_at;
    f.now += 2999 * ms;
    f.Input(Ignition::Off, false);
    Check(f.Snapshot().value_status == ValueStatus::Fresh &&
              f.Snapshot().last_input_status == InputStatus::Invalid &&
              f.Snapshot().last_valid_received_at == origin,
          "Invalid input changed last-valid");
    ++f.now;
    Check(f.Snapshot().value_status == ValueStatus::Fresh, "Stale boundary rounded early");
    f.now = *origin + 3000 * ms;
    Check(f.Snapshot().value_status == ValueStatus::Stale, "Exact3000ms must be stale");
    f.Input(Ignition::Off);
    Check(f.Snapshot().epoch_id == epoch && f.Snapshot().value_status == ValueStatus::Fresh,
          "OFF recovery reset epoch");
    auto duplicate = InputUpdate{};
    duplicate.ctx = f.Context();
    duplicate.power_generation = "power-A";
    duplicate.generation = "source-A";
    duplicate.revision = f.revision;
    duplicate.boot_id = "boot-A";
    duplicate.clock_id = tcu::support::monotonicClockId;
    duplicate.ignition_present = true;
    duplicate.ignition_valid = true;
    duplicate.ignition = Ignition::On;
    duplicate.received_at = f.now;
    const auto original = f.Snapshot();
    f.state.Input(duplicate, f.admin, f.now, false);
    Check(f.Snapshot().ignition == Ignition::Off && f.Snapshot().epoch_id == original.epoch_id,
          "Duplicate revision changed ignition/epoch");
    f.Input(Ignition::Off, true, true, "source-B");
    Check(!f.Snapshot().epoch_open && f.Snapshot().epoch_id.empty(),
          "Producer replacement revived budget");
    duplicate.ctx = f.Context();
    duplicate.revision = 999;
    Check(f.state.Input(duplicate, f.admin, f.now, false).status.error == Error::StaleContext,
          "Retired input accepted");
    std::cout << "PASS Power quality/boundary/duplicate/retired-generation/startupOFF\n";
}
void HoldsAndRetries() {
    Fixture f;
    f.Park();
    auto request = f.Request();
    const auto granted = f.state.Acquire(request, f.owner, f.now);
    Check(granted.status.error == Error::Ok && granted.token_effective &&
              granted.token != granted.hold_id,
          "Hold identity/grant invalid");
    f.now += ms;
    auto repeated = f.Request();
    const auto same = f.state.Acquire(repeated, f.owner, f.now);
    Check(same.token == granted.token && same.granted_until == granted.granted_until,
          "Acquire silently extended existing work");
    auto changed = request;
    changed.ctx = f.Context();
    changed.not_after += ms;
    Check(f.state.Acquire(changed, f.owner, f.now).status.error == Error::InvalidRequest,
          "Changed immutable deadline accepted");
    auto wrong = f.Request();
    wrong.token = granted.token;
    wrong.work_key.clear();
    wrong.ttl_ms = 0;
    tcu::security::Peer other{"POWER_CLIENT", "other-owner", 33};
    Check(f.state.Release(wrong, other, f.now).status.error == Error::TokenOwnerMismatch,
          "Other owner released hold");
    ReadRequest read{f.Context()};
    f.state.DisconnectInput(read, f.admin, f.now, false);
    read.ctx = f.Context();
    f.state.DisconnectInput(read, f.admin, f.now, true);
    auto release = f.Request();
    release.token = granted.token;
    release.work_key.clear();
    release.ttl_ms = 0;
    Check(f.state.Release(release, f.owner, f.now).status.error == Error::Ok &&
              !f.Snapshot().effective_holds,
          "Source/gate outage blocked owner release");
    request.ctx = f.Context();
    auto replay = f.state.Acquire(request, f.owner, f.now);
    Check(replay.replayed && replay.status.error == Error::Ok && !replay.token_effective &&
              replay.granted_until == granted.granted_until,
          "Historical success became fresh grant");
    request.power_generation = "old-Power";
    Check(f.state.Acquire(request, f.owner, f.now).status.error == Error::StaleContext,
          "Old Power generation reached history lookup");
    std::cout
        << "PASS Power hold ownership/immutable retry/release during outage/no resurrection\n";
}
void ResyncFences() {
    Fixture f;
    f.Park();
    const auto before = f.Snapshot();
    f.state.DisconnectInput({f.Context()}, f.admin, f.now, true);
    GateUpdate gate;
    gate.ctx = f.Context();
    gate.power_generation = "power-A";
    gate.expected_gate_generation = gate.generation = "gate-A";
    gate.revision = 1;
    gate.boot_id = "boot-A";
    gate.clock_id = tcu::support::monotonicClockId;
    gate.gate = Gate::Running;
    Check(f.state.GateInput(gate, f.admin, f.now, true).status.error == Error::Ok &&
              f.Snapshot().gate == Gate::Running,
          "Current same-generation gate resync did not restore authority");
    gate.ctx = f.Context();
    gate.revision = 2;
    gate.gate = Gate::Stopping;
    Check(f.state.GateInput(gate, f.admin, f.now, false).status.error == Error::Ok,
          "Stop gate failed");
    f.state.DisconnectInput({f.Context()}, f.admin, f.now, true);
    gate.ctx = f.Context();
    gate.revision = 1;
    gate.gate = Gate::Running;
    Check(f.state.GateInput(gate, f.admin, f.now, true).status.error == Error::StaleContext &&
              f.Snapshot().gate == Gate::Unknown,
          "Old resync restored retired gate facts");
    f.state.DisconnectInput({f.Context()}, f.admin, f.now, false);
    InputUpdate input;
    input.ctx = f.Context();
    input.power_generation = "power-A";
    input.expected_input_generation = input.generation = "source-A";
    input.revision = 1;
    input.boot_id = "boot-A";
    input.clock_id = tcu::support::monotonicClockId;
    input.connected = true;
    input.source_present = true;
    input.source = Supply::Available;
    input.ignition_present = true;
    input.ignition_valid = true;
    input.ignition = Ignition::On;
    input.received_at = f.now;
    Check(f.state.Input(input, f.admin, f.now, true).status.error == Error::StaleContext &&
              !f.Snapshot().input_connected,
          "Obsolete input resync restored authority");
    input.ctx = f.Context();
    input.revision = before.input_revision;
    input.ignition = Ignition::Off;
    input.received_at = before.last_valid_received_at;
    Check(f.state.Input(input, f.admin, f.now, true).status.error == Error::Ok &&
              f.Snapshot().input_connected &&
              f.Snapshot().last_valid_received_at == before.last_valid_received_at &&
              f.Snapshot().epoch_id == before.epoch_id,
          "Current resync changed last-valid/epoch");
    std::cout << "PASS Power current-snapshot resync preserves origin; obsolete resync cannot "
                 "restore authority\n";
}
void CapacityAndEpoch() {
    Fixture f;
    f.Park();
    std::vector<HoldResult> grants;
    for (unsigned owner = 0; owner < 4; ++owner) {
        tcu::security::Peer peer{"POWER_CLIENT", "owner-" + std::to_string(owner), 100 + owner};
        for (unsigned work = 0; work < 8; ++work) {
            auto r = f.Request("work-" + std::to_string(work));
            auto result = f.state.Acquire(r, peer, f.now);
            Check(result.status.error == Error::Ok, "Expected32 grants");
            grants.push_back(result);
        }
    }
    Check(f.Snapshot().effective_holds == 32, "Global hold count wrong");
    auto overflow = f.Request("overflow");
    Check(f.state.Acquire(overflow, f.owner, f.now).status.error == Error::ResourceExhausted,
          "33rd hold admitted");
    Fixture cache;
    cache.Park();
    auto first = cache.Request();
    auto initial = cache.state.Acquire(first, cache.owner, cache.now);
    Check(initial.status.error == Error::Ok, "Cache initial grant failed");
    for (unsigned i = 1; i < 256; ++i) {
        auto r = cache.Request();
        Check(cache.state.Acquire(r, cache.owner, cache.now).status.error == Error::Ok,
              "History fill failed");
    }
    auto release = cache.Request();
    release.token = initial.token;
    release.ttl_ms = 0;
    release.work_key.clear();
    Check(cache.state.Release(release, cache.owner, cache.now).status.error ==
              Error::ResourceExhausted,
          "Full result cache admitted mutation");
    Check(cache.Snapshot().effective_holds == 1, "Rejected release changed hold");
    cache.now = *initial.granted_until;
    Check(!cache.Snapshot().effective_holds, "TTL needs callback to expire");
    cache.now += 120001 * ms;
    first.ctx = cache.Context();
    Check(cache.state.Acquire(first, cache.owner, cache.now).status.error ==
              Error::AdmissionExpired,
          "Expired original envelope was replayed after cache eviction");
    Fixture epoch;
    epoch.Park();
    const auto end = *epoch.Snapshot().epoch_ends_at;
    epoch.now = end - 100 * ms;
    epoch.Input(Ignition::Off);
    auto final = epoch.Request();
    const auto clamped = epoch.state.Acquire(final, epoch.owner, epoch.now);
    Check(clamped.status.error == Error::Ok && clamped.granted_until == end,
          "Grant exceeded epoch end");
    epoch.now = end;
    epoch.Input(Ignition::Off);
    Check(!epoch.Snapshot().epoch_open && !epoch.Snapshot().effective_holds,
          "Epoch end not enforced");
    auto late = epoch.Request("new");
    Check(epoch.state.Acquire(late, epoch.owner, epoch.now).status.error ==
              Error::HoldBudgetUnavailable,
          "OFF repeated refilled parking budget");
    std::cout << "PASS Power32/8hold caps/256receipts/120s eviction/15s TTL/60s epoch\n";
}
} // namespace
int main() {
    try {
        QualityAndGeneration();
        HoldsAndRetries();
        ResyncFences();
        CapacityAndEpoch();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << e.what() << '\n';
        return 1;
    }
}
