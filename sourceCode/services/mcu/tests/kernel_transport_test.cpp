#include "KernelCanTransport.h"
#include <algorithm>
#include <cassert>
#include <cerrno>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <fcntl.h>
#include <future>
#include <iostream>
#include <linux/can.h>
#include <linux/can/error.h>
#include <linux/can/isotp.h>
#include <linux/can/raw.h>
#include <map>
#include <sys/socket.h>
#include <unistd.h>

using namespace tcu::mcu::service;
namespace {
constexpr std::uint64_t ms = 1000000;
void Check(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}
class FakeKernel final : public KernelSocketIo {
  public:
    struct Message {
        Payload bytes;
        int flags = 0;
    };
    struct SocketState {
        int writer = -1, protocol = 0;
        unsigned bus = 0, tx = 0, rx = 0;
        std::map<std::pair<int, int>, Payload> options;
        std::deque<Message> queue;
    };
    std::mutex mutex;
    std::condition_variable changed;
    std::map<int, SocketState> sockets;
    unsigned allocation = 32768, calls = 0, failSocket = 0, sendCount = 0;
    int effectiveBuffer = 32768;
    bool missingInterface = false, mismatchFlow = false, echo = true, corruptEcho = false,
         holdClose = false;
    unsigned closers = 0;
    int Socket(int, int, int protocol) override {
        std::lock_guard<std::mutex> lock(mutex);
        if (++calls == failSocket) {
            errno = ENOBUFS;
            return -1;
        }
        int ends[2];
        if (::pipe2(ends, O_NONBLOCK | O_CLOEXEC) < 0)
            return -1;
        SocketState state;
        state.writer = ends[1];
        state.protocol = protocol;
        sockets.emplace(ends[0], std::move(state));
        return ends[0];
    }
    int SetOption(int fd, int level, int option, const void* value, unsigned size) override {
        std::lock_guard<std::mutex> lock(mutex);
        const auto* begin = static_cast<const std::uint8_t*>(value);
        sockets.at(fd).options[{level, option}] = Payload(begin, begin + size);
        return 0;
    }
    int GetOption(int fd, int level, int option, void* value, unsigned& size) override {
        std::lock_guard<std::mutex> lock(mutex);
        if (level == SOL_SOCKET && (option == SO_RCVBUF || option == SO_SNDBUF)) {
            if (size < sizeof(int)) {
                errno = EINVAL;
                return -1;
            }
            std::memcpy(value, &effectiveBuffer, sizeof(int));
            size = sizeof(int);
            return 0;
        }
        auto data = sockets.at(fd).options.at({level, option});
        if (mismatchFlow && level == SOL_CAN_ISOTP && option == CAN_ISOTP_RECV_FC)
            data[1] = 4;
        if (size < data.size()) {
            errno = EINVAL;
            return -1;
        }
        std::memcpy(value, data.data(), data.size());
        size = data.size();
        return 0;
    }
    int Bind(int fd, const void* address, unsigned) override {
        std::lock_guard<std::mutex> lock(mutex);
        const auto& can = *static_cast<const sockaddr_can*>(address);
        auto& state = sockets.at(fd);
        state.bus = can.can_ifindex;
        if (state.protocol == CAN_ISOTP) {
            state.tx = can.can_addr.tp.tx_id;
            state.rx = can.can_addr.tp.rx_id;
        }
        return 0;
    }
    void Queue(int fd, Payload bytes, int flags = 0) {
        auto& socket = sockets.at(fd);
        socket.queue.push_back({std::move(bytes), flags});
        const unsigned char wake = 1;
        (void)::write(socket.writer, &wake, 1);
    }
    void Frame(unsigned bus, const can_frame& frame, int flags) {
        Payload bytes(reinterpret_cast<const std::uint8_t*>(&frame),
                      reinterpret_cast<const std::uint8_t*>(&frame) + sizeof(frame));
        for (auto& entry : sockets)
            if (entry.second.protocol == CAN_RAW && entry.second.bus == bus)
                Queue(entry.first, bytes, flags);
    }
    ssize_t Send(int fd, const void* value, std::size_t count, int flags) override {
        Check((flags & MSG_DONTWAIT) != 0, "kernel send must be nonblocking");
        std::lock_guard<std::mutex> lock(mutex);
        ++sendCount;
        const auto& state = sockets.at(fd);
        if (!echo)
            return count;
        if (state.protocol == CAN_RAW) {
            can_frame frame{};
            std::memcpy(&frame, value, sizeof(frame));
            Frame(state.bus, frame, MSG_DONTROUTE | MSG_CONFIRM);
            return count;
        }
        const auto* bytes = static_cast<const std::uint8_t*>(value);
        can_frame frame{};
        frame.can_id = state.tx;
        frame.can_dlc = 8;
        if (count <= 7) {
            frame.data[0] = count;
            std::copy_n(bytes, count, frame.data + 1);
            if (corruptEcho)
                frame.data[1] ^= 1;
            Frame(state.bus, frame, MSG_DONTROUTE);
            return count;
        }
        frame.data[0] = 0x10 | (count >> 8);
        frame.data[1] = count & 255;
        std::copy_n(bytes, 6, frame.data + 2);
        Frame(state.bus, frame, MSG_DONTROUTE);
        unsigned sequence = 1;
        for (std::size_t offset = 6; offset < count; offset += 7) {
            frame = {};
            frame.can_id = state.tx;
            frame.can_dlc = 8;
            frame.data[0] = 0x20 | sequence;
            const auto length = std::min<std::size_t>(7, count - offset);
            std::copy_n(bytes + offset, length, frame.data + 1);
            Frame(state.bus, frame, MSG_DONTROUTE);
            sequence = (sequence + 1) & 15;
        }
        return count;
    }
    ssize_t Receive(int fd, void* target, std::size_t count, int& flags) override {
        std::lock_guard<std::mutex> lock(mutex);
        auto& socket = sockets.at(fd);
        if (socket.queue.empty()) {
            errno = EAGAIN;
            return -1;
        }
        auto packet = std::move(socket.queue.front());
        socket.queue.pop_front();
        unsigned char wake;
        (void)::read(fd, &wake, 1);
        std::memcpy(target, packet.bytes.data(), std::min(count, packet.bytes.size()));
        flags = packet.flags;
        if (count < packet.bytes.size())
            flags |= MSG_TRUNC;
        return packet.bytes.size();
    }
    void Close(int fd) override {
        std::unique_lock<std::mutex> lock(mutex);
        ++closers;
        changed.notify_all();
        changed.wait(lock, [&] { return !holdClose; });
        auto found = sockets.find(fd);
        if (found != sockets.end()) {
            ::close(found->second.writer);
            ::close(fd);
            sockets.erase(found);
        }
        --closers;
        changed.notify_all();
    }
    unsigned InterfaceIndex(const std::string& name) override {
        return missingInterface ? 0 : name == "vcan0" ? 1 : 2;
    }
    unsigned MaximumPduAllocation() override {
        return allocation;
    }
    void InjectPdu(unsigned bus, unsigned tx, const Payload& bytes) {
        std::lock_guard<std::mutex> lock(mutex);
        for (auto& socket : sockets)
            if (socket.second.protocol == CAN_ISOTP && socket.second.bus == bus &&
                socket.second.tx == tx) {
                Queue(socket.first, bytes);
                return;
            }
        throw std::runtime_error("no fake ISO-TP receiver");
    }
    void InjectFrame(unsigned bus, const can_frame& frame) {
        std::lock_guard<std::mutex> lock(mutex);
        Frame(bus, frame, 0);
    }
    void UnblockClose() {
        std::lock_guard<std::mutex> lock(mutex);
        holdClose = false;
        changed.notify_all();
    }
    void AwaitCloser() {
        std::unique_lock<std::mutex> lock(mutex);
        Check(changed.wait_for(lock, std::chrono::seconds(1), [&] { return closers != 0; }),
              "close was not handed to janitor");
    }
};
void Quiet(KernelCanTransport& transport) {
    const auto end = MonoNs() + 1000 * ms;
    while (!transport.Quiescent() && MonoNs() < end)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    Check(transport.Quiescent(), "kernel channels failed to quiesce");
}
void Gates() {
    for (unsigned mode = 0; mode < 4; ++mode) {
        auto io = std::make_shared<FakeKernel>();
        if (mode == 0)
            io->missingInterface = true;
        if (mode == 1)
            io->allocation = 0;
        if (mode == 2)
            io->effectiveBuffer = 65536;
        if (mode == 3)
            io->mismatchFlow = true;
        KernelCanTransport transport([](auto, auto, auto, auto) {}, io);
        Check(!transport.Ready(), "unsafe host capability advertised READY");
        Check(transport.Arm({{1, 1, 0x7e0, 0x7e8, 1}}).code == 4,
              "NOT_READY Arm did not fail closed");
    }
    auto io = std::make_shared<FakeKernel>();
    KernelCanTransport transport([](auto, auto, auto, auto) {}, io);
    Check(transport.Ready(), "fake verified option configuration should be READY");
    io->failSocket = 5;
    const auto failed = transport.Arm({{1, 1, 0x7e0, 0x7e8, 1}, {1, 2, 0x7e1, 0x7e9, 1}});
    Check(failed.code == 20 && io->sendCount == 0, "partial arm failure had wire side effect");
    Quiet(transport);
    io->failSocket = 0;
    Check(transport.Arm({{1, 1, 0x7e0, 0x7e8, 2}}).code == 0,
          "rollback did not release partial arm resources");
    transport.Disarm();
    Quiet(transport);
    std::cout << "PASS kernel adapter capability gates, verified readbacks and atomic pre-TX arm "
                 "rollback\n";
}
void Traffic() {
    auto io = std::make_shared<FakeKernel>();
    std::mutex mutex;
    std::condition_variable changed;
    Payload received;
    unsigned cause = 0;
    CanSource source{};
    unsigned callbacks = 0;
    KernelCanTransport transport(
        [&](CanSource s, Payload p, unsigned c, std::uint64_t when) {
            std::lock_guard<std::mutex> lock(mutex);
            Check(when != 0, "missing receive timestamp");
            source = s;
            received = std::move(p);
            cause = c;
            ++callbacks;
            changed.notify_all();
        },
        io);
    Check(transport.Arm({{1, 1, 0x7e0, 0x7e8, 42}}).code == 0, "valid receiver not armed");
    std::atomic<bool> cancel{false};
    Check(
        transport.Transmit(1, 0x7e0, 0x7e8, {0x22, 0xf1, 0x90}, MonoNs() + 200 * ms, cancel).code ==
            0,
        "SF local echo not confirmed");
    Payload longPdu(4095);
    for (std::size_t n = 0; n < longPdu.size(); ++n)
        longPdu[n] = n & 255;
    Check(transport.Transmit(1, 0x7e0, 0x7e8, longPdu, MonoNs() + 500 * ms, cancel).code == 0,
          "FF/585CF exact local echo failed");
    Check(transport.Transmit(1, 0x7df, 0, {0x3e, 0x80}, MonoNs() + 100 * ms, cancel).code == 0,
          "functional raw own echo not confirmed");
    Check(transport.Transmit(1, 0x7df, 0, Payload(8), MonoNs() + 100 * ms, cancel).code == 1,
          "functional multi-frame accepted");
    io->InjectPdu(1, 0x7e0, longPdu);
    {
        std::unique_lock<std::mutex> lock(mutex);
        Check(changed.wait_for(lock, std::chrono::seconds(1), [&] { return callbacks == 1; }),
              "complete kernel PDU callback missing");
        Check(received == longPdu && cause == 0 && source.generation == 42,
              "kernel PDU bytes/source generation changed");
    }
    io->InjectPdu(1, 0x7e0, Payload(4096));
    {
        std::unique_lock<std::mutex> lock(mutex);
        Check(changed.wait_for(lock, std::chrono::seconds(1), [&] { return callbacks == 2; }),
              "oversize error missing");
        Check(received.empty() && cause == 25, "4096bytes published as valid PDU");
    }
    can_frame busoff{};
    busoff.can_id = CAN_ERR_FLAG | CAN_ERR_BUSOFF;
    io->InjectFrame(1, busoff);
    {
        std::unique_lock<std::mutex> lock(mutex);
        Check(changed.wait_for(lock, std::chrono::seconds(1), [&] { return callbacks == 3; }),
              "bus-off did not fail active receiver");
        Check(cause == 20 && !transport.Ready(), "bus-off did not revoke capability");
    }
    std::cout << "PASS kernel adapter exact SF/FF/CF/raw confirmation, PDU publication, oversize "
                 "and bus-off\n";
}
void Cancellation() {
    auto io = std::make_shared<FakeKernel>();
    KernelCanTransport transport([](auto, auto, auto, auto) {}, io);
    Check(transport.Arm({{1, 1, 0x7e0, 0x7e8, 1}}).code == 0, "receiver not armed");
    io->echo = false;
    std::atomic<bool> cancel{false};
    auto sender = std::async(std::launch::async, [&] {
        return transport.Transmit(1, 0x7e0, 0x7e8, Payload(30, 0x42), MonoNs() + 3000 * ms, cancel);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(15));
    const auto started = MonoNs();
    cancel = true;
    Check(sender.wait_for(std::chrono::milliseconds(100)) == std::future_status::ready,
          "Cancel blocked behind TX echo wait");
    Check(sender.get().code == 31 && MonoNs() - started < 100 * ms,
          "Cancel result/budget incorrect");
    transport.Disarm();
    Quiet(transport);
    Check(transport.Arm({{1, 1, 0x7e0, 0x7e8, 2}}).code == 0, "could not re-arm");
    {
        std::lock_guard<std::mutex> lock(io->mutex);
        io->holdClose = true;
    }
    const auto disarm = MonoNs();
    transport.Disarm();
    Check(MonoNs() - disarm < 100 * ms, "Disarm synchronously blocked on close");
    io->AwaitCloser();
    Check(!transport.Quiescent(), "blocked kernel close advertised quiescence");
    Check(transport.Arm({{1, 1, 0x7e0, 0x7e8, 3}}).code == 33,
          "unsafe reuse during close accepted");
    io->UnblockClose();
    Quiet(transport);
    cancel = false;
    auto raw = transport.Transmit(1, 0x7df, 0, {0x3e, 0x80}, MonoNs() + 35 * ms, cancel);
    Check(raw.code == 21 && !transport.Ready(), "unconfirmed raw send remained reusable");
    std::cout << "PASS kernel adapter cancel/control bounds, blocking-close quarantine and "
                 "uncertain raw-TX refusal\n";
}
} // namespace
int main() {
    try {
        Gates();
        Traffic();
        Cancellation();
        std::cout << "INFO injected syscall/pipe tests only; actual SocketCAN kernel integration "
                     "not proven\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << e.what() << '\n';
        return 1;
    }
}
