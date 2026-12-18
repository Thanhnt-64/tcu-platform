#include "KernelCanTransport.h"
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <deque>
#include <fstream>
#include <linux/can.h>
#include <linux/can/error.h>
#include <linux/can/isotp.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <poll.h>
#include <set>
#include <stdexcept>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

namespace tcu::mcu::service {
namespace {
constexpr std::uint64_t ms = 1000000;
class LinuxSocketIo final : public KernelSocketIo {
  public:
    int Socket(int domain, int type, int protocol) override {
        return ::socket(domain, type, protocol);
    }
    int SetOption(int fd, int level, int option, const void* value, unsigned size) override {
        return ::setsockopt(fd, level, option, value, static_cast<socklen_t>(size));
    }
    int GetOption(int fd, int level, int option, void* value, unsigned& size) override {
        socklen_t length = size;
        const int result = ::getsockopt(fd, level, option, value, &length);
        size = length;
        return result;
    }
    int Bind(int fd, const void* address, unsigned size) override {
        return ::bind(fd, static_cast<const sockaddr*>(address), static_cast<socklen_t>(size));
    }
    ssize_t Send(int fd, const void* bytes, std::size_t count, int flags) override {
        return ::send(fd, bytes, count, flags);
    }
    ssize_t Receive(int fd, void* bytes, std::size_t count, int& flags) override {
        iovec data{bytes, count};
        msghdr message{};
        message.msg_iov = &data;
        message.msg_iovlen = 1;
        const auto result = ::recvmsg(fd, &message, MSG_DONTWAIT | MSG_TRUNC);
        flags = message.msg_flags;
        return result;
    }
    void Close(int fd) override {
        ::close(fd);
    }
    unsigned InterfaceIndex(const std::string& name) override {
        const auto index = ::if_nametoindex(name.c_str());
        if (!index)
            return 0;
        int fd = ::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
        if (fd < 0)
            return 0;
        ifreq request{};
        std::strncpy(request.ifr_name, name.c_str(), IFNAMSIZ - 1);
        const auto result = ::ioctl(fd, SIOCGIFFLAGS, &request);
        ::close(fd);
        if (result < 0 || !(request.ifr_flags & IFF_UP)) {
            errno = ENETDOWN;
            return 0;
        }
        return index;
    }
    unsigned MaximumPduAllocation() override {
        std::ifstream input("/sys/module/can_isotp/parameters/max_pdu_size");
        unsigned value = 0;
        input >> value;
        return input ? value : 0;
    }
};
unsigned ErrorCode(int number) {
    switch (number) {
    case EILSEQ:
        return 23;
    case ETIMEDOUT:
    case ECOMM:
        return 22;
    case EMSGSIZE:
        return 25;
    case ENOBUFS:
        return 26;
    case ENETDOWN:
    case ENODEV:
    case ENETUNREACH:
        return 20;
    default:
        return 34;
    }
}
std::string Error(const char* action) {
    const auto code = errno;
    return std::string(action) + ": errno=" + std::to_string(code) + " " + std::strerror(code);
}
struct Descriptor {
    std::shared_ptr<KernelSocketIo> io;
    int fd = -1;
    std::mutex mutex;
    Descriptor(std::shared_ptr<KernelSocketIo> platform, int value)
        : io(std::move(platform)), fd(value) {
    }
    ~Descriptor() {
        Close();
    }
    void Close() {
        std::lock_guard<std::mutex> lock(mutex);
        if (fd >= 0) {
            io->Close(fd);
            fd = -1;
        }
    }
};
void Require(bool value, const std::string& detail) {
    if (!value)
        throw std::runtime_error(detail);
}
void Option(KernelSocketIo& io, int fd, int level, int option, const void* value, unsigned length) {
    Require(io.SetOption(fd, level, option, value, length) == 0, Error("setsockopt"));
}
void BoundBuffers(KernelSocketIo& io, int fd) {
    const int wanted = 16384;
    for (auto option : {SO_RCVBUF, SO_SNDBUF}) {
        Option(io, fd, SOL_SOCKET, option, &wanted, sizeof(wanted));
        int actual = 0;
        unsigned size = sizeof(actual);
        Require(io.GetOption(fd, SOL_SOCKET, option, &actual, size) == 0 &&
                    size == sizeof(actual) && actual > 0 && actual <= 32768,
                "effective socket buffer must be positive and <=32768bytes");
    }
}
} // namespace

struct KernelCanTransport::Impl {
    struct Bus {
        unsigned id = 0, index = 0;
        std::shared_ptr<Descriptor> socket;
    };
    struct Channel {
        CanSource source{};
        std::shared_ptr<Descriptor> socket;
        std::atomic<bool> retired{false};
    };
    struct Tx {
        Payload bytes;
        std::size_t offset = 0;
        unsigned sequence = 1;
        bool started = false, done = false, raw = false, aborted = false;
        std::uint64_t completed = 0;
    };
    struct Watch {
        std::uint64_t due = 0, absolute = 0;
    };
    std::shared_ptr<KernelSocketIo> io;
    Receive receive;
    std::map<unsigned, Bus> buses;
    std::vector<std::shared_ptr<Channel>> channels;
    std::map<std::pair<unsigned, unsigned>, std::shared_ptr<Tx>> tx;
    std::map<std::pair<unsigned, unsigned>, Watch> watches;
    std::deque<std::shared_ptr<Channel>> retiring;
    mutable std::mutex mutex;
    std::condition_variable changed;
    std::atomic<bool> stop{false}, ready{false};
    std::atomic<unsigned> closing{0}, transmitting{0};
    std::atomic<std::uint64_t> last{0}, sent{0}, received{0}, unknown{0};
    std::string detail;
    std::thread reader, janitor;

