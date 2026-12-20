#include "NetworkAdapter.h"
#include "services/Deadline.h"
#include "services/Fields.h"
#include "services/Fingerprint.h"
#include "services/Hex.h"
#include "services/LinuxIds.h"
#include <algorithm>
#include <arpa/inet.h>
#include <array>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <linux/capability.h>
#include <linux/fib_rules.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <net/if.h>
#include <poll.h>
#include <stdexcept>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <system_error>
#include <unistd.h>

namespace tcu::connectivity::service {
namespace {
constexpr timing::Deadline ms = 1000000;
constexpr std::uint8_t ownedProtocol = 186;
constexpr std::uint32_t ownedMetric = 4242;
constexpr const char* scopePath = "/run/netns/tcu-core";
class File {
  public:
    int fd = -1;
    explicit File(int value = -1) : fd(value) {
    }
    ~File() {
        if (fd >= 0)
            ::close(fd);
    }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    File(File&& other) noexcept : fd(other.fd) {
        other.fd = -1;
    }
    File& operator=(File&& other) noexcept {
        if (this != &other) {
            if (fd >= 0)
                ::close(fd);
            fd = other.fd;
            other.fd = -1;
        }
        return *this;
    }
};
std::uint32_t IPv4(const char* text) {
    in_addr address{};
    if (::inet_pton(AF_INET, text, &address) != 1)
        throw std::invalid_argument("Invalid numeric fixture address");
    return address.s_addr;
}
struct PathManifest {
    Path path;
    const char* interface_name;
    const char* source;
    const char* gateway;
    std::uint32_t table;
};
const std::array<PathManifest, 2> paths{
    {{Path::Wifi, "wifi-sim0", "172.22.10.2", "172.22.10.1", 101},
     {Path::Cellular, "cell-sim0", "172.22.20.2", "172.22.20.1", 102}}};
const PathManifest& Manifest(Path path) {
    if (path == Path::Wifi)
        return paths[0];
    if (path == Path::Cellular)
        return paths[1];
    throw std::invalid_argument("Invalid path");
}
void CheckDeadline(timing::Deadline deadline, const std::atomic<bool>& stop) {
    if (stop || timing::NowNs() >= deadline)
        throw std::runtime_error("Operation cancelled/deadline reached");
}
void Ready(int fd, short events, timing::Deadline deadline, const std::atomic<bool>& stop) {
    for (;;) {
        CheckDeadline(deadline, stop);
        pollfd item{fd, events, 0};
        const auto remaining = (deadline - timing::NowNs()) / ms;
        const auto result = ::poll(&item,
                                   1,
                                   static_cast<int>(std::max<timing::Deadline>(
                                       1, std::min<timing::Deadline>(20, remaining))));
        if (result < 0 && errno == EINTR)
            continue;
        if (result < 0)
            throw std::runtime_error("Scoped poll failed");
        if (result > 0) {
            if (item.revents & (POLLERR | POLLNVAL))
                throw std::runtime_error("Scoped descriptor error");
            if (item.revents & events)
                return;
        }
    }
}
bool PinnedScope() {
    const auto* configured = std::getenv("TCU_NETWORK_NAMESPACE");
    if (!configured || std::string(configured) != scopePath)
        return false;
    File target(::open(scopePath, O_RDONLY | O_CLOEXEC | O_NOFOLLOW));
    File current(::open("/proc/self/ns/net", O_RDONLY | O_CLOEXEC));
    File initial(::open("/proc/1/ns/net", O_RDONLY | O_CLOEXEC));
    struct stat expected {
    }, actual{}, host{};
    return target.fd >= 0 && current.fd >= 0 && initial.fd >= 0 && !::fstat(target.fd, &expected) &&
        !::fstat(current.fd, &actual) && !::fstat(initial.fd, &host) &&
        expected.st_dev == actual.st_dev && expected.st_ino == actual.st_ino &&
        (actual.st_dev != host.st_dev || actual.st_ino != host.st_ino);
}
std::uint64_t Capabilities() {
    __user_cap_header_struct header{};
    header.version = _LINUX_CAPABILITY_VERSION_3;
    __user_cap_data_struct data[2]{};
    if (::syscall(SYS_capget, &header, data))
        return 0;
    return (static_cast<std::uint64_t>(data[1].effective) << 32) | data[0].effective;
}
struct Route {
    std::uint32_t table = 0, destination = 0, gateway = 0, source = 0, oif = 0, metric = 0;
    std::uint8_t prefix = 0, protocol = 0, scope = 0, type = 0;
    std::uint8_t source_prefix = 0, tos = 0;
    std::vector<std::pair<std::uint16_t, ipc::Bytes>> attributes;
    bool Owned() const {
        return table == RT_TABLE_MAIN && prefix == 0 && protocol == ownedProtocol &&
            metric == ownedMetric;
    }
    std::string Canonical() const {
        ipc::Bytes out;
        fields::U32(out, table);
        fields::U32(out, destination);
        fields::U32(out, gateway);
        fields::U32(out, source);
        fields::U32(out, oif);
        fields::U32(out, metric);
        fields::U8(out, prefix);
        fields::U8(out, protocol);
        fields::U8(out, scope);
        fields::U8(out, type);
        fields::U8(out, source_prefix);
        fields::U8(out, tos);
        for (const auto& attribute : attributes) {
            fields::U16(out, attribute.first);
            fields::Blob(out, attribute.second, 1024);
        }
        return hex::UpperHex(out);
    }
};
struct KernelState {
    std::vector<Route> routes;
    std::vector<std::string> rules;
    std::array<bool, 2> source_rules{};
};
class Netlink {
    std::uint32_t sequence_ = 0;

