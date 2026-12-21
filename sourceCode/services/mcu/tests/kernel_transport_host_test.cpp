#include "KernelCanTransport.h"
#include <algorithm>
#include <condition_variable>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>

using namespace tcu::mcu::service;
namespace {
constexpr std::uint64_t ms = 1000000;
void Check(bool value, const char* message) {
    if (!value)
        throw std::runtime_error(message);
}
struct Responses {
    std::mutex mutex;
    std::condition_variable changed;
    std::map<std::pair<unsigned, unsigned>, Payload> values;
    unsigned failure = 0;
    void Receive(CanSource source, Payload bytes, unsigned code, std::uint64_t timestamp) {
        std::lock_guard<std::mutex> lock(mutex);
        if (!timestamp)
            failure = 34;
        if (code)
            failure = code;
        else
            values[{source.bus, source.responder}] = std::move(bytes);
        changed.notify_all();
    }
    void Wait(unsigned count) {
        std::unique_lock<std::mutex> lock(mutex);
        Check(changed.wait_for(
                  lock, std::chrono::seconds(6), [&] { return failure || values.size() >= count; }),
              "missing complete peer response");
        Check(failure == 0, "kernel receive reported transport error");
    }
    void Clear() {
        std::lock_guard<std::mutex> lock(mutex);
        values.clear();
        failure = 0;
    }
};
void Drain(KernelCanTransport& transport) {
    transport.Disarm();
    const auto end = MonoNs() + 2000 * ms;
    while (MonoNs() < end) {
        if (transport.Quiescent() && MonoNs() >= transport.LastActivityNs() + 200 * ms)
            return;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    throw std::runtime_error("kernel channels failed to close and stay quiet within2s");
}
Payload Vin(unsigned responder) {
    const auto suffix = std::to_string(responder);
    const auto value = std::string("TCUDEMO") + std::string(10 - suffix.size(), '0') + suffix;
    Payload bytes{0x62, 0xf1, 0x90};
    bytes.insert(bytes.end(), value.begin(), value.end());
    return bytes;
}
} // namespace
int main() {
    try {
        Responses responses;
        KernelCanTransport transport(
            [&](auto s, auto p, auto c, auto t) { responses.Receive(s, std::move(p), c, t); });
        if (!transport.Ready()) {
            std::cerr << "BLOCKED " << transport.CapabilityDetail() << '\n';
            return 77;
        }
        std::atomic<bool> cancel{false};
        Check(transport.Arm({{1, 1, 0x7e0, 0x7e8, 1}}).code == 0, "could not arm ECU_A receiver");
        Check(transport.Transmit(1, 0x7e0, 0x7e8, {0x22, 0xf1, 0x90}, MonoNs() + 1000 * ms, cancel)
                      .code == 0,
              "physical TX not confirmed by kernel echo");
        responses.Wait(1);
        Check(responses.values.at({1, 1}) == Vin(1), "physical VIN byte/source mismatch");
        Drain(transport);
        responses.Clear();
        std::cout << "PASS actual kernel physical TX/RX and exact20byte VIN\n";
        Check(transport.Arm({{1, 2, 0x7e1, 0x7e9, 2}}).code == 0, "could not arm ECU_B receiver");
        Check(transport.Transmit(1, 0x7e1, 0x7e9, {0x22, 0xf1, 0xa0}, MonoNs() + 1000 * ms, cancel)
                      .code == 0,
              "long response request TX not confirmed");
        responses.Wait(1);
        Payload expected{0x62, 0xf1, 0xa0};
        for (unsigned n = 0; n < 4092; ++n)
            expected.push_back(n & 255);
        Check(responses.values.at({1, 2}) == expected, "kernel4095byte reassembly mismatch");
        Drain(transport);
        responses.Clear();
        std::cout << "PASS actual kernel4095byte RX with ISO-TP reassembly\n";
        Check(transport
                      .Arm({{1, 1, 0x7e0, 0x7e8, 3},
                            {1, 2, 0x7e1, 0x7e9, 3},
                            {2, 257, 0x7e0, 0x7e8, 3}})
                      .code == 0,
              "could not atomically arm all functional receivers");
        Check(transport.Transmit(1, 0x7df, 0, {0x19, 1, 0xff}, MonoNs() + 1000 * ms, cancel).code ==
                  0,
              "CAN_1 functional TX unconfirmed");
        Check(transport.Transmit(2, 0x7df, 0, {0x19, 1, 0xff}, MonoNs() + 1000 * ms, cancel).code ==
                  0,
              "CAN_2 functional TX unconfirmed");
        responses.Wait(3);
        for (auto source :
             {std::make_pair(1u, 1u), std::make_pair(1u, 2u), std::make_pair(2u, 257u)})
            Check(responses.values.at(source) == Payload({0x59, 1, 9, 1, 0, 3}),
                  "functional responder bytes/source mismatch");
        const auto before = transport.TxFrames();
        Check(
            transport.Transmit(1, 0x7e0, 0x7e8, Payload(4096), MonoNs() + 1000 * ms, cancel).code ==
                1,
            "physical4096byte TX was accepted");
        Check(transport.Transmit(1, 0x7df, 0, Payload(8), MonoNs() + 1000 * ms, cancel).code == 1,
              "functional multi-frame TX was accepted");
        Check(transport.TxFrames() == before, "invalid oversize TX caused wire send");
        Drain(transport);
        std::cout << "PASS actual functional3ECUs/2buses, no invalid TX, bounded close/quiet\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
