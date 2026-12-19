#include "BinderAuth.h"
#include "HostIdentity.h"
#include "Log.h"
#include "services/connectivity/interface/IConnectivityMgr.h"
#include "services/power/interface/IPowerMgr.h"
#include "services/vehicle-data/interface/IVehicleDataMgr.h"
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <future>
#include <iostream>
#include <map>
#include <mutex>
#include <set>
#include <stdexcept>
#include <thread>

namespace {
namespace p = tcu::power;
namespace n = tcu::connectivity;
namespace v = tcu::vehicle;
using tcu::support::NowNs;
constexpr tcu::support::Deadline ms = 1000000;
void Check(bool value, const char* message) {
    if (!value)
        throw std::runtime_error(message);
}
template <class Ctx> Ctx Context() {
    return {tcu::support::Uuid(), NowNs() + 1000 * ms, 1};
}
class Client {
  public:
    ipc::rpc::Process process{16, false};
    ipc::rpc::Binder binder{process};
    explicit Client(unsigned short port) {
        process.start(port, 0x1f11, "tcu.core.cli." + tcu::support::Uuid());
    }
    ~Client() {
        process.stop();
    }
    p::PowerMgrProxy Power() {
        return binder.getService<p::PowerMgrApi>();
    }
    p::PowerFixtureProxy PowerFixture() {
        return binder.getService<p::PowerFixtureApi>();
    }
    n::ConnectivityMgrProxy Network() {
        return binder.getService<n::ConnectivityMgrApi>();
    }
    n::ConnectivityFixtureProxy NetworkFixture() {
        return binder.getService<n::ConnectivityFixtureApi>();
    }
    v::VehicleDataMgrProxy Vehicle() {
        return binder.getService<v::VehicleDataMgrApi>();
    }
    v::VehicleDataFixtureProxy VehicleFixture() {
        return binder.getService<v::VehicleDataFixtureApi>();
    }
    p::PowerSnapshot PowerSnapshot() {
        auto result = Power().GetPowerContext({Context<p::CallContext>()});
        Check(result.status.error == p::Error::Ok, "Power read rejected");
        return result.snapshot;
    }
    n::NetworkSnapshot NetworkSnapshot() {
        auto result = Network().GetNetworkStatus({Context<n::CallContext>()});
        Check(result.status.error == n::Error::Ok, "Network read rejected");
        return result.snapshot;
    }
    v::VehicleSnapshot VehicleSnapshot() {
        auto result = Vehicle().ReadSnapshot({Context<v::CallContext>()});
        Check(result.status.error == v::Error::Ok, "Vehicle read rejected");
        return result.snapshot;
    }
};
class LiveFixture {
    Client& client_;
    std::atomic<bool> stopping_{false};
    std::thread thread_;
    std::string inputGeneration_ = tcu::support::Uuid(), gateGeneration_ = tcu::support::Uuid(),
                sourceGeneration_ = tcu::support::Uuid();
    std::uint64_t inputRevision_ = 0, sequence_ = 0, round_ = 0;
    std::mutex ingress_;
    std::atomic<unsigned> speed_{6000};
    void PowerInput(p::Ignition ignition, bool resync) {
        const auto current = client_.PowerSnapshot();
        p::InputUpdate request;
        request.ctx = Context<p::CallContext>();
        request.power_generation = current.generation;
        request.expected_input_generation = current.input_generation;
        request.generation = inputGeneration_;
        request.revision = ++inputRevision_;
        request.boot_id = current.boot_id;
        request.clock_id = current.clock_id;
        request.connected = true;
        request.source_present = true;
        request.source = p::Supply::Available;
        request.ignition_present = true;
        request.ignition_valid = true;
        request.ignition = ignition;
        const auto result = resync ? client_.PowerFixture().ResyncInput(request)
                                   : client_.PowerFixture().PushInput(request);
        Check(result.status.error == p::Error::Ok, "Power fixture input failed");
    }
    void Frames(bool includeFuel = true) {
        std::lock_guard<std::mutex> lock(ingress_);
        for (unsigned id : {0x321U, 0x322U}) {
            if (id == 0x322 && !includeFuel)
                continue;
            const auto raw = id == 0x321 ? speed_.load() : 5000U;
            v::FrameRequest frame;
            frame.ctx = Context<v::CallContext>();
            frame.generation = sourceGeneration_;
            frame.sequence = ++sequence_;
            frame.can_id = id;
            frame.dlc = 8;
            frame.data.assign(8, 0);
            frame.data[0] =
                id == 0x321 ? static_cast<std::uint8_t>(raw) : static_cast<std::uint8_t>(raw >> 8);
            frame.data[1] =
                id == 0x321 ? static_cast<std::uint8_t>(raw >> 8) : static_cast<std::uint8_t>(raw);
            Check(client_.VehicleFixture().InjectFrame(frame).status.error == v::Error::Ok,
                  "Vehicle fixture frame rejected");
        }
    }
    void Rounds(tcu::support::Deadline scheduled) {
        auto current = client_.NetworkSnapshot();
        round_ = std::max({round_, current.wifi.round_id, current.cellular.round_id});
        for (auto path : {n::Path::Wifi, n::Path::Cellular}) {
            const auto& pathState = path == n::Path::Wifi ? current.wifi : current.cellular;
            if (!pathState.link_up || !pathState.address_ready || !pathState.route_ready)
                continue;
            n::FixtureRound round;
            round.ctx = Context<n::CallContext>();
            round.owner_generation = current.generation;
            round.path = path;
            round.round_id = ++round_;
            round.candidate_revision = path == n::Path::Wifi ? current.wifi.candidate_revision
                                                             : current.cellular.candidate_revision;
            round.scheduled_at = scheduled;
            round.completed_at = NowNs();
            round.target_a_success = true;
            round.target_b_success = true;
            Check(client_.NetworkFixture().CompleteRound(round).status.error == n::Error::Ok,
                  "Network fixture round rejected");
        }
    }