  public:
    std::vector<ipc::Bytes> Exchange(std::uint16_t type,
                                     const ipc::Bytes& body,
                                     std::uint16_t flags,
                                     timing::Deadline deadline,
                                     const std::atomic<bool>& stop) {
        CheckDeadline(deadline, stop);
        File endpoint(::socket(AF_NETLINK, SOCK_RAW | SOCK_CLOEXEC | SOCK_NONBLOCK, NETLINK_ROUTE));
        if (endpoint.fd < 0)
            throw std::runtime_error("Netlink unavailable");
        sockaddr_nl local{};
        local.nl_family = AF_NETLINK;
        if (::bind(endpoint.fd, reinterpret_cast<sockaddr*>(&local), sizeof(local)))
            throw std::runtime_error("Netlink bind failed");
        ipc::Bytes packet(NLMSG_HDRLEN + body.size());
        nlmsghdr header{};
        header.nlmsg_len = static_cast<std::uint32_t>(packet.size());
        header.nlmsg_type = type;
        header.nlmsg_flags = flags | NLM_F_REQUEST;
        header.nlmsg_seq = ++sequence_;
        std::memcpy(packet.data(), &header, sizeof(header));
        std::copy(body.begin(), body.end(), packet.begin() + NLMSG_HDRLEN);
        sockaddr_nl kernel{};
        kernel.nl_family = AF_NETLINK;
        if (::sendto(endpoint.fd,
                     packet.data(),
                     packet.size(),
                     0,
                     reinterpret_cast<sockaddr*>(&kernel),
                     sizeof(kernel)) != static_cast<ssize_t>(packet.size()))
            throw std::runtime_error("Netlink request send failed");
        std::vector<ipc::Bytes> messages;
        std::size_t retained = 0;
        for (;;) {
            Ready(endpoint.fd, POLLIN, deadline, stop);
            std::array<std::uint8_t, 32768> buffer{};
            sockaddr_nl sender{};
            iovec iov{buffer.data(), buffer.size()};
            msghdr message{};
            message.msg_name = &sender;
            message.msg_namelen = sizeof(sender);
            message.msg_iov = &iov;
            message.msg_iovlen = 1;
            const auto count = ::recvmsg(endpoint.fd, &message, 0);
            if (count < 0 && (errno == EAGAIN || errno == EINTR))
                continue;
            if (count <= 0 || message.msg_flags & MSG_TRUNC || sender.nl_pid)
                throw std::runtime_error("Invalid/truncated netlink response");
            std::size_t offset = 0;
            while (offset < static_cast<std::size_t>(count)) {
                if (static_cast<std::size_t>(count) - offset < sizeof(nlmsghdr))
                    throw std::runtime_error("Truncated netlink header");
                nlmsghdr reply{};
                std::memcpy(&reply, buffer.data() + offset, sizeof(reply));
                if (reply.nlmsg_len < NLMSG_HDRLEN ||
                    reply.nlmsg_len > static_cast<std::size_t>(count) - offset ||
                    reply.nlmsg_seq != sequence_ || reply.nlmsg_flags & NLM_F_DUMP_INTR)
                    throw std::runtime_error("Incomplete netlink snapshot");
                const auto* start = buffer.data() + offset + NLMSG_HDRLEN;
                const auto length = reply.nlmsg_len - NLMSG_HDRLEN;
                if (reply.nlmsg_type == NLMSG_ERROR) {
                    if (length < sizeof(nlmsgerr))
                        throw std::runtime_error("Truncated netlink ACK");
                    nlmsgerr error{};
                    std::memcpy(&error, start, sizeof(error));
                    if (error.error)
                        throw std::system_error(-error.error,
                                                std::generic_category(),
                                                "Kernel rejected scoped request");
                    return messages;
                }
                if (reply.nlmsg_type == NLMSG_DONE)
                    return messages;
                retained += length;
                if (retained > 16384 || messages.size() >= 64)
                    throw std::runtime_error("PROFILE_LIMIT: OS snapshot bound");
                ipc::Bytes item;
                item.push_back(static_cast<std::uint8_t>(reply.nlmsg_type >> 8));
                item.push_back(static_cast<std::uint8_t>(reply.nlmsg_type));
                item.insert(item.end(), start, start + length);
                messages.push_back(std::move(item));
                // A FIB lookup is a single response, not a multipart dump.
                if (!(flags & (NLM_F_DUMP | NLM_F_ACK)) && !(reply.nlmsg_flags & NLM_F_MULTI))
                    return messages;
                offset += NLMSG_ALIGN(reply.nlmsg_len);
            }
        }
    }
    KernelState Inspect(timing::Deadline deadline, const std::atomic<bool>& stop) {
        KernelState result;
        rtmsg request{};
        request.rtm_family = AF_INET;
        ipc::Bytes body(sizeof(request));
        std::memcpy(body.data(), &request, sizeof(request));
        for (const auto& packet : Exchange(RTM_GETROUTE, body, NLM_F_DUMP, deadline, stop)) {
            if (packet.size() < 2 + sizeof(rtmsg))
                throw std::runtime_error("Invalid route response");
            const auto kind = static_cast<unsigned>((packet[0] << 8) | packet[1]);
            if (kind != RTM_NEWROUTE)
                throw std::runtime_error("Unexpected route message");
            rtmsg message{};
            std::memcpy(&message, packet.data() + 2, sizeof(message));
            if (message.rtm_family != AF_INET)
                continue;
            if (result.routes.size() >= 32)
                throw std::runtime_error("PROFILE_LIMIT: route count");
            result.routes.push_back(DecodeRoute(packet));
        }
        fib_rule_hdr ruleRequest{};
        ruleRequest.family = AF_INET;
        body.resize(sizeof(ruleRequest));
        std::memcpy(body.data(), &ruleRequest, sizeof(ruleRequest));
        for (const auto& packet : Exchange(RTM_GETRULE, body, NLM_F_DUMP, deadline, stop)) {
            if (packet.size() < 2 + sizeof(fib_rule_hdr))
                throw std::runtime_error("Invalid rule response");
            fib_rule_hdr rule{};
            std::memcpy(&rule, packet.data() + 2, sizeof(rule));
            if (rule.family != AF_INET)
                continue;
            if (result.rules.size() >= 32)
                throw std::runtime_error("PROFILE_LIMIT: rule count");
            std::uint32_t table = rule.table, source = 0;
            std::vector<std::pair<unsigned, ipc::Bytes>> attributes;
            Attributes(packet,
                       2 + NLMSG_ALIGN(sizeof(rule)),
                       [&](std::uint16_t type, const std::uint8_t* data, std::size_t size) {
                           if (type == FRA_TABLE && size == 4)
                               std::memcpy(&table, data, 4);
                           if (type == FRA_SRC && size == 4)
                               std::memcpy(&source, data, 4);
                           if (size > 256)
                               throw std::runtime_error("PROFILE_LIMIT: rule attribute");
                           attributes.push_back({type, {data, data + size}});
                       });
            std::sort(attributes.begin(), attributes.end());
            ipc::Bytes canonical;
            fields::U8(canonical, rule.src_len);
            fields::U8(canonical, rule.dst_len);
            fields::U8(canonical, rule.action);
            fields::U32(canonical, rule.flags);
            fields::U32(canonical, table);
            fields::U8(canonical, rule.tos);
            for (const auto& attr : attributes) {
                fields::U32(canonical, attr.first);
                fields::Blob(canonical, attr.second, 256);
            }
            result.rules.push_back(hex::UpperHex(canonical));
            for (std::size_t index = 0; index < paths.size(); ++index)
                if (rule.src_len == 32 && table == paths[index].table &&
                    source == IPv4(paths[index].source))
                    result.source_rules[index] = true;
        }
        return result;
    }
    static Route DecodeRoute(const ipc::Bytes& packet) {
        if (packet.size() < 2 + sizeof(rtmsg) ||
            static_cast<unsigned>((packet[0] << 8) | packet[1]) != RTM_NEWROUTE)
            throw std::runtime_error("Invalid route response");
        rtmsg message{};
        std::memcpy(&message, packet.data() + 2, sizeof(message));
        if (message.rtm_family != AF_INET)
            throw std::runtime_error("Unexpected route family");
        Route route;
        route.table = message.rtm_table;
        route.prefix = message.rtm_dst_len;
        route.source_prefix = message.rtm_src_len;
        route.tos = message.rtm_tos;
        route.protocol = message.rtm_protocol;
        route.scope = message.rtm_scope;
        route.type = message.rtm_type;
        Attributes(packet,
                   2 + NLMSG_ALIGN(sizeof(message)),
                   [&](std::uint16_t type, const std::uint8_t* data, std::size_t size) {
                       if (type == RTA_MULTIPATH)
                           throw std::runtime_error("PROFILE_LIMIT: multipath route");
                       if (size > 1024)
                           throw std::runtime_error("PROFILE_LIMIT: route attribute");
                       // Cache age/expiry are observations, not configuration drift.
                       // Preserve other attributes (including nested metrics) verbatim
                       // so unknown protected configuration is never silently ignored.
                       if (type != RTA_CACHEINFO && type != RTA_EXPIRES)
                           route.attributes.push_back({type, {data, data + size}});
                       std::uint32_t* field = nullptr;
                       switch (type) {
                       case RTA_TABLE:
                           field = &route.table;
                           break;
                       case RTA_DST:
                           field = &route.destination;
                           break;
                       case RTA_GATEWAY:
                           field = &route.gateway;
                           break;
                       case RTA_PREFSRC:
                           field = &route.source;
                           break;
                       case RTA_OIF:
                           field = &route.oif;
                           break;
                       case RTA_PRIORITY:
                           field = &route.metric;
                           break;
                       default:
                           break;
                       }
                       if (field) {
                           if (size != sizeof(*field))
                               throw std::runtime_error("Invalid IPv4 route attribute");
                           std::memcpy(field, data, sizeof(*field));
                       }
                   });
        std::sort(route.attributes.begin(), route.attributes.end());
        return route;
    }
    Route Lookup(timing::Deadline deadline, const std::atomic<bool>& stop) {
        rtmsg request{};
        request.rtm_family = AF_INET;
        request.rtm_dst_len = 32;
        ipc::Bytes body(NLMSG_ALIGN(sizeof(request)));
        std::memcpy(body.data(), &request, sizeof(request));
        rtattr destination{};
        destination.rta_type = RTA_DST;
        destination.rta_len = RTA_LENGTH(sizeof(std::uint32_t));
        const auto offset = body.size();
        body.resize(offset + RTA_ALIGN(destination.rta_len));
        std::memcpy(body.data() + offset, &destination, sizeof(destination));
        const auto address = IPv4("172.22.99.12");
        std::memcpy(body.data() + offset + sizeof(destination), &address, sizeof(address));
        const auto messages = Exchange(RTM_GETROUTE, body, 0, deadline, stop);
        if (messages.size() != 1)
            throw std::runtime_error("Ambiguous FIB lookup");
        return DecodeRoute(messages.front());
    }
    template <class Visitor>
    static void Attributes(const ipc::Bytes& packet, std::size_t offset, Visitor visit) {
        while (offset < packet.size()) {
            if (packet.size() - offset < sizeof(rtattr))
                throw std::runtime_error("Truncated route attribute");
            rtattr attribute{};
            std::memcpy(&attribute, packet.data() + offset, sizeof(attribute));
            if (attribute.rta_len < sizeof(attribute) || attribute.rta_len > packet.size() - offset)
                throw std::runtime_error("Invalid route attribute length");
            visit(attribute.rta_type,
                  packet.data() + offset + sizeof(attribute),
                  attribute.rta_len - sizeof(attribute));
            offset += RTA_ALIGN(attribute.rta_len);
        }
    }
    void Replace(const PathManifest& path,
                 unsigned index,
                 timing::Deadline deadline,
                 const std::atomic<bool>& stop) {
        rtmsg route{};
        route.rtm_family = AF_INET;
        route.rtm_table = RT_TABLE_MAIN;
        route.rtm_protocol = ownedProtocol;
        route.rtm_scope = RT_SCOPE_UNIVERSE;
        route.rtm_type = RTN_UNICAST;
        ipc::Bytes body(NLMSG_ALIGN(sizeof(route)));
        std::memcpy(body.data(), &route, sizeof(route));
        auto attr = [&](std::uint16_t type, std::uint32_t value) {
            rtattr item{};
            item.rta_type = type;
            item.rta_len = RTA_LENGTH(sizeof(value));
            const auto offset = body.size();
            body.resize(offset + RTA_ALIGN(item.rta_len));
            std::memcpy(body.data() + offset, &item, sizeof(item));
            std::memcpy(body.data() + offset + sizeof(item), &value, sizeof(value));
        };
        attr(RTA_OIF, index);
        attr(RTA_GATEWAY, IPv4(path.gateway));
        attr(RTA_PREFSRC, IPv4(path.source));
        attr(RTA_PRIORITY, ownedMetric);
        Exchange(RTM_NEWROUTE, body, NLM_F_ACK | NLM_F_CREATE | NLM_F_REPLACE, deadline, stop);
    }
};
class PolicyFixture final : public INetworkAdapter {
  public:
    bool IsLinux() const override {
        return false;
    }
    NetworkInspection Inspect(timing::Deadline, const std::atomic<bool>&) override {
        NetworkInspection value;
        value.ready = true;
        value.reason = "POLICY_FIXTURE_NO_KERNEL_ROUTE_PROOF";
        value.fingerprint = "policy-fixture";
        return value;
    }
    std::vector<FixtureRound> Probe(timing::Deadline,
                                    std::uint64_t,
                                    const PathStatus&,
                                    const PathStatus&,
                                    const std::atomic<bool>&) override {
        return {};
    }
    RouteOutcome Apply(const RouteDecision& decision,
                       const std::atomic<bool>& stop,
                       const std::function<bool()>& permit) override {
        RouteOutcome value;
        if (stop || timing::NowNs() >= decision.not_after || !permit()) {
            value.reason = "ADMISSION_EXPIRED";
            return value;
        }
        value.simulated = true;
        value.actual = decision.candidate;
        value.reason = "SIMULATED_POLICY_EFFECT_ONLY";
        return value;
    }
    bool HasPending() const override {
        return false;
    }
    RouteOutcome Reconcile(timing::Deadline, const std::atomic<bool>&) override {
        return {};
    }
};
class ScopedLinux final : public INetworkAdapter {
    Netlink netlink_;
    File namespace_;
    dev_t device_{};
    ino_t inode_{};
    std::string protected_, expectedOwned_;
    bool baseline_ = false;
    std::optional<RouteDecision> pending_;
    timing::Deadline earliestEffect_ = 0;
    std::array<unsigned, 2> indices_{};
    std::string Fingerprint(const KernelState& value, bool onlyProtected) const {
        std::vector<std::string> rows = value.rules;
        for (const auto& route : value.routes) {
            if (onlyProtected &&
                (route.Owned() ||
                 (route.table == RT_TABLE_MAIN && route.protocol == RTPROT_KERNEL &&
                  route.scope == RT_SCOPE_LINK &&
                  (route.oif == indices_[0] || route.oif == indices_[1]))))
                continue;
            rows.push_back(route.Canonical());
        }
        std::sort(rows.begin(), rows.end());
        ipc::Bytes out;
        fields::Count(out, rows.size(), 64);
        for (const auto& row : rows)
            fields::Text(out, row, 2048);
        if (out.size() > 16384)
            throw std::runtime_error("PROFILE_LIMIT: canonical OS state");
        return fingerprint::Digest(out);
    }
    std::string Owned(const KernelState& value) const {
        std::string owned;
        for (const auto& route : value.routes) {
            if (route.table == RT_TABLE_MAIN && route.prefix == 0 && !route.Owned())
                throw std::runtime_error("ROUTE_OWNER_CONFLICT: foreign default");
            if (route.Owned()) {
                if (!owned.empty() ||
                    ((route.oif != indices_[0] || route.gateway != IPv4(paths[0].gateway)) &&
                     (route.oif != indices_[1] || route.gateway != IPv4(paths[1].gateway))))
                    throw std::runtime_error("ROUTE_OWNER_CONFLICT: unsupported owned route");
                owned = route.Canonical();
            }
        }
        return owned;
    }
    void Scope() {
        if (!PinnedScope())
            throw std::runtime_error(
                "SCOPE_UNAVAILABLE: require pinned isolated /run/netns/tcu-core");
        struct stat current {};
        if (namespace_.fd < 0 || ::fstat(namespace_.fd, &current) || current.st_dev != device_ ||
            current.st_ino != inode_)
            throw std::runtime_error("SCOPE_UNAVAILABLE: namespace identity changed");
        File live(::open("/proc/self/ns/net", O_RDONLY | O_CLOEXEC));
        if (live.fd < 0 || ::fstat(live.fd, &current) || current.st_dev != device_ ||
            current.st_ino != inode_)
            throw std::runtime_error("SCOPE_UNAVAILABLE: process namespace changed");
        if (!(Capabilities() & (1ULL << CAP_NET_ADMIN)))
            throw std::runtime_error("NET_ADMIN_REQUIRED");
        for (std::size_t index = 0; index < paths.size(); ++index) {
            const auto found = ::if_nametoindex(paths[index].interface_name);
            if (!found)
                throw std::runtime_error("INTERFACE_UNAVAILABLE");
            if (indices_[index] && indices_[index] != found)
                throw std::runtime_error("ROUTE_OWNER_CONFLICT: netdev replaced");
            indices_[index] = found;
        }
    }
    KernelState Checked(timing::Deadline deadline, const std::atomic<bool>& stop) {
        Scope();
        auto snapshot = netlink_.Inspect(deadline, stop);
        const auto protectedState = Fingerprint(snapshot, true);
        const auto owned = Owned(snapshot);
        if (!baseline_) {
            protected_ = protectedState;
            expectedOwned_ = owned;
            baseline_ = true;
        } else if (protectedState != protected_ || owned != expectedOwned_)
            throw std::runtime_error("ROUTE_OWNER_CONFLICT: out-of-band route/rule drift");
        return snapshot;
    }
    PathObservation
    Observe(const PathManifest& path, std::size_t index, const KernelState& kernel) {
        PathObservation result;
        result.path = path.path;
        File socket(::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0));
        if (socket.fd < 0) {
            result.reason = "INSPECTION_SOCKET_UNAVAILABLE";
            return result;
        }
        ifreq request{};
        std::strncpy(request.ifr_name, path.interface_name, IFNAMSIZ - 1);
        if (!::ioctl(socket.fd, SIOCGIFFLAGS, &request))
            result.link_up = (request.ifr_flags & IFF_UP) && (request.ifr_flags & IFF_RUNNING);
        std::memset(&request, 0, sizeof(request));
        std::strncpy(request.ifr_name, path.interface_name, IFNAMSIZ - 1);
        if (!::ioctl(socket.fd, SIOCGIFADDR, &request))
            result.address_ready =
                reinterpret_cast<sockaddr_in*>(&request.ifr_addr)->sin_addr.s_addr ==
                IPv4(path.source);
        for (const auto& route : kernel.routes)
            if (route.table == path.table && route.prefix == 0 && route.oif == indices_[index] &&
                route.gateway == IPv4(path.gateway) && kernel.source_rules[index])
                result.route_ready = true;
        result.reason = !result.link_up ? "LINK_DOWN"
            : !result.address_ready     ? "ADDRESS_MISSING"
            : !result.route_ready       ? "SOURCE_POLICY_ROUTE_MISSING"
                                        : "PATH_READY";
        return result;
    }
    bool
    Canary(const PathManifest& path, timing::Deadline deadline, const std::atomic<bool>& stop) {
        CheckDeadline(deadline, stop);
        File endpoint(::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0));
        if (endpoint.fd < 0)
            return false;
        sockaddr_in target{};
        target.sin_family = AF_INET;
        target.sin_addr.s_addr = IPv4("172.22.99.12");
        target.sin_port = htons(37002);
        // Deliberately no bind(source/device): this is a new app-equivalent socket.
        if (::connect(endpoint.fd, reinterpret_cast<sockaddr*>(&target), sizeof(target)))
            return false;
        sockaddr_in source{};
        socklen_t size = sizeof(source);
        if (::getsockname(endpoint.fd, reinterpret_cast<sockaddr*>(&source), &size) ||
            source.sin_addr.s_addr != IPv4(path.source))
            return false;
        const auto nonce = ids::Uuid();
        if (::send(endpoint.fd, nonce.data(), nonce.size(), 0) !=
            static_cast<ssize_t>(nonce.size()))
            return false;
        while (timing::NowNs() < deadline) {
            try {
                Ready(endpoint.fd, POLLIN, deadline, stop);
            } catch (const std::exception&) {
                return false;
            }
            std::array<char, 257> buffer{};
            const auto count = ::recv(endpoint.fd, buffer.data(), buffer.size(), 0);
            if (count < 0 && (errno == EAGAIN || errno == EINTR))
                continue;
            if (count == static_cast<ssize_t>(nonce.size()) &&
                std::equal(nonce.begin(), nonce.end(), buffer.begin()))
                return true;
        }
        return false;
    }
    RouteOutcome Verify(const RouteDecision& decision,
                        timing::Deadline deadline,
                        const std::atomic<bool>& stop) {
        RouteOutcome result;
        result.effect_not_before = earliestEffect_;
        try {
            const auto kernel = Checked(deadline, stop);
            const auto& path = Manifest(decision.candidate);
            bool match = false;
            for (const auto& route : kernel.routes)
                if (route.Owned() && route.oif == ::if_nametoindex(path.interface_name) &&
                    route.gateway == IPv4(path.gateway))
                    match = true;
            result.observed_at = timing::NowNs();
            result.fingerprint = Fingerprint(kernel, false);
            if (!match) {
                result.uncertain = true;
                result.reason = "ROUTE_STATE_UNKNOWN";
                return result;
            }
            result.actual = decision.candidate;
            result.interface_name = path.interface_name;
            result.source_address = path.source;
            const auto lookup = netlink_.Lookup(deadline, stop);
            if (lookup.type != RTN_UNICAST || lookup.oif != ::if_nametoindex(path.interface_name) ||
                lookup.source != IPv4(path.source)) {
                result.uncertain = true;
                result.reason = "FIB_LOOKUP_MISMATCH";
                return result;
            }
            if (!Canary(path, std::min(deadline, timing::NowNs() + 200 * ms), stop)) {
                result.uncertain = true;
                result.reason = "ROUTE_VERIFY_FAILED";
                return result;
            }
            result.verified = true;
            result.verified_at = timing::NowNs();
            result.reason = "OS_ROUTE_FIB_AND_UNBOUND_CANARY_VERIFIED";
            pending_.reset();
            return result;
        } catch (const std::exception& error) {
            const std::string detail = error.what();
            result.owner_conflict = detail.find("ROUTE_OWNER_CONFLICT") != std::string::npos;
            result.uncertain = true;
            result.reason = result.owner_conflict ? "ROUTE_OWNER_CONFLICT" : "ROUTE_STATE_UNKNOWN";
            return result;
        }
    }