    explicit Impl(Receive callback, std::shared_ptr<KernelSocketIo> platform)
        : io(platform ? std::move(platform) : std::make_shared<LinuxSocketIo>()),
          receive(std::move(callback)) {
        try {
            for (unsigned bus = 1; bus <= 2; ++bus) {
                const auto index = io->InterfaceIndex(bus == 1 ? "vcan0" : "vcan1");
                Require(index != 0, Error("configured vcan interface unavailable/down"));
                int fd = io->Socket(AF_CAN, SOCK_RAW | SOCK_NONBLOCK | SOCK_CLOEXEC, CAN_RAW);
                Require(fd >= 0, Error("socket(CAN_RAW)"));
                auto descriptor = std::make_shared<Descriptor>(io, fd);
                BoundBuffers(*io, fd);
                const int enabled = 1;
                Option(*io, fd, SOL_CAN_RAW, CAN_RAW_LOOPBACK, &enabled, sizeof(enabled));
                Option(*io, fd, SOL_CAN_RAW, CAN_RAW_RECV_OWN_MSGS, &enabled, sizeof(enabled));
                for (auto option : {CAN_RAW_LOOPBACK, CAN_RAW_RECV_OWN_MSGS}) {
                    int actual = 0;
                    unsigned size = sizeof(actual);
                    Require(io->GetOption(fd, SOL_CAN_RAW, option, &actual, size) == 0 &&
                                actual == 1,
                            "raw local echo unavailable");
                }
                std::vector<can_filter> filters;
                for (auto id : {0x7e0, 0x7e1, 0x7e8, 0x7e9, 0x7df})
                    filters.push_back(
                        {static_cast<canid_t>(id), CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG});
                Option(*io,
                       fd,
                       SOL_CAN_RAW,
                       CAN_RAW_FILTER,
                       filters.data(),
                       static_cast<unsigned>(filters.size() * sizeof(can_filter)));
                const can_err_mask_t errors = CAN_ERR_BUSOFF | CAN_ERR_RESTARTED | CAN_ERR_CRTL;
                Option(*io, fd, SOL_CAN_RAW, CAN_RAW_ERR_FILTER, &errors, sizeof(errors));
                sockaddr_can address{};
                address.can_family = AF_CAN;
                address.can_ifindex = static_cast<int>(index);
                Require(io->Bind(fd, &address, sizeof(address)) == 0, Error("bind(CAN_RAW)"));
                buses.emplace(bus, Bus{bus, index, std::move(descriptor)});
            }
            // An absent sysfs parameter cannot safely be assumed to mean an old,
            // fixed4095 allocation; fail closed until that host is characterized.
            auto probe = Open(CanSource{1, 1, 0x7e0, 0x7e8, 0});
            const auto allocation = io->MaximumPduAllocation();
            Require(allocation >= 4095 && allocation <= 32768,
                    "cannot prove kernel ISO-TP allocation ceiling4095..32768");
            probe->socket->Close();
            detail = "Kernel CAN_ISOTP configured; TX confirmation by exact local-echo frames; "
                     "on-host acceptance still required";
            ready = true;
        } catch (const std::exception& error) {
            detail = error.what();
            buses.clear();
        }
        try {
            janitor = std::thread([this] { Reap(); });
            reader = std::thread([this] { Run(); });
        } catch (...) {
            stop = true;
            changed.notify_all();
            if (janitor.joinable())
                janitor.join();
            throw;
        }
    }
    ~Impl() {
        Disarm();
        stop = true;
        changed.notify_all();
        if (reader.joinable())
            reader.join();
        if (janitor.joinable())
            janitor.join();
        buses.clear();
    }
    std::shared_ptr<Channel> Open(CanSource source) {
        const auto bus = buses.find(source.bus);
        Require(bus != buses.end(), "unconfigured CAN bus");
        int fd = io->Socket(AF_CAN, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, CAN_ISOTP);
        Require(fd >= 0, Error("socket(CAN_ISOTP)"));
        auto descriptor = std::make_shared<Descriptor>(io, fd);
        BoundBuffers(*io, fd);
        can_isotp_options options{};
        options.flags = CAN_ISOTP_TX_PADDING;
        options.txpad_content = 0;
        Option(*io, fd, SOL_CAN_ISOTP, CAN_ISOTP_OPTS, &options, sizeof(options));
        can_isotp_options actual{};
        unsigned length = sizeof(actual);
        Require(io->GetOption(fd, SOL_CAN_ISOTP, CAN_ISOTP_OPTS, &actual, length) == 0 &&
                    actual.flags == options.flags && actual.txpad_content == 0,
                "ISO-TP padding/flags readback mismatch");
        can_isotp_fc_options flow{8, 5, 0}, actualFlow{};
        Option(*io, fd, SOL_CAN_ISOTP, CAN_ISOTP_RECV_FC, &flow, sizeof(flow));
        length = sizeof(actualFlow);
        Require(io->GetOption(fd, SOL_CAN_ISOTP, CAN_ISOTP_RECV_FC, &actualFlow, length) == 0 &&
                    actualFlow.bs == 8 && actualFlow.stmin == 5 && actualFlow.wftmax == 0,
                "ISO-TP BS8/STmin5ms readback mismatch");
        can_isotp_ll_options link{CAN_MTU, 8, 0}, actualLink{};
        Option(*io, fd, SOL_CAN_ISOTP, CAN_ISOTP_LL_OPTS, &link, sizeof(link));
        length = sizeof(actualLink);
        Require(io->GetOption(fd, SOL_CAN_ISOTP, CAN_ISOTP_LL_OPTS, &actualLink, length) == 0 &&
                    actualLink.mtu == CAN_MTU && actualLink.tx_dl == 8 && actualLink.tx_flags == 0,
                "Classic CAN DLC8 readback mismatch");
        sockaddr_can address{};
        address.can_family = AF_CAN;
        address.can_ifindex = static_cast<int>(bus->second.index);
        address.can_addr.tp.tx_id = source.tx;
        address.can_addr.tp.rx_id = source.rx;
        Require(io->Bind(fd, &address, sizeof(address)) == 0, Error("bind(CAN_ISOTP)"));
        auto channel = std::make_shared<Channel>();
        channel->source = source;
        channel->socket = std::move(descriptor);
        return channel;
    }
    TransportResult Arm(std::vector<CanSource> sources) {
        if (!ready)
            return {4, 0, CapabilityDetail()};
        if (sources.empty() || sources.size() > 8)
            return {1, 0, "kernel receiver count must be1..8"};
        std::lock_guard<std::mutex> lock(mutex);
        if (!channels.empty() || closing || transmitting)
            return {33, 0, "previous kernel channels have not quiesced"};
        std::vector<std::shared_ptr<Channel>> proposed;
        std::set<std::pair<unsigned, unsigned>> unique;
        try {
            for (auto source : sources) {
                Require(unique.emplace(source.bus, source.rx).second,
                        "duplicate kernel receive channel");
                Require(source.tx <= CAN_SFF_MASK && source.rx <= CAN_SFF_MASK,
                        "only11bit normal CAN IDs supported");
                proposed.push_back(Open(source));
            }
            channels = std::move(proposed);
            watches.clear();
            return {};
        } catch (const std::exception& error) {
            // Rollback must not synchronously close a possibly active kernel socket
            // while holding the transport lock. The janitor owns bounded admission
            // cleanup; a new Arm remains refused until release really completes.
            for (const auto& channel : proposed)
                Retire(channel);
            changed.notify_all();
            return {20, 0, error.what()};
        }
    }
    void Retire(const std::shared_ptr<Channel>& channel) {
        if (!channel->retired.exchange(true)) {
            ++closing;
            retiring.push_back(channel);
        }
    }
    void Disarm() {
        std::lock_guard<std::mutex> lock(mutex);
        for (auto& channel : channels)
            Retire(channel);
        channels.clear();
        watches.clear();
        for (auto& job : tx)
            job.second->aborted = true;
        changed.notify_all();
    }
    void Reap() {
        for (;;) {
            std::shared_ptr<Channel> channel;
            {
                std::unique_lock<std::mutex> lock(mutex);
                changed.wait_for(
                    lock, std::chrono::milliseconds(5), [&] { return stop || !retiring.empty(); });
                if (retiring.empty()) {
                    if (stop)
                        return;
                    continue;
                }
                channel = retiring.front();
                retiring.pop_front();
            }
            // A separate closer preserves bounded RPC controls even if a kernel's
            // release is slow. Quiescent remains false until release returns.
            channel->socket->Close();
            --closing;
            changed.notify_all();
        }
    }
    std::string CapabilityDetail() const {
        std::lock_guard<std::mutex> lock(mutex);
        return detail;
    }
    void Observe(unsigned bus, const can_frame& frame, int flags) {
        last = MonoNs();
        ++received;
        const auto id = frame.can_id & CAN_SFF_MASK;
        if (frame.can_id & CAN_ERR_FLAG) {
            if (frame.can_id & CAN_ERR_BUSOFF) {
                std::vector<CanSource> failed;
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    ready = false;
                    detail = "CAN bus-off observed; restart required";
                    for (const auto& channel : channels)
                        if (channel->source.bus == bus && !channel->retired)
                            failed.push_back(channel->source);
                }
                for (auto source : failed)
                    receive(source, {}, 20, MonoNs());
            }
            return;
        }
        if (frame.can_id & (CAN_EFF_FLAG | CAN_RTR_FLAG) || frame.can_dlc != 8) {
            ++unknown;
            return;
        }
        std::lock_guard<std::mutex> lock(mutex);
        const auto selected = tx.find({bus, id});
        if (selected != tx.end() && (flags & MSG_DONTROUTE)) {
            auto& job = *selected->second;
            // Own raw SF sends require MSG_CONFIRM. Physical CAN_ISOTP frames come
            // from a different socket and carry local-origin MSG_DONTROUTE instead.
            if (job.raw && !(flags & MSG_CONFIRM))
                return;
            const auto kind = frame.data[0] >> 4;
            std::size_t count = 0, start = 0;
            if (!job.started) {
                if (job.bytes.size() <= 7 && kind == 0 && frame.data[0] == job.bytes.size()) {
                    count = job.bytes.size();
                    start = 1;
                } else if (job.bytes.size() > 7 && kind == 1 &&
                           static_cast<std::size_t>(((frame.data[0] & 15) << 8) | frame.data[1]) ==
                               job.bytes.size()) {
                    count = 6;
                    start = 2;
                } else
                    return;
            } else {
                if (kind != 2 || (frame.data[0] & 15) != job.sequence)
                    return;
                count = std::min<std::size_t>(7, job.bytes.size() - job.offset);
                start = 1;
            }
            if (!std::equal(job.bytes.begin() + job.offset,
                            job.bytes.begin() + job.offset + count,
                            frame.data + start))
                return;
            for (std::size_t i = start + count; i < 8; ++i)
                if (frame.data[i] != 0)
                    return;
            if (job.started)
                job.sequence = (job.sequence + 1) & 15;
            job.started = true;
            job.offset += count;
            ++sent;
            if (job.offset == job.bytes.size()) {
                job.done = true;
                job.completed = MonoNs();
                changed.notify_all();
            }
            return;
        }
        // Observe only timing, never reassemble ISO-TP a second time. Linux owns
        // sequence checks, FC emission and complete-PDU publication.
        for (const auto& channel : channels)
            if (channel->source.bus == bus && channel->source.rx == id) {
                auto key = std::make_pair(bus, static_cast<unsigned>(id));
                const auto now = MonoNs();
                if ((frame.data[0] >> 4) == 1)
                    watches[key] = {now + 1000 * ms, now + 5000 * ms};
                else if ((frame.data[0] >> 4) == 2) {
                    auto found = watches.find(key);
                    if (found != watches.end())
                        found->second.due = std::min(found->second.absolute, now + 1000 * ms);
                }
                return;
            }
        ++unknown;
    }
    void Run() {
        while (!stop) {
            std::vector<Bus> raw;
            std::vector<std::shared_ptr<Channel>> current;
            {
                std::lock_guard<std::mutex> lock(mutex);
                for (const auto& bus : buses)
                    raw.push_back(bus.second);
                current = channels;
            }
            std::vector<pollfd> fds;
            for (const auto& bus : raw)
                fds.push_back({bus.socket->fd, POLLIN, 0});
            for (const auto& channel : current) {
                std::lock_guard<std::mutex> lock(channel->socket->mutex);
                fds.push_back({channel->socket->fd, POLLIN, 0});
            }
            if (fds.empty()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                continue;
            }
            const auto polled = ::poll(fds.data(), fds.size(), 5);
            if (polled < 0 && errno == EINTR)
                continue;
            for (std::size_t index = 0; index < raw.size(); ++index)
                if (fds[index].revents & POLLIN) {
                    for (unsigned count = 0; count < 64; ++count) {
                        can_frame frame{};
                        int flags = 0;
                        auto length =
                            io->Receive(raw[index].socket->fd, &frame, sizeof(frame), flags);
                        if (length < 0)
                            break;
                        if (length != CAN_MTU || (flags & MSG_TRUNC)) {
                            ++unknown;
                            continue;
                        }
                        Observe(raw[index].id, frame, flags);
                    }
                }
            for (std::size_t index = 0; index < current.size(); ++index) {
                const auto& channel = current[index];
                if (channel->retired)
                    continue;
                Payload bytes(4096);
                int flags = 0;
                ssize_t length;
                {
                    std::lock_guard<std::mutex> lock(channel->socket->mutex);
                    if (channel->socket->fd < 0 || channel->retired)
                        continue;
                    length = io->Receive(channel->socket->fd, bytes.data(), bytes.size(), flags);
                }
                if (length < 0) {
                    const auto error = errno;
                    if (error != EAGAIN && error != EWOULDBLOCK && error != EINTR)
                        receive(channel->source, {}, ErrorCode(error), MonoNs());
                    continue;
                }
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    watches.erase({channel->source.bus, channel->source.rx});
                }
                if (length < 1 || length > 4095 || (flags & MSG_TRUNC)) {
                    receive(channel->source, {}, 25, MonoNs());
                    continue;
                }
                bytes.resize(static_cast<std::size_t>(length));
                receive(channel->source, std::move(bytes), 0, MonoNs());
            }
            std::vector<CanSource> expired;
            {
                std::lock_guard<std::mutex> lock(mutex);
                const auto now = MonoNs();
                for (auto it = watches.begin(); it != watches.end();) {
                    if (now < it->second.due) {
                        ++it;
                        continue;
                    }
                    for (const auto& channel : channels)
                        if (channel->source.bus == it->first.first &&
                            channel->source.rx == it->first.second)
                            expired.push_back(channel->source);
                    it = watches.erase(it);
                }
            }
            for (auto source : expired)
                receive(source, {}, 22, MonoNs());
        }
    }
    TransportResult Transmit(std::uint16_t bus,
                             std::uint16_t target,
                             std::uint16_t responder,
                             const Payload& bytes,
                             std::uint64_t deadline,
                             const std::atomic<bool>& cancel) {
        struct Active {
            std::atomic<unsigned>& value;
            explicit Active(std::atomic<unsigned>& n) : value(n) {
                ++value;
            }
            ~Active() {
                --value;
            }
        } active(transmitting);
        if (bytes.empty() || bytes.size() > 4095 || (!responder && bytes.size() > 7))
            return {1, 0, "invalid selected kernel PDU size"};
        if (!ready)
            return {4, 0, CapabilityDetail()};
        if (cancel || stop)
            return {31, 0, "cancelled before kernel send"};
        if (MonoNs() >= deadline)
            return {21, 0, "deadline expired before kernel send"};
        auto job = std::make_shared<Tx>();
        job->bytes = bytes;
        job->raw = responder == 0;
        std::shared_ptr<Descriptor> socket;
        std::shared_ptr<Channel> selected;
        const auto key = std::make_pair(static_cast<unsigned>(bus), static_cast<unsigned>(target));
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (!buses.count(bus))
                return {1, 0, "unknown kernel bus"};
            if (tx.count(key))
                return {5, 0, "kernel sender already active for CAN ID"};
            if (job->raw)
                socket = buses.at(bus).socket;
            else
                for (const auto& channel : channels)
                    if (channel->source.bus == bus && channel->source.tx == target &&
                        channel->source.rx == responder && !channel->retired) {
                        selected = channel;
                        socket = channel->socket;
                        break;
                    }
            if (!socket)
                return {20, 0, "physical receiver was not armed"};
            tx.emplace(key, job);
        }
        ssize_t count = -1;
        {
            std::lock_guard<std::mutex> lock(socket->mutex);
            if (socket->fd >= 0 && !cancel && !stop) {
                if (job->raw) {
                    can_frame frame{};
                    frame.can_id = target;
                    frame.can_dlc = 8;
                    frame.data[0] = static_cast<__u8>(bytes.size());
                    std::copy(bytes.begin(), bytes.end(), frame.data + 1);
                    count = io->Send(socket->fd, &frame, sizeof(frame), MSG_DONTWAIT);
                    if (count == CAN_MTU)
                        count = bytes.size();
                } else
                    count = io->Send(socket->fd, bytes.data(), bytes.size(), MSG_DONTWAIT);
            }
        }
        const auto sendError = errno;
        std::unique_lock<std::mutex> lock(mutex);
        if (count != static_cast<ssize_t>(bytes.size())) {
            tx.erase(key);
            if (selected)
                Retire(selected);
            changed.notify_all();
            return {count < 0 ? ErrorCode(sendError) : 20,
                    0,
                    "kernel send failed errno=" + std::to_string(sendError)};
        }
        while (!job->done && !job->aborted && !cancel && !stop && MonoNs() < deadline)
            changed.wait_for(lock, std::chrono::milliseconds(2));
        TransportResult result;
        if (job->done)
            result = {0, job->completed, "exact kernel local-echo PDU TX confirmation"};
        else {
            result = {cancel || stop || job->aborted ? 31u : 21u,
                      0,
                      "kernel TX aborted or completion not observed before deadline"};
            if (selected)
                Retire(selected);
            else {
                // A successful raw send without its own local echo is uncertain. Do
                // not let an old identical maintenance echo confirm a later send.
                ready = false;
                detail = "Unconfirmed raw CAN TX; transport restart required";
            }
        }
        tx.erase(key);
        changed.notify_all();
        return result;
    }
};