  public:
    explicit LiveFixture(Client& client) : client_(client) {
        PowerInput(p::Ignition::On, true);
        PowerInput(p::Ignition::Off, false);
        auto power = client_.PowerSnapshot();
        p::GateUpdate pg;
        pg.ctx = Context<p::CallContext>();
        pg.power_generation = power.generation;
        pg.expected_gate_generation = power.gate_generation;
        pg.generation = gateGeneration_;
        pg.revision = 1;
        pg.boot_id = power.boot_id;
        pg.clock_id = power.clock_id;
        pg.gate = p::Gate::Running;
        Check(client_.PowerFixture().ResyncGate(pg).status.error == p::Error::Ok,
              "Power gate fixture rejected");
        const auto vehicle = client_.VehicleSnapshot();
        v::SourceUpdate source;
        source.ctx = Context<v::CallContext>();
        source.expected_generation = vehicle.source_generation;
        source.generation = sourceGeneration_;
        source.connected = true;
        Check(client_.VehicleFixture().SetSource(source).status.error == v::Error::Ok,
              "CAN source fixture rejected");
        Frames();
        const auto network = client_.NetworkSnapshot();
        n::GateUpdate ng;
        ng.ctx = Context<n::CallContext>();
        ng.owner_generation = network.generation;
        ng.expected_gate_generation = network.gate_generation;
        ng.generation = gateGeneration_;
        ng.revision = 1;
        ng.boot_id = network.boot_id;
        ng.clock_id = network.clock_id;
        ng.gate = n::Gate::Running;
        Check(client_.NetworkFixture().ResyncGate(ng).status.error == n::Error::Ok,
              "Network gate fixture rejected");
        for (auto path : {n::Path::Wifi, n::Path::Cellular}) {
            n::FixturePath link;
            link.ctx = Context<n::CallContext>();
            link.path = path;
            link.link_up = link.address_ready = link.route_ready = true;
            Check(client_.NetworkFixture().SetPath(link).status.error == n::Error::Ok,
                  "Network path fixture rejected");
        }
        const auto firstRound = NowNs();
        Rounds(firstRound);
        thread_ = std::thread([this, firstRound] {
            auto nextInput = NowNs() + 1000 * ms, nextRound = firstRound + 1000 * ms;
            auto nextFuel = NowNs() + 1000 * ms, nextFrame = NowNs();
            while (!stopping_) {
                try {
                    const auto now = NowNs();
                    const bool fuel = now >= nextFuel;
                    Frames(fuel);
                    if (fuel)
                        nextFuel += 1000 * ms;
                    if (now >= nextInput) {
                        PowerInput(p::Ignition::Off, false);
                        nextInput = now + 1000 * ms;
                    }
                    if (now >= nextRound) {
                        Rounds(nextRound);
                        nextRound += 1000 * ms;
                        if (now >= nextRound + 500 * ms)
                            nextRound = now + 1000 * ms;
                    }
                } catch (const std::exception&) {
                    stopping_ = true;
                    break;
                }
                nextFrame += 100 * ms;
                const auto remaining = nextFrame - NowNs();
                if (remaining > 0)
                    std::this_thread::sleep_for(std::chrono::nanoseconds(remaining));
                else
                    nextFrame = NowNs();
            }
        });
    }
    ~LiveFixture() {
        stopping_ = true;
        if (thread_.joinable())
            thread_.join();
    }
    void SetSpeed(unsigned centi) {
        speed_ = centi;
        Frames(false);
    }
    bool Healthy() const {
        return !stopping_;
    }
};
struct Records {
    std::mutex mutex;
    std::condition_variable changed;
    std::set<std::string> allowed;
    std::map<std::string, std::uint64_t> revisions;
    std::map<std::string, double> speeds;
    unsigned count = 0;
    bool badOrder = false;
    void Track(const std::string& id, std::uint64_t initial) {
        std::lock_guard<std::mutex> lock(mutex);
        allowed.insert(id);
        revisions[id] = initial;
    }
    bool Accept(const std::string& id, std::uint64_t revision) {
        if (!allowed.count(id))
            return false;
        if (revision <= revisions[id]) {
            badOrder = true;
            return false;
        }
        revisions[id] = revision;
        ++count;
        changed.notify_all();
        return true;
    }
};
class PowerListener final : public p::IPowerListener {
    std::shared_ptr<Records> records_;

