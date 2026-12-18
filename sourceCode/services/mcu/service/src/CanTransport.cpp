#include "CanTransport.h"
#include <algorithm>
#include <arpa/inet.h>
#include <cstring>
#include <poll.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

namespace tcu::mcu::service {
std::uint64_t MonoNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}
namespace {
std::uint32_t Get32(const unsigned char* p) {
    return (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) | (std::uint32_t(p[2]) << 8) |
        p[3];
}
void Set32(unsigned char* p, std::uint32_t n) {
    for (int i = 3; i >= 0; --i) {
        p[i] = n & 255;
        n >>= 8;
    }
}
constexpr std::uint64_t ms = 1000000;
} // namespace
CanTransport::CanTransport(unsigned ecu_port, Receive receive)
    : ecu_port_(ecu_port), receive_(std::move(receive)) {
    if (!ecu_port || ecu_port > 65535)
        throw std::invalid_argument("invalid ECU simulator port");
    socket_ = ::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (socket_ < 0)
        throw std::runtime_error("cannot create simulated CAN socket");
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::bind(socket_, reinterpret_cast<sockaddr*>(&local), sizeof(local)) < 0) {
        ::close(socket_);
        throw std::runtime_error("cannot bind simulated CAN socket");
    }
    int capacity = 16384;
    setsockopt(socket_, SOL_SOCKET, SO_RCVBUF, &capacity, sizeof(capacity));
    setsockopt(socket_, SOL_SOCKET, SO_SNDBUF, &capacity, sizeof(capacity));
    reader_ = std::thread([this] { Run(); });
}
CanTransport::~CanTransport() {
    stop_ = true;
    changed_.notify_all();
    if (reader_.joinable())
        reader_.join();
    if (socket_ >= 0)
        ::close(socket_);
}
bool CanTransport::Ready() {
    std::atomic<bool> no{false};
    return Frame(1, 0, {}, MonoNs() + 100 * ms, no, 3).code == 0;
}
TransportResult CanTransport::Arm(std::vector<CanSource> sources) {
    std::lock_guard<std::mutex> lock(mutex_);
    sources_.clear();
    receivers_.clear();
    flow_.clear();
    for (auto s : sources)
        sources_[{s.bus, s.rx}] = s;
    return {};
}
void CanTransport::Disarm() {
    std::lock_guard<std::mutex> lock(mutex_);
    sources_.clear();
    receivers_.clear();
    flow_.clear();
    changed_.notify_all();
}
TransportResult CanTransport::Frame(std::uint16_t bus,
                                    std::uint16_t id,
                                    const std::array<std::uint8_t, 8>& data,
                                    std::uint64_t deadline,
                                    const std::atomic<bool>& cancel,
                                    unsigned kind) {
    if (cancel || stop_)
        return {31, 0, "transport cancelled before send"};
    if (deadline && MonoNs() >= deadline)
        return {21, 0, "transmit deadline expired before send"};
    std::uint32_t sequence;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        sequence = next_frame_++;
        if (deadline)
            acks_[sequence] = false;
    }
    unsigned char message[24] = {'T', 'C', 'F', '1'};
    message[4] = kind;
    message[5] = bus;
    message[6] = id >> 8;
    message[7] = id & 255;
    Set32(message + 8, sequence);
    message[12] = 8;
    std::copy(data.begin(), data.end(), message + 16);
    sockaddr_in target{};
    target.sin_family = AF_INET;
    target.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    target.sin_port = htons(ecu_port_);
    ssize_t sent;
    {
        std::lock_guard<std::mutex> tx_lock(tx_mutex_);
        sent = sendto(socket_,
                      message,
                      sizeof(message),
                      0,
                      reinterpret_cast<sockaddr*>(&target),
                      sizeof(target));
    }
    if (sent != sizeof(message)) {
        std::lock_guard<std::mutex> lock(mutex_);
        acks_.erase(sequence);
        return {20, 0, "simulated CAN send failed"};
    }
    if (kind == 1)
        ++tx_frames_;
    if (!deadline)
        return {0, MonoNs(), "internal FC queued without receipt wait"};
    std::unique_lock<std::mutex> lock(mutex_);
    while (!stop_ && !cancel && MonoNs() < deadline && !acks_[sequence])
        changed_.wait_for(lock, std::chrono::milliseconds(2));
    bool confirmed = acks_[sequence];
    acks_.erase(sequence);
    if (cancel || stop_)
        return {31, 0, "transport cancelled"};
    return confirmed ? TransportResult{0, MonoNs(), "simulator receipt confirmed"}
                     : TransportResult{21, 0, "simulator receipt timeout"};
}
bool CanTransport::WaitFc(std::pair<unsigned, unsigned> key,
                          std::uint64_t deadline,
                          const std::atomic<bool>& cancel,
                          Fc& value) {
    std::unique_lock<std::mutex> lock(mutex_);
    while (!stop_ && !cancel && MonoNs() < deadline && !flow_[key].present)
        changed_.wait_for(lock, std::chrono::milliseconds(2));
    if (stop_ || cancel || !flow_[key].present)
        return false;
    value = flow_[key];
    flow_[key].present = false;
    return true;
}
TransportResult CanTransport::Transmit(std::uint16_t bus,
                                       std::uint16_t tx,
                                       std::uint16_t rx,
                                       const Payload& bytes,
                                       std::uint64_t deadline,
                                       const std::atomic<bool>& cancel) {
    struct Active {
        std::atomic<unsigned>& n;
        explicit Active(std::atomic<unsigned>& v) : n(v) {
            ++n;
        }
        ~Active() {
            --n;
        }
    } active(transmitting_);
    if (bytes.empty() || bytes.size() > 4095)
        return {1, 0, "invalid ISO-TP PDU length"};
    std::array<std::uint8_t, 8> frame{};
    if (bytes.size() <= 7) {
        frame[0] = bytes.size();
        std::copy(bytes.begin(), bytes.end(), frame.begin() + 1);
        return Frame(bus, tx, frame, deadline, cancel);
    }
    frame[0] = 0x10 | (bytes.size() >> 8);
    frame[1] = bytes.size() & 255;
    std::copy_n(bytes.begin(), 6, frame.begin() + 2);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        flow_[{bus, rx}] = {};
    }
    auto result = Frame(bus, tx, frame, deadline, cancel);
    if (result.code)
        return result;
    std::size_t offset = 6;
    unsigned sequence = 1, block = 0;
    Fc fc;
    if (!WaitFc({bus, rx}, std::min(deadline, MonoNs() + 1000 * ms), cancel, fc))
        return {cancel ? 31u : 22u, 0, "FC wait ended"};
    while (offset < bytes.size()) {
        if (fc.status != 0)
            return {24, 0, "FC WAIT/overflow unsupported"};
        if (fc.stmin > 0x7f && (fc.stmin < 0xf1 || fc.stmin > 0xf9))
            return {24, 0, "reserved FC STmin is unsupported"};
        unsigned stmin = fc.stmin <= 0x7f
            ? fc.stmin * 1000
            : ((fc.stmin >= 0xf1 && fc.stmin <= 0xf9) ? (fc.stmin - 0xf0) * 100 : 0);
        if (MonoNs() + stmin * 1000 >= deadline)
            return {21, 0, "transmit budget exhausted"};
        if (stmin)
            std::this_thread::sleep_for(std::chrono::microseconds(stmin));
        frame = {};
        frame[0] = 0x20 | sequence;
        const auto count = std::min<std::size_t>(7, bytes.size() - offset);
        std::copy_n(bytes.begin() + offset, count, frame.begin() + 1);
        result = Frame(bus, tx, frame, deadline, cancel);
        if (result.code)
            return result;
        offset += count;
        sequence = (sequence + 1) & 15;
        ++block;
        if (offset < bytes.size() && fc.bs && block == fc.bs) {
            block = 0;
            if (!WaitFc({bus, rx}, std::min(deadline, MonoNs() + 1000 * ms), cancel, fc))
                return {cancel ? 31u : 22u, 0, "FC block wait ended"};
        }
    }
    return result;
}
void CanTransport::Process(std::uint16_t bus,
                           std::uint16_t id,
                           const std::array<std::uint8_t, 8>& frame) {
    std::unique_lock<std::mutex> lock(mutex_);
    const auto key = std::make_pair(unsigned(bus), unsigned(id));
    auto source = sources_.find(key);
    if (source == sources_.end()) {
        ++unknown_;
        return;
    }
    const auto current = source->second;
    const unsigned kind = frame[0] >> 4;
    if (kind == 3) {
        flow_[key] = {true, unsigned(frame[0] & 15), frame[1], frame[2]};
        changed_.notify_all();
        return;
    }
    auto publish = [&](Payload bytes, unsigned code) {
        lock.unlock();
        receive_(current, std::move(bytes), code, MonoNs());
    };
    if (kind == 0) {
        const unsigned length = frame[0] & 15;
        if (!length || length > 7) {
            publish({}, 34);
            return;
        }
        publish(Payload(frame.begin() + 1, frame.begin() + 1 + length), 0);
        return;
    }
    if (kind == 1) {
        const unsigned length = ((frame[0] & 15) << 8) | frame[1];
        if (length <= 7 || length > 4095) {
            receivers_.erase(key);
            publish({}, 25);
            return;
        }
        receivers_[key] = {Payload(frame.begin() + 2, frame.end()),
                           length,
                           1,
                           0,
                           MonoNs() + 1000 * ms,
                           MonoNs() + 5000 * ms};
        lock.unlock();
        std::atomic<bool> no{false};
        Frame(bus, current.tx, {0x30, 8, 5, 0, 0, 0, 0, 0}, 0, no);
        return;
    }
    if (kind == 2) {
        auto found = receivers_.find(key);
        if (found == receivers_.end()) {
            ++unknown_;
            return;
        }
        auto& rx = found->second;
        if ((frame[0] & 15) != rx.next) {
            receivers_.erase(found);
            publish({}, 23);
            return;
        }
        const auto count = std::min<std::size_t>(7, rx.total - rx.bytes.size());
        rx.bytes.insert(rx.bytes.end(), frame.begin() + 1, frame.begin() + 1 + count);
        rx.next = (rx.next + 1) & 15;
        rx.due = std::min(rx.absolute, MonoNs() + 1000 * ms);
        ++rx.block;
        if (rx.bytes.size() == rx.total) {
            Payload value = std::move(rx.bytes);
            receivers_.erase(found);
            publish(std::move(value), 0);
            return;
        }
        if (rx.block == 8) {
            rx.block = 0;
            lock.unlock();
            std::atomic<bool> no{false};
            Frame(bus, current.tx, {0x30, 8, 5, 0, 0, 0, 0, 0}, 0, no);
        }
        return;
    }
    publish({}, 34);
}
void CanTransport::Run() {
    while (!stop_) {
        pollfd fd{socket_, POLLIN, 0};
        const auto polled = poll(&fd, 1, 5);
        if (polled > 0) {
            unsigned char packet[24];
            sockaddr_in sender{};
            socklen_t size = sizeof(sender);
            const auto count = recvfrom(
                socket_, packet, sizeof(packet), 0, reinterpret_cast<sockaddr*>(&sender), &size);
            if (count != 24 || std::memcmp(packet, "TCF1", 4) ||
                ntohs(sender.sin_port) != ecu_port_ ||
                sender.sin_addr.s_addr != htonl(INADDR_LOOPBACK))
                continue;
            if (packet[4] == 2) {
                std::lock_guard<std::mutex> lock(mutex_);
                auto ack = acks_.find(Get32(packet + 8));
                if (ack != acks_.end()) {
                    ack->second = true;
                    changed_.notify_all();
                }
                continue;
            }
            if (packet[4] != 1 || packet[12] != 8)
                continue;
            ++rx_frames_;
            last_activity_ = MonoNs();
            std::array<std::uint8_t, 8> frame{};
            std::copy_n(packet + 16, 8, frame.begin());
            Process(packet[5], (packet[6] << 8) | packet[7], frame);
        }
        std::vector<CanSource> expired;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            const auto now = MonoNs();
            for (auto it = receivers_.begin(); it != receivers_.end();) {
                if (now >= it->second.due) {
                    auto s = sources_.find(it->first);
                    if (s != sources_.end())
                        expired.push_back(s->second);
                    it = receivers_.erase(it);
                } else
                    ++it;
            }
        }
        for (auto source : expired)
            receive_(source, {}, 22, MonoNs());
    }
}
} // namespace tcu::mcu::service
