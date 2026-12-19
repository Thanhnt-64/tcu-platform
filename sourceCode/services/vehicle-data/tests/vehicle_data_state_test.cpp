#include "BinaryCodec.h"
#include "HostIdentity.h"
#include "VehicleDataState.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace tcu::vehicle;
using tcu::vehicle::service::VehicleDataState;
namespace {
constexpr tcu::support::Deadline ms = 1000000;
void Check(bool ok, const char* text) {
    if (!ok)
        throw std::runtime_error(text);
}
struct Fixture {
    tcu::support::Deadline now = 1000 * ms;
    VehicleDataState state{"boot-A", "vehicle-A"};
    tcu::security::Peer admin{"TEST_ADMIN", "admin-A", 11};
    std::uint64_t sequence = 0;
    CallContext Context() {
        return {"rpc-" + std::to_string(sequence), now + 1000 * ms, 1};
    }
    Fixture() {
        SourceUpdate source;
        source.ctx = Context();
        source.generation = "CAN-A";
        source.connected = true;
        Check(state.Source(source, admin, now).status.error == Error::Ok, "Source fixture failed");
    }
    FrameRequest
    Request(unsigned id, const ipc::Bytes& bytes, unsigned dlc = 8, unsigned flags = 0) {
        FrameRequest r;
        r.ctx = Context();
        r.generation = "CAN-A";
        r.sequence = ++sequence;
        r.can_id = id;
        r.flags = flags;
        r.dlc = dlc;
        r.data = bytes;
        return r;
    }
    void Frame(unsigned id, const ipc::Bytes& bytes, unsigned dlc = 8, unsigned flags = 0) {
        const auto r = Request(id, bytes, dlc, flags);
        Check(state.Frame(r, admin, now, now).status.error == Error::Ok, "Frame fixture failed");
    }
    VehicleSnapshot Snapshot() {
        return state.Snapshot(now);
    }
};
void Vectors() {
    struct Vector {
        unsigned id;
        ipc::Bytes bytes;
        bool valid;
        double value;
    };
    const Vector vectors[] = {{0x321, {0, 0, 0, 0, 0, 0, 0, 0}, true, 0},
                              {0x321, {0xA8, 0x61, 0, 0, 0, 0, 0, 0}, true, 250},
                              {0x321, {0x70, 0x17, 0, 0, 0, 0, 0, 0}, true, 60},
                              {0x321, {0x17, 0x70, 0, 0, 0, 0, 0, 0}, false, 0},
                              {0x321, {0xA9, 0x61, 0, 0, 0, 0, 0, 0}, false, 0},
                              {0x321, {0xFF, 0xFF, 0, 0, 0, 0, 0, 0}, false, 0},
                              {0x322, {0, 0, 0, 0, 0, 0, 0, 0}, true, 0},
                              {0x322, {0x27, 0x10, 0, 0, 0, 0, 0, 0}, true, 100},
                              {0x322, {0x13, 0x88, 0, 0, 0, 0, 0, 0}, true, 50},
                              {0x322, {0x88, 0x13, 0, 0, 0, 0, 0, 0}, false, 0},
                              {0x322, {0x27, 0x11, 0, 0, 0, 0, 0, 0}, false, 0},
                              {0x322, {0xFF, 0xFF, 0, 0, 0, 0, 0, 0}, false, 0},
                              {0x321, {0, 0, 1, 0, 0, 0, 0, 0}, false, 0},
                              {0x322, {0, 0, 2, 0, 0, 0, 0, 0}, false, 0},
                              {0x321, {0x70, 0x17, 3, 0, 0, 0, 0, 0}, false, 0},
                              {0x322, {0x13, 0x88, 0, 1, 0, 0, 0, 0}, false, 0}};
    for (const auto& vector : vectors) {
        Fixture f;
        f.Frame(vector.id, vector.bytes);
        const auto snap = f.Snapshot();
        const auto& signal = vector.id == 0x321 ? snap.speed : snap.fuel;
        Check(signal.value.has_value() == vector.valid, "Golden vector validity differs");
        if (vector.valid)
            Check(std::abs(*signal.value - vector.value) <= 1e-6 &&
                      signal.last_input_status == InputStatus::Valid,
                  "Golden numeric endian/domain differs");
        else
            Check(signal.value_status == ValueStatus::Unavailable &&
                      signal.last_input_status == InputStatus::Invalid && !signal.receive_age_ms,
                  "Invalid-only fabricated value/age");
    }
    Fixture malformed;
    malformed.Frame(0x321, {0x70, 0x17, 0, 0, 0, 0, 0}, 7);
    Check(malformed.Snapshot().speed.reason == "MALFORMED_LENGTH", "DLC7 attribution wrong");
    malformed.Frame(0x322, {0x13, 0x88, 0, 0, 0, 0, 0}, 8);
    Check(malformed.Snapshot().fuel.reason == "MALFORMED_LENGTH",
          "Actual length mismatch attribution wrong");
    Fixture envelope;
    envelope.Frame(0x323, {255, 255, 255, 255, 255, 255, 255, 255});
    for (unsigned flag : {1U, 2U, 4U, 8U})
        envelope.Frame(0x321, {0x70, 0x17, 0, 0, 0, 0, 0, 0}, 8, flag);
    Check(envelope.Snapshot().speed.last_input_status == InputStatus::None &&
              envelope.Snapshot().fuel.last_input_status == InputStatus::None,
          "Unattributable envelope invalidated known signal");
    std::cout << "PASS Vehicle original CAN vectors/endian/domain/status/padding/DLC/envelope "
                 "attribution\n";
}
void TimeAndLastValid() {
    Fixture f;
    const auto start = f.now;
    f.Frame(0x321, {0x70, 0x17, 0, 0, 0, 0, 0, 0});
    f.now += 400 * ms;
    f.Frame(0x321, {0xA9, 0x61, 0, 0, 0, 0, 0, 0});
    f.now = start + 500 * ms;
    auto snap = f.Snapshot();
    Check(snap.speed.value == 60 && snap.speed.last_valid_received_at == start &&
              snap.speed.value_status == ValueStatus::Stale &&
              snap.speed.last_input_status == InputStatus::Invalid,
          "Invalid input extended freshness");
    f.Frame(0x321, {0x70, 0x17, 0, 0, 0, 0, 0, 0});
    const auto origin = f.now;
    f.now += 500 * ms - 1;
    Check(f.Snapshot().speed.value_status == ValueStatus::Fresh &&
              f.Snapshot().speed.receive_age_ms == 499,
          "Fractional stale boundary rounded early");
    ++f.now;
    Check(f.Snapshot().speed.value_status == ValueStatus::Stale, "Exact500ms not stale");
    Fixture delayed;
    auto frame = delayed.Request(0x321, {0x70, 0x17, 0, 0, 0, 0, 0, 0});
    const auto ingress = delayed.now;
    delayed.now += 600 * ms;
    Check(delayed.state.Frame(frame, delayed.admin, ingress, delayed.now).status.error == Error::Ok,
          "Delayed valid frame rejected");
    Check(delayed.Snapshot().speed.last_valid_received_at == ingress &&
              delayed.Snapshot().speed.value_status == ValueStatus::Stale,
          "Decoder dequeue refreshed ingress age");
    Fixture zero;
    zero.Frame(0x321, {0, 0, 1, 0, 0, 0, 0, 0});
    zero.Frame(0x321, {0, 0, 0, 0, 0, 0, 0, 0});
    Check(zero.Snapshot().speed.value == 0 &&
              zero.Snapshot().speed.last_input_status == InputStatus::Valid,
          "Valid zero did not recover invalid-only state");
    SourceUpdate replace;
    replace.ctx = f.Context();
    replace.expected_generation = "CAN-A";
    replace.generation = "CAN-B";
    replace.connected = true;
    f.state.Source(replace, f.admin, f.now);
    Check(f.Snapshot().speed.last_valid_source_generation == "CAN-A" &&
              f.Snapshot().speed.last_valid_received_at == origin,
          "Adapter resync fabricated sample/source origin");
    std::cout << "PASS Vehicle last-valid/500ms boundary/ingress timestamps/zero/source origin\n";
}
void ProjectionAndCodec() {
    Fixture f;
    tcu::power::PowerSnapshot power;
    power.boot_id = "boot-A";
    power.clock_id = tcu::support::monotonicClockId;
    power.generation = "Power-A";
    power.revision = 1;
    power.evaluated_at = f.now;
    power.input_generation = "producer-A";
    power.input_revision = power.ignition_revision = 1;
    power.ignition = tcu::power::Ignition::Off;
    power.value_status = tcu::power::ValueStatus::Fresh;
    power.last_input_status = tcu::power::InputStatus::Valid;
    power.last_valid_received_at = f.now - 100 * ms;
    power.receive_age_ms = 100;
    Check(f.state.AcceptPower(power, f.now), "Valid Power record rejected");
    f.now += 499 * ms;
    Check(f.Snapshot().ignition.authority == Authority::Confirmed &&
              f.Snapshot().ignition.current_receive_age_ms == 599,
          "Projected age used IPC receipt");
    ++f.now;
    f.now = power.evaluated_at + 500 * ms;
    auto expired = f.Snapshot();
    Check(!expired.ignition.current && expired.ignition.authority == Authority::Unconfirmed &&
              expired.ignition.last_known->value_status == tcu::power::ValueStatus::Fresh,
          "Cache expiry rewrote canonical quality");
    power.revision = 2;
    power.evaluated_at = f.now;
    power.last_valid_received_at = f.now - 50 * ms;
    power.receive_age_ms = 50;
    power.input_revision = 2;
    Check(f.state.AcceptPower(power, f.now), "Current equal-value revision rejected");
    Check(f.Snapshot().ignition.current_receive_age_ms == 50, "Fresh origin did not update");
    auto bad = power;
    bad.boot_id = "other-boot";
    Check(!f.state.AcceptPower(bad, f.now) && !f.Snapshot().ignition.current &&
              f.Snapshot().ignition.last_known->boot_id == "boot-A",
          "Cross-clock context became current");
    auto encoded = EncodeSnapshot(f.Snapshot());
    const auto decoded = DecodeSnapshot(encoded);
    Check(decoded.generation == "vehicle-A" && decoded.ignition.last_known->input_revision == 2,
          "Typed nested snapshot roundtrip failed");
    encoded.push_back(1);
    bool rejected = false;
    try {
        (void)DecodeSnapshot(encoded);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    Check(rejected, "Trailing bytes accepted");
    tcu::support::Writer out;
    rejected = false;
    try {
        out.F64(std::numeric_limits<double>::quiet_NaN());
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    Check(rejected, "NaN entered numeric wire");
    std::cout << "PASS Vehicle Power projection/cache ceiling/clock/typed codec/nonfinite guard\n";
}
void BoundsAndReadOnly() {
    Fixture f;
    for (unsigned i = 0; i < 300; ++i) {
        auto r = f.Request(0x321, {0x70, 0x17, 0, 0, 0, 0, 0, 0});
        f.state.Frame(r, f.admin, f.now, f.now);
    }
    const auto snapshot = f.Snapshot();
    Check(snapshot.accepted_frames == 256 && snapshot.dropped_frames == 44,
          "Ingress token bucket not bounded");
    auto delayed = f.Request(0x321, {0, 0, 0, 0, 0, 0, 0, 0});
    Check(f.state.Frame(delayed, f.admin, f.now - 10 * ms, f.now).status.error ==
              Error::ResourceExhausted,
          "Older ingress unexpectedly passed exhausted bucket");
    auto current = f.Request(0x321, {0, 0, 0, 0, 0, 0, 0, 0});
    Check(f.state.Frame(current, f.admin, f.now, f.now).status.error == Error::ResourceExhausted,
          "Reordered ingress moved refill clock backwards and minted capacity");
    tcu::security::Peer reader{"CORE_CONSUMER", "reader", 21};
    auto request = f.Request(0x321, {0, 0, 0, 0, 0, 0, 0, 0});
    Check(f.state.Frame(request, reader, f.now, f.now).status.error == Error::AuthDenied,
          "Read-only caller injected frame");
    SignalRequest signal;
    signal.ctx = f.Context();
    signal.signal = SignalId::Unknown;
    Check(f.state.Signal(signal, reader, f.now).status.error == Error::UnknownSignal,
          "Unknown signal not distinct");
    f.state.PeerDisconnected(11, f.now);
    Check(f.Snapshot().endpoint == EndpointState::Disconnected && f.Snapshot().speed.value == 60,
          "Disconnect erased signal");
    f.state.Stop(f.now);
    request.ctx = f.Context();
    Check(f.state.Frame(request, f.admin, f.now, f.now).status.error == Error::Stopping,
          "Stop admitted new input");
    std::cout << "PASS Vehicle bounded ingress/read-only authorization/disconnect/stop\n";
}
} // namespace
int main() {
    try {
        Vectors();
        TimeAndLastValid();
        ProjectionAndCodec();
        BoundsAndReadOnly();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