  public:
    explicit PowerListener(std::shared_ptr<Records> value) : records_(std::move(value)) {
    }
    p::Ack OnChanged(const p::Change& event) override {
        p::Ack result;
        result.status.request_id = event.ctx.request_id;
        if (tcu::security::CurrentCaller().role != "POWER_SERVICE") {
            result.status.error = p::Error::AuthDenied;
            return result;
        }
        std::lock_guard<std::mutex> lock(records_->mutex);
        if (!records_->Accept(event.subscription_id, event.snapshot.revision))
            result.status.error = p::Error::ResyncRequired;
        return result;
    }
};
class NetworkListener final : public n::IConnectivityListener {
    std::shared_ptr<Records> records_;

  public:
    explicit NetworkListener(std::shared_ptr<Records> value) : records_(std::move(value)) {
    }
    n::Ack OnChanged(const n::Change& event) override {
        n::Ack result;
        result.status.request_id = event.ctx.request_id;
        if (tcu::security::CurrentCaller().role != "CONNECTIVITY_SERVICE") {
            result.status.error = n::Error::AuthDenied;
            return result;
        }
        std::lock_guard<std::mutex> lock(records_->mutex);
        if (!records_->Accept(event.subscription_id, event.snapshot.revision))
            result.status.error = n::Error::ResyncRequired;
        return result;
    }
};
class VehicleListener final : public v::IVehicleDataListener {
    std::shared_ptr<Records> records_;