  public:
    ScopedLinux() {
        namespace_ = File(::open(scopePath, O_RDONLY | O_CLOEXEC | O_NOFOLLOW));
        struct stat identity {};
        if (namespace_.fd >= 0 && !::fstat(namespace_.fd, &identity)) {
            device_ = identity.st_dev;
            inode_ = identity.st_ino;
        }
    }
    bool IsLinux() const override {
        return true;
    }
    NetworkInspection Inspect(timing::Deadline deadline, const std::atomic<bool>& stop) override {
        NetworkInspection result;
        try {
            const auto kernel = Checked(deadline, stop);
            result.ready = true;
            result.fingerprint = Fingerprint(kernel, false);
            result.wifi = Observe(paths[0], 0, kernel);
            result.cellular = Observe(paths[1], 1, kernel);
            result.reason = "SCOPED_LINUX_READY";
        } catch (const std::exception& error) {
            const std::string detail = error.what();
            result.owner_conflict = detail.find("ROUTE_OWNER_CONFLICT") != std::string::npos;
            result.reason = detail.substr(0, 64);
        }
        return result;
    }
    std::vector<FixtureRound> Probe(timing::Deadline scheduled,
                                    std::uint64_t round,
                                    const PathStatus& wifi,
                                    const PathStatus& cellular,
                                    const std::atomic<bool>& stop) override {
        struct Pending {
            File socket;
            sockaddr_in target{};
            ipc::Bytes nonce;
            std::size_t path = 0, targetIndex = 0;
            bool done = false;
        };
        std::vector<Pending> work;
        std::vector<FixtureRound> results;
        const std::array<const PathStatus*, 2> states{&wifi, &cellular};
        for (std::size_t index = 0; index < paths.size(); ++index) {
            FixtureRound result;
            result.path = paths[index].path;
            result.round_id = round;
            result.candidate_revision = states[index]->candidate_revision;
            result.scheduled_at = scheduled;
            results.push_back(result);
            for (std::size_t targetIndex = 0; targetIndex < 2; ++targetIndex) {
                Pending item;
                item.path = index;
                item.targetIndex = targetIndex;
                item.socket = File(::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0));
                item.target.sin_family = AF_INET;
                item.target.sin_addr.s_addr =
                    IPv4(targetIndex == 0 ? "172.22.99.10" : "172.22.99.11");
                item.target.sin_port = htons(37001);
                ipc::Bytes payload;
                fields::Text(payload, "TCU-NET-1");
                fields::Text(payload, ids::Uuid());
                fields::U64(payload, round);
                fields::U8(payload, static_cast<std::uint8_t>(index));
                fields::U8(payload, static_cast<std::uint8_t>(targetIndex));
                item.nonce = std::move(payload);
                sockaddr_in source{};
                source.sin_family = AF_INET;
                source.sin_addr.s_addr = IPv4(paths[index].source);
                if (item.socket.fd < 0 || !states[index]->link_up ||
                    !states[index]->address_ready || !states[index]->route_ready ||
                    ::setsockopt(item.socket.fd,
                                 SOL_SOCKET,
                                 SO_BINDTODEVICE,
                                 paths[index].interface_name,
                                 std::strlen(paths[index].interface_name) + 1) ||
                    ::bind(item.socket.fd, reinterpret_cast<sockaddr*>(&source), sizeof(source)) ||
                    ::sendto(item.socket.fd,
                             item.nonce.data(),
                             item.nonce.size(),
                             0,
                             reinterpret_cast<sockaddr*>(&item.target),
                             sizeof(item.target)) != static_cast<ssize_t>(item.nonce.size()))
                    item.done = true;
                work.push_back(std::move(item));
            }
        }
        const auto deadline = scheduled + 500 * ms;
        while (!stop && timing::NowNs() < deadline) {
            bool pending = false;
            std::array<pollfd, 4> descriptors{};
            for (std::size_t index = 0; index < work.size(); ++index) {
                descriptors[index] = {work[index].done ? -1 : work[index].socket.fd, POLLIN, 0};
                pending = pending || !work[index].done;
            }
            if (!pending)
                break;
            const auto waited =
                ::poll(descriptors.data(),
                       descriptors.size(),
                       static_cast<int>(std::max<timing::Deadline>(
                           1, std::min<timing::Deadline>(20, (deadline - timing::NowNs()) / ms))));
            if (waited < 0 && errno == EINTR)
                continue;
            if (waited < 0)
                break;
            for (std::size_t index = 0; index < work.size(); ++index) {
                if (work[index].done || !(descriptors[index].revents & POLLIN))
                    continue;
                std::array<std::uint8_t, 257> buffer{};
                sockaddr_in source{};
                socklen_t size = sizeof(source);
                const auto count = ::recvfrom(work[index].socket.fd,
                                              buffer.data(),
                                              buffer.size(),
                                              0,
                                              reinterpret_cast<sockaddr*>(&source),
                                              &size);
                const auto received = timing::NowNs();
                auto& item = work[index];
                if (received > deadline || source.sin_addr.s_addr != item.target.sin_addr.s_addr ||
                    source.sin_port != item.target.sin_port ||
                    count != static_cast<ssize_t>(item.nonce.size()) ||
                    !std::equal(item.nonce.begin(), item.nonce.end(), buffer.begin()))
                    continue;
                item.done = true;
                if (item.targetIndex == 0)
                    results[item.path].target_a_success = true;
                else
                    results[item.path].target_b_success = true;
            }
        }
        const auto finished = std::min(timing::NowNs(), deadline);
        for (auto& result : results)
            result.completed_at = finished;
        return results;
    }
    RouteOutcome Apply(const RouteDecision& decision,
                       const std::atomic<bool>& stop,
                       const std::function<bool()>& permit) override {
        RouteOutcome result;
        if (pending_) {
            result.uncertain = true;
            result.reason = "PENDING_RECONCILE";
            return result;
        }
        try {
            const auto kernel =
                Checked(std::min(decision.not_after, timing::NowNs() + 100 * ms), stop);
            if (Fingerprint(kernel, false) != decision.expected_fingerprint) {
                result.owner_conflict = true;
                result.reason = "ROUTE_OWNER_CONFLICT";
                return result;
            }
            const auto& path = Manifest(decision.candidate);
            const auto index = ::if_nametoindex(path.interface_name);
            const auto observed = Observe(path, decision.candidate == Path::Wifi ? 0 : 1, kernel);
            if (!observed.link_up || !observed.address_ready || !observed.route_ready) {
                result.reason = "NOT_USABLE_BEFORE_EFFECT";
                return result;
            }
            bool already = false;
            for (const auto& route : kernel.routes)
                if (route.Owned() && route.oif == index && route.gateway == IPv4(path.gateway))
                    already = true;
            earliestEffect_ = 0;
            pending_ = decision;
            if (!already) {
                CheckDeadline(decision.not_after, stop);
                if (!permit()) {
                    pending_.reset();
                    result.reason = "DECISION_FENCE_CHANGED";
                    return result;
                }
                earliestEffect_ = timing::NowNs(); // Conservative lower bound before the first
                                                   // potential kernel effect.
                try {
                    netlink_.Replace(path,
                                     index,
                                     std::min(decision.not_after, earliestEffect_ + 100 * ms),
                                     stop);
                } catch (const std::system_error& error) {
                    pending_.reset();
                    earliestEffect_ = 0;
                    result.reason =
                        error.code().value() == EPERM ? "NET_ADMIN_REQUIRED" : "ROUTE_APPLY_FAILED";
                    return result;
                }
                // ACK loss cannot justify another write. Learn actual owned state,
                // while preserving the protected baseline and earliest marker.
                const auto changed = netlink_.Inspect(
                    std::min(decision.not_after, earliestEffect_ + 200 * ms), stop);
                if (Fingerprint(changed, true) != protected_)
                    throw std::runtime_error("ROUTE_OWNER_CONFLICT: protected state changed");
                expectedOwned_ = Owned(changed);
            }
            return Verify(
                decision,
                std::min(decision.not_after,
                         (earliestEffect_ ? earliestEffect_ : timing::NowNs()) + 500 * ms),
                stop);
        } catch (const std::exception& error) {
            result.effect_not_before = earliestEffect_;
            result.uncertain = pending_.has_value();
            const std::string reason = error.what();
            result.owner_conflict = reason.find("ROUTE_OWNER_CONFLICT") != std::string::npos;
            result.reason = result.owner_conflict ? "ROUTE_OWNER_CONFLICT"
                : result.uncertain                ? "ROUTE_STATE_UNKNOWN"
                                                  : "ROUTE_APPLY_FAILED";
            return result;
        }
    }
    bool HasPending() const override {
        return pending_.has_value();
    }
    RouteOutcome Reconcile(timing::Deadline deadline, const std::atomic<bool>& stop) override {
        if (!pending_)
            return {};
        // Read and verify only: never replay RTM_NEWROUTE after an uncertain ACK.
        try {
            Scope();
            const auto actual = netlink_.Inspect(deadline, stop);
            if (Fingerprint(actual, true) != protected_)
                throw std::runtime_error("ROUTE_OWNER_CONFLICT");
            expectedOwned_ = Owned(actual);
        } catch (const std::exception& error) {
            RouteOutcome result;
            result.uncertain = true;
            result.effect_not_before = earliestEffect_;
            result.owner_conflict =
                std::string(error.what()).find("ROUTE_OWNER_CONFLICT") != std::string::npos;
            result.reason = result.owner_conflict ? "ROUTE_OWNER_CONFLICT" : "ROUTE_STATE_UNKNOWN";
            return result;
        }
        const auto decision = *pending_;
        return Verify(decision, deadline, stop);
    }
};
} // namespace
void RestrictNetworkCapabilities() {
    const auto* backend = std::getenv("TCU_NETWORK_BACKEND");
    const bool linux = backend && std::string(backend) == "linux";
    const auto keep =
        linux && PinnedScope() ? ((1ULL << CAP_NET_ADMIN) | (1ULL << CAP_NET_RAW)) : 0ULL;
    // Called on the main thread BEFORE Process/Logger creates any worker.
    // Workers inherit only network rights in the already-pinned namespace.
    const auto current = Capabilities();
    __user_cap_header_struct header{};
    header.version = _LINUX_CAPABILITY_VERSION_3;
    __user_cap_data_struct data[2]{};
    const auto permitted = current & keep;
    data[0].effective = data[0].permitted = static_cast<std::uint32_t>(permitted);
    data[1].effective = data[1].permitted = static_cast<std::uint32_t>(permitted >> 32);
    if (::syscall(SYS_capset, &header, data))
        throw std::runtime_error("Cannot restrict network process capabilities");
    if (::prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0))
        throw std::runtime_error("Cannot disable privilege gain");
}
std::unique_ptr<INetworkAdapter> MakeNetworkAdapter() {
    const auto* backend = std::getenv("TCU_NETWORK_BACKEND");
    if (backend && std::string(backend) == "linux")
        return std::make_unique<ScopedLinux>();
    if (backend && std::string(backend) != "fixture")
        throw std::invalid_argument("Expected fixture or linux network backend");
    return std::make_unique<PolicyFixture>();
}
} // namespace tcu::connectivity::service