KernelCanTransport::KernelCanTransport(Receive receive, std::shared_ptr<KernelSocketIo> io)
    : impl_(std::make_unique<Impl>(std::move(receive), std::move(io))) {
}
KernelCanTransport::~KernelCanTransport() = default;
bool KernelCanTransport::Ready() {
    return impl_->ready;
}
std::string KernelCanTransport::CapabilityDetail() const {
    return impl_->CapabilityDetail();
}
TransportResult KernelCanTransport::Arm(std::vector<CanSource> sources) {
    return impl_->Arm(std::move(sources));
}
void KernelCanTransport::Disarm() {
    impl_->Disarm();
}
TransportResult KernelCanTransport::Transmit(std::uint16_t bus,
                                             std::uint16_t tx,
                                             std::uint16_t rx,
                                             const Payload& bytes,
                                             std::uint64_t deadline,
                                             const std::atomic<bool>& cancel) {
    return impl_->Transmit(bus, tx, rx, bytes, deadline, cancel);
}
bool KernelCanTransport::Quiescent() const {
    return !impl_->closing && !impl_->transmitting;
}
std::uint64_t KernelCanTransport::LastActivityNs() const {
    return impl_->last;
}
std::uint64_t KernelCanTransport::TxFrames() const {
    return impl_->sent;
}
std::uint64_t KernelCanTransport::RxFrames() const {
    return impl_->received;
}
std::uint64_t KernelCanTransport::UnknownFrames() const {
    return impl_->unknown;
}
} // namespace tcu::mcu::service