  public:
    std::atomic<bool> pause{false};
    explicit VehicleListener(std::shared_ptr<Records> value) : records_(std::move(value)) {
    }
    v::Ack OnChanged(const v::Change& event) override {
        v::Ack result;
        result.status.request_id = event.ctx.request_id;
        if (tcu::security::CurrentCaller().role != "VEHICLE_SERVICE") {
            result.status.error = v::Error::AuthDenied;
            return result;
        }
        if (pause)
            std::this_thread::sleep_for(std::chrono::milliseconds(120));
        std::lock_guard<std::mutex> lock(records_->mutex);
        if (!records_->Accept(event.subscription_id, event.snapshot.revision))
            result.status.error = v::Error::ResyncRequired;
        if (event.snapshot.speed.value)
            records_->speeds[event.subscription_id] = *event.snapshot.speed.value;
        records_->changed.notify_all();
        return result;
    }
};
void Status(Client& client) {
    const auto power = client.PowerSnapshot();
    const auto vehicle = client.VehicleSnapshot();
    const auto net = client.NetworkSnapshot();
    std::cout << "power.generation=" << power.generation
              << "\npower.ignition=" << static_cast<unsigned>(power.ignition)
              << "\npower.quality=" << static_cast<unsigned>(power.value_status)
              << "\npower.input_connected=" << power.input_connected
              << "\npower.holds=" << power.effective_holds
              << "\npower.idle_eligible=" << power.idle_eligible << '\n';
    std::cout << "vehicle.generation=" << vehicle.generation << "\nvehicle.speed="
              << (vehicle.speed.value ? std::to_string(*vehicle.speed.value) : "UNAVAILABLE")
              << "\nvehicle.fuel="
              << (vehicle.fuel.value ? std::to_string(*vehicle.fuel.value) : "UNAVAILABLE")
              << "\nvehicle.ignition_authority="
              << static_cast<unsigned>(vehicle.ignition.authority) << '\n';
    std::cout << "network.generation=" << net.generation
              << "\nnetwork.selected=" << static_cast<unsigned>(net.selected)
              << "\nnetwork.verified=" << static_cast<unsigned>(net.verified_effective)
              << "\nnetwork.simulated=" << static_cast<unsigned>(net.simulated_effective)
              << "\nnetwork.available=" << net.network_available << "\nnetwork.ready=" << net.ready
              << "\nnetwork.reason=" << net.reason << '\n';
}
void WifiLink(Client& client, bool up) {
    n::FixturePath request;
    request.ctx = Context<n::CallContext>();
    request.path = n::Path::Wifi;
    request.link_up = request.address_ready = request.route_ready = up;
    const auto result = client.NetworkFixture().SetPath(request);
    Check(result.status.error == n::Error::Ok, "WiFi fixture change rejected");
    std::cout << "PASS WiFi fixture link " << (up ? "UP" : "DOWN") << '\n';
}
void NetworkStatus(Client& client) {
    const auto net = client.NetworkSnapshot();
    std::cout << "network.generation=" << net.generation
              << "\nnetwork.selected=" << static_cast<unsigned>(net.selected)
              << "\nnetwork.verified=" << static_cast<unsigned>(net.verified_effective)
              << "\nnetwork.available=" << net.network_available << "\nnetwork.ready=" << net.ready
              << "\nnetwork.reason=" << net.reason << "\nnetwork.interface=" << net.interface_name
              << "\nnetwork.source=" << net.source_address
              << "\nnetwork.fingerprint=" << net.route_fingerprint
              << "\nnetwork.timing_missed=" << net.timing_profile_missed
              << "\nnetwork.timing_proven=" << net.parent_timing_proven << '\n';
}
void NetworkGate(Client& client) {
    const auto net = client.NetworkSnapshot();
    n::GateUpdate gate;
    gate.ctx = Context<n::CallContext>();
    gate.owner_generation = net.generation;
    gate.expected_gate_generation = net.gate_generation;
    gate.generation = tcu::support::Uuid();
    gate.revision = 1;
    gate.boot_id = net.boot_id;
    gate.clock_id = net.clock_id;
    gate.gate = n::Gate::Running;
    Check(client.NetworkFixture().ResyncGate(gate).status.error == n::Error::Ok,
          "Network lifecycle fixture failed");
}
void VehicleStatus(Client& client) {
    const auto vehicle = client.VehicleSnapshot();
    std::cout << "vehicle.generation=" << vehicle.generation << "\nvehicle.speed="
              << (vehicle.speed.value ? std::to_string(*vehicle.speed.value) : "UNAVAILABLE")
              << "\nvehicle.ignition_authority="
              << static_cast<unsigned>(vehicle.ignition.authority)
              << "\nvehicle.ignition_current=" << vehicle.ignition.current.has_value()
              << "\nvehicle.ignition_history=" << vehicle.ignition.last_known.has_value()
              << "\nvehicle.ignition_reason=" << vehicle.ignition.reason << '\n';
}
void TestReadOnly(Client& client) {
    Status(client);
    const auto p = client.PowerFixture().InputDisconnected({Context<p::CallContext>()});
    Check(p.status.error == p::Error::AuthDenied, "Read role changed Power input");
    v::SourceUpdate source;
    source.ctx = Context<v::CallContext>();
    source.generation = "unauthorized";
    source.connected = true;
    Check(client.VehicleFixture().SetSource(source).status.error == v::Error::AuthDenied,
          "Read role changed CAN source");
    n::FixturePath path;
    path.ctx = Context<n::CallContext>();
    path.path = n::Path::Wifi;
    Check(client.NetworkFixture().SetPath(path).status.error == n::Error::AuthDenied,
          "Read role changed network layer");
    p::ReadRequest unsupported{Context<p::CallContext>()};
    unsupported.ctx.schema = 99;
    Check(client.Power().GetPowerContext(unsupported).status.error == p::Error::UnsupportedVersion,
          "Unsupported schema accepted");
    std::cout << "PASS native three-service reads / fixture role separation / unsupported schema\n";
}
void TestOwner(Client& client, bool leave) {
    auto snapshot = client.PowerSnapshot();
    Check(snapshot.input_connected && snapshot.ignition == p::Ignition::Off &&
              !snapshot.epoch_id.empty(),
          "Live parked fixture required");
    p::HoldRequest request;
    request.ctx = Context<p::CallContext>();
    request.operation_id = tcu::support::Uuid();
    request.power_generation = snapshot.generation;
    request.boot_id = snapshot.boot_id;
    request.clock_id = snapshot.clock_id;
    request.epoch_id = snapshot.epoch_id;
    request.work_key = "native-owner-work";
    request.ttl_ms = 500;
    request.not_after = NowNs() + 1000 * ms;
    const auto first = client.Power().AcquireHold(request);
    Check(first.status.error == p::Error::Ok && first.token_effective && first.granted_until,
          "Native hold grant failed");
    if (leave) {
        std::cout << "PASS native owner disconnect leaves bounded hold expiry\n";
        return;
    }
    request.ctx = Context<p::CallContext>();
    const auto replay = client.Power().AcquireHold(request);
    Check(replay.status.error == p::Error::Ok && replay.replayed && replay.token == first.token &&
              replay.granted_until == first.granted_until,
          "Native retry duplicated/extended hold");
    std::this_thread::sleep_until(std::chrono::steady_clock::time_point(
        std::chrono::nanoseconds(*first.granted_until + 30 * ms)));
    request.ctx = Context<p::CallContext>();
    const auto expired = client.Power().AcquireHold(request);
    Check(expired.replayed && expired.status.error == p::Error::Ok && !expired.token_effective,
          "Native historical grant resurrected");
    auto valid = request;
    valid.ctx = Context<p::CallContext>();
    valid.operation_id = tcu::support::Uuid();
    valid.work_key = "concurrent";
    valid.not_after = NowNs() + 1000 * ms;
    auto other = valid;
    other.ctx = Context<p::CallContext>();
    auto a = std::async(std::launch::async, [&] { return client.Power().AcquireHold(valid); });
    auto b = std::async(std::launch::async, [&] { return client.Power().AcquireHold(other); });
    auto one = a.get(), two = b.get();
    Check(one.status.error == p::Error::Ok && two.status.error == p::Error::Ok &&
              one.token == two.token && one.replayed != two.replayed,
          "Concurrent same-ID requests not linearized");
    auto release = valid;
    release.ctx = Context<p::CallContext>();
    release.operation_id = tcu::support::Uuid();
    release.token = one.token;
    release.work_key.clear();
    release.ttl_ms = 0;
    release.not_after = NowNs() + 1000 * ms;
    Check(client.Power().ReleaseHold(release).status.error == p::Error::Ok,
          "Native release failed");
    std::cout << "PASS native hold ownership path / immutable replay / real500ms expiry / "
                 "concurrent same-ID / release\n";
}
void TestObservers(Client& client, unsigned short port) {
    auto records = std::make_shared<Records>();
    auto vehicleListener = std::make_shared<VehicleListener>(records);
    const auto instance = tcu::security::InstanceId();
    const auto pn = std::string(p::PowerListenerApi::name) + "." + instance;
    const auto vn = std::string(v::VehicleDataListenerApi::name) + "." + instance;
    const auto nn = std::string(n::ConnectivityListenerApi::name) + "." + instance;
    client.binder.publish<p::PowerListenerApi>(port, std::make_shared<PowerListener>(records), pn);
    client.binder.publish<v::VehicleDataListenerApi>(port, vehicleListener, vn);
    client.binder.publish<n::ConnectivityListenerApi>(
        port, std::make_shared<NetworkListener>(records), nn);
    LiveFixture live(client);
    auto initial = client.Vehicle().ObserveState({Context<v::CallContext>(), vn});
    Check(initial.status.error == v::Error::Ok, "Vehicle Observe failed");
    records->Track(initial.subscription_id, initial.snapshot.revision);
    live.SetSpeed(6100);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    {
        std::lock_guard<std::mutex> lock(records->mutex);
        Check(!records->count, "Callback preceded initial activation");
    }
    Check(
        client.Vehicle()
                .ActivateObservation(
                    {Context<v::CallContext>(), initial.subscription_id, initial.snapshot.revision})
                .status.error == v::Error::Ok,
        "Vehicle activation failed");
    {
        std::unique_lock<std::mutex> lock(records->mutex);
        Check(records->changed.wait_for(lock,
                                        std::chrono::milliseconds(200),
                                        [&] {
                                            return records->revisions[initial.subscription_id] >
                                                initial.snapshot.revision &&
                                                records->speeds[initial.subscription_id] == 61;
                                        }),
              "Final successor lost across initial fence");
    }
    std::cout << "PASS native Observe initial-before-successor / final coalesced update without "
                 "trigger\n";
    auto power = client.Power().ObservePowerContext({Context<p::CallContext>(), pn});
    Check(power.status.error == p::Error::Ok, "Power Observe failed");
    records->Track(power.subscription_id, power.snapshot.revision);
    Check(client.Power()
                  .ActivateObservation(
                      {Context<p::CallContext>(), power.subscription_id, power.snapshot.revision})
                  .status.error == p::Error::Ok,
          "Power activation failed");
    auto net = client.Network().ObservePathChange({Context<n::CallContext>(), nn});
    Check(net.status.error == n::Error::Ok, "Network Observe failed");
    records->Track(net.subscription_id, net.snapshot.revision);
    Check(client.Network()
                  .ActivateObservation(
                      {Context<n::CallContext>(), net.subscription_id, net.snapshot.revision})
                  .status.error == n::Error::Ok,
          "Network activation failed");
    for (unsigned i = 0; i < 4; ++i) {
        auto powerHealth = client.Power().CheckObservation(
            {Context<p::CallContext>(), power.subscription_id, power.snapshot.revision});
        auto netHealth = client.Network().CheckObservation(
            {Context<n::CallContext>(), net.subscription_id, net.snapshot.revision});
        auto vehicleHealth = client.Vehicle().CheckObservation(
            {Context<v::CallContext>(), initial.subscription_id, initial.snapshot.revision});
        Check(powerHealth.status.error == p::Error::Ok && netHealth.status.error == n::Error::Ok &&
                  vehicleHealth.status.error == v::Error::Ok,
              "Logical stream lost continuity");
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
    {
        std::lock_guard<std::mutex> lock(records->mutex);
        Check(!records->badOrder && live.Healthy(),
              "Observed revision went backwards/fixture stopped");
    }
    // At capacity, pending initial replies still consume finite slots.
    std::vector<p::Observation> pending;
    for (unsigned i = 0; i < 7; ++i) {
        auto next = client.Power().ObservePowerContext({Context<p::CallContext>(), pn});
        Check(next.status.error == p::Error::Ok, "Expected8Power observer slots");
        pending.push_back(next);
    }
    Check(client.Power().ObservePowerContext({Context<p::CallContext>(), pn}).status.error ==
              p::Error::ResourceExhausted,
          "Ninth observer admitted");
    for (const auto& slot : pending)
        Check(client.Power()
                      .Unobserve(
                          {Context<p::CallContext>(), slot.subscription_id, slot.snapshot.revision})
                      .status.error == p::Error::Ok,
              "Pending slot cleanup failed");
    std::cout
        << "PASS native reverse callbacks / lease heartbeat /8observer cap / pending cleanup\n";
    vehicleListener->pause = true;
    live.SetSpeed(6200);
    std::this_thread::sleep_for(std::chrono::milliseconds(180));
    Check(
        client.Vehicle()
                .CheckObservation(
                    {Context<v::CallContext>(), initial.subscription_id, initial.snapshot.revision})
                .status.error == v::Error::ResyncRequired,
        "Slow consumer silently retained stream");
    auto control = client.Power().CheckObservation(
        {Context<p::CallContext>(), power.subscription_id, power.snapshot.revision});
    Check(control.status.error == p::Error::Ok, "Slow Vehicle listener blocked Power observer");
    std::cout << "PASS slow native consumer closure is observable; other owner API progresses\n";
}
} // namespace
int main(int argc, char** argv) {
    try {
        if (argc != 3)
            throw std::invalid_argument(
                "usage: core-services-cli DRIVER_PORT "
                "status|fixture|test-readonly|test-owner|leave-hold|test-observers");
        const auto port = std::stoul(argv[1]);
        if (!port || port > 65535)
            throw std::invalid_argument("Invalid Driver port");
        ipc::log::Config logging;
        logging.service = "core-services-cli";
        ipc::log::Logger::instance().configure(logging);
        Client client(static_cast<unsigned short>(port));
        const std::string mode = argv[2];
        if (mode == "status")
            Status(client);
        else if (mode == "wifi-down" || mode == "wifi-up")
            WifiLink(client, mode == "wifi-up");
        else if (mode == "network-status")
            NetworkStatus(client);
        else if (mode == "network-fixture") {
            NetworkGate(client);
            std::cout << "READY network-fixture" << std::endl;
            client.process.waitForSignal();
        } else if (mode == "vehicle-status")
            VehicleStatus(client);
        else if (mode == "test-readonly")
            TestReadOnly(client);
        else if (mode == "test-owner" || mode == "leave-hold")
            TestOwner(client, mode == "leave-hold");
        else if (mode == "test-observers")
            TestObservers(client, static_cast<unsigned short>(port));
        else if (mode == "fixture") {
            LiveFixture fixture(client);
            std::cout << "READY core-fixture" << std::endl;
            client.process.waitForSignal();
            Check(fixture.Healthy(), "Fixture loop failed");
        } else
            throw std::invalid_argument("Unknown core CLI command");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "core-services-cli: " << error.what() << '\n';
        return 1;
    }
}
