#include "CanTransport.h"
#include <algorithm>
#include <arpa/inet.h>
#include <array>
#include <atomic>
#include <cstring>
#include <iostream>
#include <poll.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

using namespace tcu::mcu::service;
namespace {
void Check(bool value, const char* message) {
    if (!value)
        throw std::runtime_error(message);
}
class Peer {
  public:
    explicit Peer(unsigned stmin) : stmin_(stmin) {
        socket_ = ::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
        Check(socket_ >= 0, "UDP peer socket failed");
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        Check(::bind(socket_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0,
              "UDP peer bind failed");
        socklen_t size = sizeof(address);
        Check(::getsockname(socket_, reinterpret_cast<sockaddr*>(&address), &size) == 0,
              "UDP peer address failed");
        port_ = ntohs(address.sin_port);
        worker_ = std::thread([this] { Run(); });
    }
    ~Peer() {
        Stop();
        if (socket_ >= 0)
            ::close(socket_);
    }
    unsigned Port() const {
        return port_;
    }
    void Stop() {
        stopped_ = true;
        if (worker_.joinable())
            worker_.join();
    }
    unsigned FirstFrames() const {
        return first_.load();
    }
    unsigned ConsecutiveFrames() const {
        return consecutive_.load();
    }

  private:
    int socket_ = -1;
    unsigned port_ = 0, stmin_;
    std::thread worker_;
    std::atomic<bool> stopped_{false};
    std::atomic<unsigned> first_{0}, consecutive_{0};
    void Run() {
        while (!stopped_) {
            pollfd descriptor{socket_, POLLIN, 0};
            if (::poll(&descriptor, 1, 10) <= 0)
                continue;
            std::array<unsigned char, 24> packet{};
            sockaddr_in source{};
            socklen_t size = sizeof(source);
            const auto count = ::recvfrom(socket_,
                                          packet.data(),
                                          packet.size(),
                                          0,
                                          reinterpret_cast<sockaddr*>(&source),
                                          &size);
            if (count != 24 || std::memcmp(packet.data(), "TCF1", 4) || packet[4] != 1)
                continue;
            const auto kind = packet[16] >> 4;
            if (kind == 1)
                ++first_;
            if (kind == 2)
                ++consecutive_;
            auto receipt = packet;
            receipt[4] = 2;
            (void)::sendto(socket_,
                           receipt.data(),
                           receipt.size(),
                           0,
                           reinterpret_cast<sockaddr*>(&source),
                           size);
            if (kind == 1) {
                auto flow = packet;
                flow[4] = 1;
                flow[6] = 0x07;
                flow[7] = 0xe8;
                flow[12] = 8;
                std::fill(flow.begin() + 16, flow.end(), 0);
                flow[16] = 0x30;
                flow[17] = 0;
                flow[18] = stmin_;
                (void)::sendto(socket_,
                               flow.data(),
                               flow.size(),
                               0,
                               reinterpret_cast<sockaddr*>(&source),
                               size);
            }
        }
    }
};
void Scenario(unsigned stmin, bool valid) {
    Peer peer(stmin);
    CanTransport transport(peer.Port(), [](auto, auto, auto, auto) {});
    Check(transport.Arm({{1, 1, 0x7e0, 0x7e8, 1}}).code == 0, "SIMCAN receiver arm failed");
    std::atomic<bool> cancel{false};
    const auto result =
        transport.Transmit(1, 0x7e0, 0x7e8, Payload(20, 0x42), MonoNs() + 1000000000ULL, cancel);
    peer.Stop();
    Check(peer.FirstFrames() == 1, "test did not send an actual UDP-carried FF");
    if (valid)
        Check(result.code == 0 && peer.ConsecutiveFrames() == 2,
              "valid FC pacing did not complete long PDU");
    else
        Check(result.code == 24 && peer.ConsecutiveFrames() == 0,
              "reserved FC STmin was silently accepted or emitted CF");
}
} // namespace
int main() {
    try {
        for (auto stmin : {0x80u, 0xf0u, 0xfau, 0xffu})
            Scenario(stmin, false);
        Scenario(0x05, true);
        Scenario(0xf1, true);
        std::cout << "PASS real UDP frame peer: reserved FC STmin rejected before CF; "
                     "valid5ms/100us pacing accepted\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
