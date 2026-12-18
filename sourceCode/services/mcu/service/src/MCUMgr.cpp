#include "MCUMgr.h"
#include "BinaryCodec.h"
#include "BinderAuth.h"
#include "CanTransport.h"
#include "KernelCanTransport.h"
#include "Log.h"
#include "Utilities.h"
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdlib>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <thread>

namespace tcu::mcu::service {

namespace {
constexpr std::uint64_t ms = 1000000, leaseTime = 120000 * ms, retention = 5000 * ms,
                        tombstone = 300000 * ms;
const char* Name(unsigned code) {
    return ErrorName(code);
}
struct Failure {
    unsigned code;
    const char* detail;
};
void Need(bool value, unsigned code, const char* detail) {
    if (!value)
        throw Failure{code, detail};
}
const std::string& Identifier(const std::string& text, std::size_t limit = 64) {
    Need(!text.empty() && text.size() <= limit &&
             std::all_of(
                 text.begin(), text.end(), [](unsigned char c) { return c >= 0x21 && c <= 0x7e; }),
         1,
         "invalid identifier");
    return text;
}
std::string Fingerprint(const std::string& network, std::uint32_t revision, std::uint32_t lease) {
    support::Writer w;
    w.Text(network);
    w.U32(revision);
    w.U32(lease);
    return support::Digest(w.bytes);
}
std::string Fingerprint(const BeginTransferArgs& args) {
    support::Writer w;
    w.Text(args.operation_id);
    w.U32(args.expected_profile_revision);
    w.Text(args.addressing);
    w.Count(args.branches.size(), 2);
    for (const auto& b : args.branches) {
        w.U32(b.bus_id);
        w.Text(b.network_id);
        w.Text(b.lease_token, 128);
        w.Bool(b.generation.server_generation.has_value());
        if (b.generation.server_generation)
            w.Text(*b.generation.server_generation);
        w.Bool(b.generation.profile_generation.has_value());
        if (b.generation.profile_generation)
            w.U32(*b.generation.profile_generation);
        w.Bool(b.generation.network_epoch.has_value());
        if (b.generation.network_epoch)
            w.U32(*b.generation.network_epoch);
        w.Bool(b.target_id.has_value());
        if (b.target_id)
            w.U32(*b.target_id);
        w.Bool(b.group_id.has_value());
        if (b.group_id)
            w.U32(*b.group_id);
    }
    w.Blob(args.uds, 4095);
    w.U32(args.tx_budget_ms);
    w.U32(args.lifetime_ms);
    return support::Digest(w.bytes);
}
void Put(ipc::Bytes& out, std::size_t offset, std::uint64_t value, unsigned count) {
    while (count) {
        out[offset + --count] = static_cast<std::uint8_t>(value);
        value >>= 8;
    }
}
const std::vector<CanSource> configured{
    {1, 1, 0x7e0, 0x7e8}, {1, 2, 0x7e1, 0x7e9}, {2, 257, 0x7e0, 0x7e8}};
std::string Network(unsigned bus) {
    return bus == 1 ? "PN_CAN_1" : "PN_CAN_2";
}
std::string Key(const std::string& owner, const std::string& id) {
    return owner + ":" + id;
}
} // namespace
struct MCUMgr::Impl : std::enable_shared_from_this<Impl> {
    struct Net {
        unsigned bus = 0, epoch = 0;
        std::string state = "OFF";
        std::uint64_t readyAt = 0, startEnd = 0, stopAt = 0;
        bool fail = false, guardFault = false;
        unsigned pins = 0;
    };
    struct Acquisition {
        std::string owner, id, network, fingerprint, state = "PENDING", token;
        unsigned attempt = 1, code = 0;
        bool retryable = false;
        std::uint64_t terminalAt = 0, lastFailure = 0;
    };
    struct Lease {
        std::string owner, network, acquire, token, state = "ACTIVE";
        unsigned epoch = 0;
        std::uint64_t expires = 0;
        unsigned pins = 0;
    };
    struct Renewal {
        std::string fingerprint;
        std::uint64_t expires = 0, retainUntil = 0;
    };
    struct Credit {
        std::size_t bytes = 0;
        std::uint64_t end = 0;
    };
    struct Transfer {
        std::string owner, operation, fingerprint, state = "ADMITTED";
        std::uint64_t id = 0, expiry = 0, terminalAt = 0, closedAt = 0, guardStart = 0,
                      guardQuiet = 0, readDelayUntil = 0;
        unsigned terminalCode = 0, response = 0, errorEvents = 0, terminalRecords = 0;
        std::atomic<bool> cancel{false};
        bool guarded = false, pinsReleased = false;
        std::vector<CanSource> sources;
        std::set<std::string> networks, leaseTokens;
        std::vector<TxOutcome> tx;
        std::map<std::uint64_t, ipc::Bytes> records;
        std::map<unsigned, Credit> credits;
        std::uint64_t next = 0, nextUnread = 0;
        std::optional<std::uint64_t> acked;
        std::size_t dataBytes = 0, dataRecords = 0, uniqueReadData = 0;
    };
    ipc::rpc::Binder binder;
    const std::string boot = support::Uuid();
    ipc::Bytes bootBytes;
    std::mutex mutex;
    std::condition_variable changed;
    std::atomic<bool> stopping{false};
    std::thread timer;
    std::unique_ptr<ICanTransport> transport;
    bool ready = false;
    std::string transportMode;
    std::map<std::string, Net> nets{{"PN_CAN_1", Net{1}}, {"PN_CAN_2", Net{2}}};
    std::map<std::string, std::shared_ptr<Acquisition>> acquisitions;
    std::map<std::string, Lease> leases;
    std::map<std::string, Renewal> renewals;
    std::map<std::string, std::shared_ptr<Transfer>> transfers;
    std::shared_ptr<Transfer> active;
    std::uint64_t nextTransfer = 1;
    std::map<std::string, std::pair<ipc::EndpointId, std::uint64_t>> peers;
    FaultSettings faults;
    std::map<std::pair<unsigned, unsigned>, std::uint64_t> maintenance;
    std::uint64_t txMain = 0, txMaintenance = 0, startAttempts = 0, discarded = 0;
    explicit Impl(ipc::rpc::Binder b) : binder(b) {
        auto text = boot;
        text.erase(std::remove(text.begin(), text.end(), '-'), text.end());
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
            return static_cast<char>(std::toupper(c));
        });
        bootBytes = support::ParseHex(text);
        const char* mode = std::getenv("TCU_MCU_TRANSPORT");
        transportMode = mode ? mode : "socketcan";
        if (transportMode == "simcan") {
            const char* port = std::getenv("TCU_SIMCAN_PORT");
            const auto number = port ? std::stoul(port) : 19001;
            transport = std::make_unique<CanTransport>(
                static_cast<unsigned>(number),
                [this](CanSource source, Payload bytes, unsigned code, std::uint64_t received) {
                    Receive(source, std::move(bytes), code, received);
                });
        } else if (transportMode == "socketcan") {
            transport = std::make_unique<KernelCanTransport>(
                [this](CanSource source, Payload bytes, unsigned code, std::uint64_t received) {
                    Receive(source, std::move(bytes), code, received);
                });
        }
        ready = transport && transport->Ready();
        // Kernel transport fails closed on unsupported interfaces/options/bounds.
        // Userspace SIMCAN remains an explicitly separate engineering profile.
        timer = std::thread([this] {
            while (!stopping) {
                std::unique_lock<std::mutex> lock(mutex);
                Tick();
                changed.wait_for(lock, std::chrono::milliseconds(5));
            }
        });
    }
    ~Impl() {
        Stop();
        // The transport callback captures this. Join its reader before maps/mutex
        // are destroyed in reverse member order. Destruction happens after the last
        // invocation owner releases Impl; Stop alone must not invalidate live TX.
        transport.reset();
    }
    void Stop() {
        if (stopping.exchange(true))
            return;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (active)
                Terminal(active, 31);
            changed.notify_all();
        }
        if (timer.joinable())
            timer.join();
        if (transport)
            transport->Disarm();
    }
    void Disconnect(ipc::EndpointId endpoint) {
        std::lock_guard<std::mutex> lock(mutex);
        for (auto& item : peers)
            if (item.second.first == endpoint)
                item.second.second = MonoNs() + 5000 * ms;
        changed.notify_all();
    }
    std::size_t LiveLeaseCount() const {
        std::size_t count = 0;
        for (const auto& item : leases)
            if (item.second.state == "ACTIVE" || item.second.pins)
                ++count;
        return count;
    }
    std::size_t PendingCount(const std::string& network) const {
        std::size_t count = 0;
        for (const auto& item : acquisitions)
            if (item.second->network == network && item.second->state == "PENDING")
                ++count;
        return count;
    }
    bool Demand(const std::string& network) const {
        if (nets.at(network).pins || PendingCount(network))
            return true;
        for (const auto& item : leases)
            if (item.second.network == network && item.second.state == "ACTIVE")
                return true;
        return false;
    }
    void Guard(const std::shared_ptr<Transfer>& t) {
        if (t->guarded)
            return;
        t->guarded = true;
        t->guardStart = MonoNs();
        t->guardQuiet = t->guardStart;
    }
    void Terminal(const std::shared_ptr<Transfer>& t, unsigned code) {
        if (t->state == "CLOSED" || t->state == "TERMINAL_RETAINED")
            return;
        t->cancel = true;
        t->state = "TERMINAL_RETAINED";
        t->terminalAt = MonoNs();
        t->terminalCode = code;
        AddRecord(t, 3, 0, 0, 0, 0, 0, {}, code, t->terminalAt);
        ++t->terminalRecords;
        Guard(t);
        if (transport)
            transport->Disarm();
        changed.notify_all();
    }
    void Close(std::shared_ptr<Transfer> t) {
        if (t->state == "CLOSED")
            return;
        if (t->state != "TERMINAL_RETAINED")
            Terminal(t, 31);
        t->cancel = true;
        t->state = "CLOSED";
        t->closedAt = MonoNs();
        t->records.clear();
        t->credits.clear();
        t->dataBytes = 0;
        t->dataRecords = 0;
        if (active == t) {
            active.reset();
        }
        Guard(t);
        if (transport)
            transport->Disarm();
        changed.notify_all();
    }
    void Revoke(Lease& lease, const std::string& state, std::uint64_t now) {
        lease.state = state;
        auto acquisition = acquisitions.find(Key(lease.owner, lease.acquire));
        if (acquisition != acquisitions.end())
            acquisition->second->terminalAt = now;
    }
    void Tick() {
        const auto now = MonoNs();
        for (auto& item : peers)
            if (item.second.second && now >= item.second.second) {
                for (auto& lease : leases)
                    if (lease.second.owner == item.first && lease.second.state == "ACTIVE")
                        Revoke(lease.second, "REVOKED", now);
                if (active && active->owner == item.first) {
                    Terminal(active, 31);
                }
                item.second.second = 0;
            }
        for (auto& item : leases)
            if (item.second.state == "ACTIVE" && now >= item.second.expires)
                Revoke(item.second, "EXPIRED", now);
        if (active && active->state != "TERMINAL_RETAINED" && now >= active->expiry)
            Terminal(active, 30);
        if (active && active->state == "TERMINAL_RETAINED" && now >= active->terminalAt + retention)
            Close(active);
        for (auto& item : transfers) {
            auto& t = item.second;
            if (t->guarded && !t->pinsReleased) {
                const auto last = transport ? transport->LastActivityNs() : 0;
                const auto quiet = std::max(t->guardStart, last);
                const bool drained = !transport || transport->Quiescent();
                if ((drained && now >= quiet + 200 * ms) || now >= t->guardStart + 2000 * ms) {
                    bool fault = !drained || now < quiet + 200 * ms;
                    for (const auto& name : t->networks) {
                        auto& net = nets.at(name);
                        if (net.pins)
                            --net.pins;
                        if (fault) {
                            net.guardFault = true;
                            net.state = "FAULT";
                            ++net.epoch;
                            for (auto& lease : leases)
                                if (lease.second.network == name && lease.second.state == "ACTIVE")
                                    Revoke(lease.second, "REVOKED", now);
                        }
                    }
                    for (const auto& token : t->leaseTokens) {
                        auto found = leases.find(token);
                        if (found != leases.end()) {
                            auto& lease = found->second;
                            if (lease.pins)
                                --lease.pins;
                            if (!lease.pins && lease.state != "ACTIVE") {
                                auto acquisition =
                                    acquisitions.find(Key(lease.owner, lease.acquire));
                                if (acquisition != acquisitions.end())
                                    acquisition->second->terminalAt = now;
                            }
                        }
                    }
                    t->pinsReleased = true;
                    if (t->state == "CLOSED")
                        t->closedAt = now;
                }
            }
        }
        for (auto& item : nets) {
            auto& net = item.second;
            if (net.state == "STARTING") {
                if (!PendingCount(item.first)) {
                    net.state = "OFF";
                } else if (now >= net.startEnd || now >= net.readyAt) {
                    if (net.fail || now >= net.startEnd) {
                        net.state = "FAULT";
                    } else {
                        net.state = "READY";
                        ++net.epoch;
                    }
                }
            }
            if ((net.state == "READY" || net.state == "STOPPING") && !Demand(item.first)) {
                if (net.state != "STOPPING") {
                    net.state = "STOPPING";
                    net.stopAt = now + 100 * ms;
                } else if (now >= net.stopAt)
                    net.state = "OFF";
            } else if (net.state == "STOPPING" && Demand(item.first))
                net.state = "READY";
        }
        for (auto it = renewals.begin(); it != renewals.end();)
            if (now >= it->second.retainUntil)
                it = renewals.erase(it);
            else
                ++it;
        for (auto it = acquisitions.begin(); it != acquisitions.end();) {
            auto& a = *it->second;
            bool live =
                !a.token.empty() && leases.count(a.token) && leases.at(a.token).state == "ACTIVE";
            bool held = !a.token.empty() && leases.count(a.token) && leases.at(a.token).pins;
            if (a.state != "PENDING" && !live && !held && a.terminalAt &&
                now >= a.terminalAt + tombstone) {
                if (!a.token.empty())
                    leases.erase(a.token);
                it = acquisitions.erase(it);
            } else
                ++it;
        }
        for (auto it = transfers.begin(); it != transfers.end();)
            if (it->second->state == "CLOSED" && it->second->pinsReleased &&
                now >= it->second->closedAt + tombstone)
                it = transfers.erase(it);
            else
                ++it;
        changed.notify_all();
    }
    void AddRecord(const std::shared_ptr<Transfer>& t,
                   unsigned type,
                   unsigned bus,
                   unsigned source,
                   unsigned response,
                   unsigned offset,
                   unsigned total,
                   const ipc::Bytes& bytes,
                   unsigned code,
                   std::uint64_t received) {
        ipc::Bytes record(64 + bytes.size());
        Put(record, 0, 1, 2);
        Put(record, 2, type, 1);
        Put(record, 3, type == 1 && offset + bytes.size() == total ? 1 : 0, 1);
        std::copy(bootBytes.begin(), bootBytes.end(), record.begin() + 4);
        Put(record, 20, t->id, 8);
        Put(record, 28, t->next, 8);
        Put(record, 36, response, 4);
        Put(record, 40, bus, 2);
        Put(record, 42, source, 2);
        Put(record, 44, offset, 4);
        Put(record, 48, total, 4);
        Put(record, 52, bytes.size(), 2);
        Put(record, 54, code, 2);
        Put(record, 56, received, 8);
        std::copy(bytes.begin(), bytes.end(), record.begin() + 64);
        if (type == 1 && !faults.corrupt_record.empty()) {
            const auto& kind = faults.corrupt_record;
            if (kind == "boot")
                record[4] ^= 1;
            else if (kind == "sequence")
                record[35] ^= 1;
            else if (kind == "end")
                record[3] ^= 1;
            else
                record[47] ^= 1;
        }
        t->records.emplace(t->next++, std::move(record));
    }
    void Receive(CanSource source, Payload bytes, unsigned code, std::uint64_t received) {
        std::lock_guard<std::mutex> lock(mutex);
        auto t = active;
        if (!t || source.generation != t->id || t->state == "CLOSED" ||
            t->state == "TERMINAL_RETAINED" || MonoNs() >= t->expiry) {
            ++discarded;
            return;
        }
        if (code) {
            if (code == 20) {
                auto& net = nets.at(Network(source.bus));
                net.state = "FAULT";
                net.guardFault = true;
                ++net.epoch;
                for (auto& lease : leases)
                    if (lease.second.network == Network(source.bus) &&
                        lease.second.state == "ACTIVE")
                        Revoke(lease.second, "REVOKED", MonoNs());
            }
            if (t->errorEvents < 32) {
                AddRecord(t, 2, source.bus, source.responder, 0, 0, 0, {}, code, received);
                ++t->errorEvents;
            }
            Terminal(t, code);
            return;
        }
        if (bytes.empty() || bytes.size() > 4095) {
            Terminal(t, 25);
            return;
        }
        const auto chunks = (bytes.size() + 255) / 256;
        if (t->dataBytes + bytes.size() > 65536 || t->credits.size() >= 32 ||
            t->dataRecords + chunks > 512) {
            if (t->errorEvents < 32) {
                AddRecord(t, 2, source.bus, source.responder, 0, 0, 0, {}, 26, received);
                ++t->errorEvents;
            }
            Terminal(t, 26);
            return;
        }
        const auto response = ++t->response;
        for (std::size_t offset = 0; offset < bytes.size(); offset += 256) {
            const auto count = std::min<std::size_t>(256, bytes.size() - offset);
            AddRecord(t,
                      1,
                      source.bus,
                      source.responder,
                      response,
                      offset,
                      bytes.size(),
                      ipc::Bytes(bytes.begin() + offset, bytes.begin() + offset + count),
                      0,
                      received);
        }
        t->credits.emplace(response, Credit{bytes.size(), t->next - 1});
        t->dataBytes += bytes.size();
        t->dataRecords += chunks;
        changed.notify_all();
    }
    TransferResult TransferView(const std::shared_ptr<Transfer>& t) const {
        TransferResult result;
        result.transfer_handle = {boot, t->id};
        result.operation_id = t->operation;
        result.state = t->state;
        result.tx_outcomes = t->tx;
        result.terminal_reason = Name(t->terminalCode);
        result.terminal_code = t->terminalCode;
        result.next_sequence = t->next;
        result.next_unread_cursor = t->nextUnread;
        result.buffered_bytes = t->dataBytes;
        result.pdu_count = t->credits.size();
        result.data_records = t->dataRecords;
        result.error_events = t->errorEvents;
        result.terminal_records_emitted = t->terminalRecords;
        result.terminal_mono_ns = t->terminalAt;
        result.guard_started_mono_ns = t->guardStart;
        result.pins_released = t->pinsReleased;
        const auto now = MonoNs();
        result.remaining_lifetime_ms = now < t->expiry ? (t->expiry - now) / ms : 0;
        return result;
    }
    LeaseResult LeaseView(const Lease& lease) const {
        LeaseResult result;
        result.lease_token = lease.token;
        result.network_id = lease.network;
        result.bus_id = nets.at(lease.network).bus;
        result.state = "READY";
        result.server_generation = boot;
        result.mcu_boot_id = boot;
        result.network_epoch = lease.epoch;
        const auto now = MonoNs();
        result.remaining_lease_ms = now < lease.expires ? (lease.expires - now) / ms : 0;
        result.activation_committed = true;
        return result;
    }
    std::shared_ptr<Transfer> Find(const TransferSelector& args, const security::Peer& peer) {
        std::shared_ptr<Transfer> t;
        if (args.transfer_handle) {
            const auto& h = *args.transfer_handle;
            Need(h.mcu_boot_id == boot, 15, "stale transfer boot");
            for (const auto& item : transfers)
                if (item.second->id == h.transfer_id) {
                    t = item.second;
                    break;
                }
        } else {
            Need(args.operation_id.has_value(), 1, "transfer selector required");
            const auto operation = Identifier(*args.operation_id);
            auto found = transfers.find(Key(peer.instance, operation));
            if (found != transfers.end())
                t = found->second;
        }
        Need(bool(t), 19, "unknown operation or transfer handle");
        Need(t->owner == peer.instance, 2, "transfer belongs to another caller");
        return t;
    }
    void CheckGenerations(const Generation& args, const Net& net) {
        if (args.server_generation)
            Need(*args.server_generation == boot, 15, "stale server generation");
        if (args.profile_generation)
            Need(*args.profile_generation == 1, 16, "profile generation mismatch");
        if (args.network_epoch)
            Need(*args.network_epoch == net.epoch, 15, "stale network epoch");
    }
    template <class T, class Action>
    Reply<T>
    Execute(const McuCall& call, bool capabilities, const std::string& role, Action action) {
        Reply<T> reply;
        reply.rpc_id = call.rpc_id;
        reply.mcu_boot_id = boot;
        try {
            Need(call.api_major == 1, 3, "unsupported API major");
            Identifier(call.rpc_id);
            const auto peer = security::CurrentCaller();
            Need(Identifier(call.caller_instance_id) == peer.instance,
                 2,
                 "caller instance does not match authenticated channel");
            Need(call.call_deadline_mono_ns > MonoNs() + 20 * ms,
                 7,
                 "call deadline has insufficient reply reserve");
            if (!capabilities || call.expected_mcu_boot_id)
                Need(call.expected_mcu_boot_id && *call.expected_mcu_boot_id == boot,
                     15,
                     "stale expected MCU boot");
            std::unique_lock<std::mutex> lock(mutex);
            Need(call.call_deadline_mono_ns > MonoNs() + 20 * ms,
                 7,
                 "call deadline elapsed while waiting for service state");
            Need(!stopping, 4, "service stopping");
            if (transportMode == "socketcan")
                ready = transport && transport->Ready();
            peers[peer.instance] = {peer.endpoint, 0};
            Tick();
            if (role.empty())
                Need(peer.role == "NETWORK_MANAGER" || peer.role == "DIAG_BRIDGE" ||
                         peer.role == "TEST_ADMIN",
                     2,
                     "role cannot read capabilities");
            else
                Need(peer.role == role, 2, "caller role is not authorized");
            action(reply, lock, peer);
        } catch (const Failure& error) {
            reply.code = error.code;
            reply.detail = error.detail;
        } catch (const std::exception&) {
            reply.code = 1;
            reply.detail = "invalid required argument or type";
        }
        reply.error = Name(reply.code);
        return reply;
    }
    Reply<CapabilitiesResult> GetCapabilities(const McuCall& call, const EmptyArgs&) {
        return Execute<CapabilitiesResult>(call, true, "", [&](auto& reply, auto&, const auto&) {
            CapabilitiesResult r;
            r.profile_id = transportMode == "simcan" ? "SIMCAN-USERSPACE-V1" : "MCU-SIM-1";
            r.ready = ready;
            r.kernel_isotp = ready && transportMode == "socketcan";
            r.transport = {transportMode,
                           r.kernel_isotp,
                           transportMode == "simcan" ? "SIMULATOR_RECEIPT"
                               : ready               ? "KERNEL_LOCAL_ECHO"
                                                     : "UNAVAILABLE",
                           transport ? transport->CapabilityDetail()
                                     : "Unknown configured backend"};
            r.networks = {{"PN_CAN_1", 1, "vcan0"}, {"PN_CAN_2", 2, "vcan1"}};
            for (auto s : configured)
                r.responders.push_back({s.responder,
                                        s.responder == 1       ? "ECU_A"
                                            : s.responder == 2 ? "ECU_B"
                                                               : "ECU_C",
                                        s.bus,
                                        s.tx,
                                        s.rx});
            r.functional_groups = {{1, 1, 0x7df, {1, 2}}, {2, 1, 0x7df, {257}}};
            for (unsigned i = 0; i < 36; ++i)
                r.errors.push_back({Name(i), i});
            reply.result = std::move(r);
        });
    }
    Reply<StatsResult> GetStats(const McuCall& call, const EmptyArgs&) {
        return Execute<StatsResult>(
            call, false, "TEST_ADMIN", [&](auto& reply, auto&, const auto&) {
                reply.result = StatsResult{txMain,
                                           txMaintenance,
                                           transport ? transport->TxFrames() : 0,
                                           transport ? transport->RxFrames() : 0,
                                           transport ? transport->UnknownFrames() : 0,
                                           discarded,
                                           active ? 1ULL : 0ULL,
                                           LiveLeaseCount(),
                                           LiveLeaseCount(),
                                           startAttempts,
                                           acquisitions.size() + renewals.size(),
                                           transfers.size()};
            });
    }
    Reply<ConfigureFaultsResult> ConfigureFaults(const McuCall& call, const FaultSettings& args) {
        return Execute<ConfigureFaultsResult>(
            call, false, "TEST_ADMIN", [&](auto& reply, auto&, const auto&) {
                Need(!active && LiveLeaseCount() == 0,
                     17,
                     "fault configuration requires inactive state");
                for (const auto& n : nets)
                    Need(n.second.pins == 0 && n.second.state != "STARTING",
                         17,
                         "fault configuration requires drained channels");
                Need(
                    args.network_ready_failures <= 10000 && args.network_ready_delay_ms <= 10000 &&
                        (!args.read_delay_after_chunks || *args.read_delay_after_chunks <= 10000) &&
                        args.read_delay_ms <= 10000,
                    1,
                    "fault setting out of range");
                Need(args.corrupt_record.empty() || args.corrupt_record == "boot" ||
                         args.corrupt_record == "sequence" || args.corrupt_record == "end" ||
                         args.corrupt_record == "offset",
                     1,
                     "invalid corruption fixture");
                faults = args;
                reply.result = ConfigureFaultsResult{true};
            });
    }
    Reply<NetworkStateResult> GetNetworkState(const McuCall& call,
                                              const GetNetworkStateArgs& args) {
        return Execute<NetworkStateResult>(
            call, false, "NETWORK_MANAGER", [&](auto& reply, auto&, const auto& peer) {
                auto name = Identifier(args.network_id);
                Need(nets.count(name), 8, "unknown network");
                const auto& net = nets.at(name);
                NetworkStateResult r;
                r.network_id = name;
                r.state = net.state;
                r.server_generation = boot;
                r.network_epoch = net.epoch;
                r.reason = net.guardFault ? "CHANNEL_QUARANTINED" : "";
                if (args.acquire_id) {
                    auto found =
                        acquisitions.find(Key(peer.instance, Identifier(*args.acquire_id)));
                    if (found != acquisitions.end()) {
                        const auto& a = *found->second;
                        AcquisitionState state{
                            a.state, a.code, a.retryable, a.state == "GRANTED", {}};
                        if (a.state == "GRANTED" && leases.count(a.token))
                            state.lease = LeaseView(leases.at(a.token));
                        r.acquisition = std::move(state);
                    }
                }
                reply.result = std::move(r);
            });
    }
    Reply<LeaseResult> AcquireNetwork(const McuCall& call, const AcquireNetworkArgs& args) {
        return Execute<LeaseResult>(
            call, false, "NETWORK_MANAGER", [&](auto& reply, auto& lock, const auto& peer) {
                Need(ready, 4, "selected CAN transport capability unavailable");
                auto name = Identifier(args.network_id);
                Need(nets.count(name), 8, "unknown network");
                Need(args.expected_profile_revision == 1, 16, "profile revision mismatch");
                Need(args.requested_lease_ms == 120000, 1, "lease duration must be120000ms");
                auto acquire = Identifier(args.acquire_id);
                const auto attempt = args.attempt_no;
                Need(attempt >= 1 && attempt <= 3, 1, "attempt outside1..3");
                auto& net = nets.at(name);
                Need(!net.guardFault, 33, "channel quarantined until restart");
                const auto key = Key(peer.instance, acquire);
                const auto fp = Fingerprint(name, 1, 120000);
                std::shared_ptr<Acquisition> a;
                auto found = acquisitions.find(key);
                if (found != acquisitions.end()) {
                    a = found->second;
                    Need(a->state != "CANCELLED" && a->state != "RELEASED",
                         12,
                         "acquisition cancelled");
                    Need(a->fingerprint == fp, 11, "acquire ID content conflict");
                    if (a->state == "GRANTED") {
                        auto& l = leases.at(a->token);
                        Need(l.state == "ACTIVE",
                             l.state == "EXPIRED" ? 13 : 14,
                             "token is not active");
                        reply.result = LeaseView(l);
                        reply.result->replayed = true;
                    } else if (a->state == "FAILED") {
                        if (attempt == a->attempt) {
                            reply.code = a->code;
                            LeaseResult r;
                            r.retryable = a->retryable;
                            reply.result = r;
                        } else {
                            Need(a->retryable && attempt == a->attempt + 1,
                                 1,
                                 "acquisition retry not permitted");
                            Need(MonoNs() >= a->lastFailure + (attempt == 2 ? 200 : 400) * ms,
                                 1,
                                 "retry backoff not elapsed");
                            a->attempt = attempt;
                            a->state = "PENDING";
                            a->code = 0;
                            a->retryable = false;
                        }
                    } else
                        Need(attempt == a->attempt, 1, "pending acquisition attempt mismatch");
                } else {
                    Need(attempt == 1, 1, "first acquisition attempt must be1");
                    Need(acquisitions.size() + renewals.size() < 1024,
                         6,
                         "network idempotency capacity exhausted");
                    std::size_t pending = 0;
                    for (const auto& item : acquisitions)
                        if (item.second->state == "PENDING")
                            ++pending;
                    Need(LiveLeaseCount() + pending < 64, 6, "lease capacity exhausted");
                    a = std::make_shared<Acquisition>();
                    a->owner = peer.instance;
                    a->id = acquire;
                    a->network = name;
                    a->fingerprint = fp;
                    acquisitions.emplace(key, a);
                }
                if (!reply.result && !reply.code) {
                    if (net.state == "OFF" || net.state == "FAULT") {
                        net.state = "STARTING";
                        net.readyAt = MonoNs() + faults.network_ready_delay_ms * ms;
                        net.startEnd = MonoNs() + 1500 * ms;
                        net.fail = faults.network_ready_failures > 0;
                        if (net.fail)
                            --faults.network_ready_failures;
                        ++startAttempts;
                    } else if (net.state == "STOPPING")
                        net.state = "READY";
                    const auto until =
                        std::min(call.call_deadline_mono_ns - 20 * ms, MonoNs() + 1980 * ms);
                    while (a->state == "PENDING") {
                        Tick();
                        if (MonoNs() >= until || stopping) {
                            a->state = "FAILED";
                            a->code = 7;
                            a->retryable = false;
                            a->terminalAt = a->lastFailure = MonoNs();
                            reply.code = 7;
                            reply.result = LeaseResult{};
                            break;
                        }
                        if (net.state == "READY") {
                            auto token = support::Uuid();
                            Lease l{peer.instance,
                                    name,
                                    acquire,
                                    token,
                                    "ACTIVE",
                                    net.epoch,
                                    MonoNs() + leaseTime};
                            leases.emplace(token, l);
                            a->token = token;
                            a->state = "GRANTED";
                            a->terminalAt = MonoNs();
                            reply.result = LeaseView(l);
                            break;
                        }
                        if (net.state == "FAULT" || MonoNs() >= until || stopping) {
                            a->state = "FAILED";
                            a->code = net.state == "FAULT" ? 9 : 7;
                            a->retryable = a->code == 9;
                            a->terminalAt = a->lastFailure = MonoNs();
                            reply.code = a->code;
                            reply.result = LeaseResult{};
                            reply.result->retryable = a->retryable;
                            break;
                        }
                        changed.wait_for(lock, std::chrono::milliseconds(2));
                    }
                    if (a->state == "CANCELLED" || a->state == "RELEASED")
                        throw Failure{12, "acquisition cancelled"};
                    if (a->state == "GRANTED" && !reply.result)
                        reply.result = LeaseView(leases.at(a->token));
                }
            });
    }
    Reply<LeaseResult> RenewNetwork(const McuCall& call, const RenewNetworkArgs& args) {
        return Execute<LeaseResult>(
            call, false, "NETWORK_MANAGER", [&](auto& reply, auto&, const auto& peer) {
                auto token = Identifier(args.lease_token, 128);
                auto found = leases.find(token);
                Need(found != leases.end(), 14, "unknown or revoked token");
                auto& l = found->second;
                Need(l.owner == peer.instance, 2, "token belongs to another owner");
                CheckGenerations(args.generation, nets.at(l.network));
                Need(l.state == "ACTIVE", l.state == "EXPIRED" ? 13 : 14, "token not active");
                auto renew = Identifier(args.renew_id);
                support::Writer fingerprint;
                fingerprint.Text(token, 128);
                const auto key = Key(peer.instance, renew), fp = support::Digest(fingerprint.bytes);
                auto existing = renewals.find(key);
                if (existing != renewals.end()) {
                    Need(existing->second.fingerprint == fp, 11, "renew ID content conflict");
                    reply.result = LeaseView(l);
                    const auto now = MonoNs();
                    reply.result->remaining_lease_ms =
                        now < existing->second.expires ? (existing->second.expires - now) / ms : 0;
                    reply.result->replayed = true;
                } else {
                    Need(acquisitions.size() + renewals.size() < 1024,
                         6,
                         "network idempotency capacity exhausted");
                    l.expires = MonoNs() + leaseTime;
                    renewals.emplace(key, Renewal{fp, l.expires, MonoNs() + tombstone});
                    reply.result = LeaseView(l);
                }
            });
    }
    Reply<ReleaseNetworkResult> ReleaseNetwork(const McuCall& call,
                                               const ReleaseNetworkArgs& args) {
        return Execute<ReleaseNetworkResult>(
            call, false, "NETWORK_MANAGER", [&](auto& reply, auto&, const auto& peer) {
                std::shared_ptr<Acquisition> a;
                Lease* l = nullptr;
                if (args.lease_token) {
                    auto found = leases.find(Identifier(*args.lease_token, 128));
                    Need(found != leases.end(), 14, "unknown or revoked token");
                    Need(found->second.owner == peer.instance, 2, "token belongs to another owner");
                    l = &found->second;
                    CheckGenerations(args.generation, nets.at(l->network));
                    a = acquisitions.at(Key(peer.instance, l->acquire));
                } else {
                    Need(args.acquire_id.has_value(), 1, "acquire ID required");
                    auto id = Identifier(*args.acquire_id);
                    auto key = Key(peer.instance, id);
                    auto found = acquisitions.find(key);
                    if (found == acquisitions.end()) {
                        Need(acquisitions.size() + renewals.size() < 1024,
                             6,
                             "network idempotency capacity exhausted");
                        a = std::make_shared<Acquisition>();
                        a->owner = peer.instance;
                        a->id = id;
                        a->state = "CANCELLED";
                        a->terminalAt = MonoNs();
                        acquisitions.emplace(key, a);
                    } else {
                        a = found->second;
                        if (!a->token.empty() && leases.count(a->token))
                            l = &leases.at(a->token);
                    }
                }
                // Duplicate Release and unrelated network traffic cannot move this acquisition's
                // final-demand anchor.
                const bool endedDemand = a->state == "PENDING" || (l && l->state == "ACTIVE");
                if (l && l->state == "ACTIVE")
                    l->state = "REVOKED";
                a->state = "CANCELLED";
                a->retryable = false;
                if (endedDemand || !a->terminalAt)
                    a->terminalAt = MonoNs();
                reply.result = ReleaseNetworkResult{
                    true, "RELEASED", !a->network.empty() ? nets.at(a->network).pins : 0};
                changed.notify_all();
            });
    }
    Reply<TransferResult> BeginTransfer(const McuCall& call, const BeginTransferArgs& supplied) {
        return Execute<TransferResult>(
            call, false, "DIAG_BRIDGE", [&](auto& reply, auto& lock, const auto& peer) {
                auto args = supplied;
                Need(ready && transport, 4, "CAN transport not ready");
                Need(call.call_deadline_mono_ns <= MonoNs() + 5000 * ms,
                     1,
                     "Begin call deadline exceeds5s");
                const auto operation = Identifier(args.operation_id);
                Need(args.expected_profile_revision == 1, 16, "profile revision mismatch");
                const auto addressing = Identifier(args.addressing);
                Need(addressing == "PHYSICAL" || addressing == "FUNCTIONAL",
                     1,
                     "unsupported addressing");
                const auto& uds = args.uds;
                Need(!uds.empty() && uds.size() <= 4095, 1, "invalid UDS PDU length");
                Need(addressing != "FUNCTIONAL" || uds.size() <= 7,
                     1,
                     "functional PDU exceeds selected single-frame profile");
                const auto txBudget = args.tx_budget_ms, lifetime = args.lifetime_ms;
                Need(txBudget >= 1 && txBudget <= 5000 && lifetime >= 1 && lifetime <= 30000,
                     1,
                     "invalid transfer budget");
                auto& branches = args.branches;
                Need(!branches.empty() && branches.size() <= 2 &&
                         (addressing != "PHYSICAL" || branches.size() == 1),
                     1,
                     "invalid branches");
                std::sort(branches.begin(),
                          branches.end(),
                          [](const TransferBranch& a, const TransferBranch& b) {
                              return a.bus_id < b.bus_id;
                          });
                const auto fp = Fingerprint(args), key = Key(peer.instance, operation);
                if (transfers.count(key)) {
                    auto t = transfers.at(key);
                    Need(t->fingerprint == fp, 18, "operation ID content conflict");
                    reply.result = TransferView(t);
                    reply.result->replayed = true;
                } else {
                    Need(transfers.size() < 1024, 6, "Begin idempotency capacity exhausted");
                    Need(!active, 5, "main transfer slot busy");
                    auto t = std::make_shared<Transfer>();
                    t->owner = peer.instance;
                    t->operation = operation;
                    t->fingerprint = fp;
                    t->id = nextTransfer++;
                    t->expiry = MonoNs() + lifetime * ms;
                    struct Send {
                        unsigned bus, tx, rx;
                    };
                    std::vector<Send> sends;
                    unsigned previousBus = 0;
                    for (const auto& branch : branches) {
                        auto bus = branch.bus_id;
                        Need(bus == 1 || bus == 2, 1, "unknown bus");
                        Need(bus != previousBus, 1, "duplicate bus branch");
                        previousBus = bus;
                        auto name = Identifier(branch.network_id);
                        Need(name == Network(bus), 1, "bus/network mismatch");
                        auto& net = nets.at(name);
                        Need(!net.guardFault, 33, "channel quarantined until restart");
                        Need(net.pins == 0, 33, "channel quiet guard active");
                        Need(net.state == "READY", 10, "network not ready");
                        auto token = Identifier(branch.lease_token, 128);
                        auto lease = leases.find(token);
                        Need(lease != leases.end(), 14, "unknown token");
                        Need(lease->second.network == name && lease->second.epoch == net.epoch,
                             15,
                             "token network generation mismatch");
                        Need(lease->second.state == "ACTIVE",
                             lease->second.state == "EXPIRED" ? 13 : 14,
                             "token not active");
                        CheckGenerations(branch.generation, net);
                        if (addressing == "PHYSICAL") {
                            Need(branch.target_id.has_value(), 1, "physical target required");
                            const auto target = *branch.target_id;
                            auto source = std::find_if(
                                configured.begin(), configured.end(), [&](CanSource s) {
                                    return s.bus == bus && s.responder == target;
                                });
                            Need(source != configured.end(),
                                 1,
                                 "unknown configured physical target");
                            t->sources.push_back(*source);
                            sends.push_back({bus, source->tx, source->rx});
                        } else {
                            Need(branch.group_id && *branch.group_id == 1,
                                 1,
                                 "unknown functional group");
                            for (auto source : configured)
                                if (source.bus == bus)
                                    t->sources.push_back(source);
                            sends.push_back({bus, 0x7df, 0});
                        }
                        t->networks.insert(name);
                        t->leaseTokens.insert(token);
                    }
                    Need(t->sources.size() <= 8, 6, "responder capacity exceeded");
                    for (auto& source : t->sources)
                        source.generation = t->id;
                    Need(call.call_deadline_mono_ns > MonoNs() + 20 * ms,
                         7,
                         "Begin deadline elapsed before receiver admission");
                    const auto armed = transport->Arm(t->sources);
                    Need(armed.code == 0, armed.code, "receiver arm failed before wire dispatch");
                    struct ArmRollback {
                        ICanTransport* value;
                        bool committed = false;
                        ~ArmRollback() {
                            if (!committed)
                                value->Disarm();
                        }
                    } rollback{transport.get()};
                    transfers.emplace(key, t);
                    active = t;
                    for (const auto& name : t->networks)
                        ++nets.at(name).pins;
                    for (const auto& token : t->leaseTokens)
                        ++leases.at(token).pins;
                    rollback.committed = true;
                    t->state = "TRANSMITTING";
                    const auto txDeadline = std::min({call.call_deadline_mono_ns - 20 * ms,
                                                      t->expiry,
                                                      MonoNs() + txBudget * ms});
                    ++txMain;
                    lock.unlock();
                    unsigned failure = 0;
                    for (const auto& send : sends) {
                        if (failure) {
                            std::lock_guard<std::mutex> state(mutex);
                            t->tx.push_back({send.bus, failure, Name(failure), "", "NOT_SENT", 0});
                            continue;
                        }
                        auto sent = transport->Transmit(
                            send.bus, send.tx, send.rx, uds, txDeadline, t->cancel);
                        std::lock_guard<std::mutex> state(mutex);
                        t->tx.push_back({send.bus,
                                         sent.code,
                                         Name(sent.code),
                                         sent.detail.substr(0, 256),
                                         sent.code ? "FAILED" : "CONFIRMED",
                                         sent.completed_ns});
                        if (sent.code)
                            failure = sent.code;
                    }
                    lock.lock();
                    if (failure) {
                        Terminal(t, failure);
                        reply.code = failure;
                    } else if (t->state == "TRANSMITTING")
                        t->state = "RECEIVING";
                    reply.result = TransferView(t);
                    reply.result->partial_dispatch = failure && sends.size() > 1;
                    changed.notify_all();
                }
            });
    }
    Reply<ReadChunkResult> ReadChunk(const McuCall& call, const ReadChunkArgs& args) {
        return Execute<ReadChunkResult>(
            call, false, "DIAG_BRIDGE", [&](auto& reply, auto& lock, const auto& peer) {
                auto t = Find(args.transfer, peer);
                const auto cursor = args.cursor;
                const auto wait = args.max_wait_ms;
                Need(wait <= 1000, 1, "read wait exceeds1000ms");
                const auto until =
                    std::min(call.call_deadline_mono_ns - 20 * ms, MonoNs() + wait * ms);
                for (;;) {
                    Tick();
                    Need(t->state != "CLOSED", 32, "transfer data handle closed");
                    Need(!t->acked || cursor > *t->acked, 28, "record cursor already acknowledged");
                    Need(cursor <= t->nextUnread, 29, "cursor skips unread records");
                    if (cursor == t->next && t->state == "TERMINAL_RETAINED") {
                        reply.code = 35;
                        reply.result = ReadChunkResult{{}, t->state};
                        break;
                    }
                    bool delay = false;
                    if (faults.read_delay_after_chunks &&
                        t->uniqueReadData >= *faults.read_delay_after_chunks &&
                        faults.read_delay_ms > 0 && t->records.count(cursor) &&
                        t->records.at(cursor)[2] == 1) {
                        if (!t->readDelayUntil)
                            t->readDelayUntil = MonoNs() + faults.read_delay_ms * ms;
                        delay = MonoNs() < t->readDelayUntil;
                    }
                    auto record = t->records.find(cursor);
                    if (record != t->records.end() && !delay) {
                        reply.result = ReadChunkResult{record->second, {}};
                        if (cursor == t->nextUnread) {
                            ++t->nextUnread;
                            if (record->second[2] == 1)
                                ++t->uniqueReadData;
                        }
                        break;
                    }
                    if (MonoNs() >= until) {
                        reply.code = MonoNs() >= call.call_deadline_mono_ns ? 7 : 27;
                        reply.result = ReadChunkResult{{}, t->state};
                        break;
                    }
                    changed.wait_for(lock, std::chrono::milliseconds(2));
                }
            });
    }
    Reply<AckRecordsResult> AckRecords(const McuCall& call, const AckRecordsArgs& args) {
        return Execute<AckRecordsResult>(
            call, false, "DIAG_BRIDGE", [&](auto& reply, auto&, const auto& peer) {
                auto t = Find(args.transfer, peer);
                Need(t->state != "CLOSED", 32, "transfer data handle closed");
                const auto sequence = args.through_sequence;
                Need(sequence < t->nextUnread, 29, "cannot ACK unread record");
                if (!t->acked || sequence > *t->acked)
                    t->acked = sequence;
                for (auto it = t->credits.begin(); it != t->credits.end();) {
                    if (it->second.end <= *t->acked) {
                        t->dataBytes -= it->second.bytes;
                        for (auto record = t->records.begin(); record != t->records.end();) {
                            unsigned response = 0;
                            for (unsigned i = 36; i < 40; ++i)
                                response = (response << 8) | record->second[i];
                            if (record->second[2] == 1 && response == it->first) {
                                --t->dataRecords;
                                record = t->records.erase(record);
                            } else
                                ++record;
                        }
                        it = t->credits.erase(it);
                    } else
                        ++it;
                }
                for (auto it = t->records.begin(); it != t->records.end();)
                    if (it->first <= *t->acked && it->second[2] != 1)
                        it = t->records.erase(it);
                    else
                        ++it;
                reply.result = AckRecordsResult{*t->acked, t->dataBytes, t->credits.size()};
            });
    }
    Reply<TransferResult> GetTransfer(const McuCall& call, const TransferSelector& args) {
        return Execute<TransferResult>(
            call, false, "DIAG_BRIDGE", [&](auto& reply, auto&, const auto& peer) {
                reply.result = TransferView(Find(args, peer));
            });
    }
    Reply<TransferResult> CloseTransfer(const McuCall& call, const TransferSelector& args) {
        return Execute<TransferResult>(
            call, false, "DIAG_BRIDGE", [&](auto& reply, auto&, const auto& peer) {
                auto t = Find(args, peer);
                Close(t);
                reply.result = TransferView(t);
                reply.result->control_accepted = true;
            });
    }
    Reply<TransferResult> CancelTransfer(const McuCall& call, const TransferSelector& args) {
        return Execute<TransferResult>(
            call, false, "DIAG_BRIDGE", [&](auto& reply, auto&, const auto& peer) {
                auto t = Find(args, peer);
                Terminal(t, 31);
                reply.result = TransferView(t);
                reply.result->control_accepted = true;
            });
    }
    Reply<MaintenanceResult> SendMaintenance(const McuCall& call, const SendMaintenanceArgs& args) {
        return Execute<MaintenanceResult>(
            call, false, "NETWORK_MANAGER", [&](auto& reply, auto& lock, const auto& peer) {
                Need(ready && transport, 4, "transport unavailable");
                Need(call.call_deadline_mono_ns <= MonoNs() + 100 * ms,
                     1,
                     "maintenance deadline exceeds100ms");
                Need(args.uds == ipc::Bytes({0x3e, 0x80}),
                     1,
                     "only functional3E80 maintenance supported");
                const auto bus = args.bus_id, group = args.group_id;
                Need((bus == 1 || bus == 2) && group == 1, 1, "unknown maintenance group");
                auto token = Identifier(args.lease_token, 128);
                auto found = leases.find(token);
                Need(found != leases.end() && found->second.owner == peer.instance,
                     2,
                     "maintenance token not owned");
                Need(found->second.network == Network(bus) && found->second.state == "ACTIVE",
                     10,
                     "maintenance network not ready");
                auto key = std::make_pair(bus, group);
                Need(!maintenance.count(key) || MonoNs() >= maintenance.at(key) + 500 * ms,
                     5,
                     "maintenance rate limit");
                maintenance[key] = MonoNs();
                ++txMaintenance;
                lock.unlock();
                std::atomic<bool> no{false};
                auto sent = transport->Transmit(
                    bus, 0x7df, 0, {0x3e, 0x80}, call.call_deadline_mono_ns - 20 * ms, no);
                lock.lock();
                reply.code = sent.code;
                reply.result = MaintenanceResult{sent.completed_ns};
            });
    }
};
MCUMgr::MCUMgr(ipc::rpc::Binder binder) : impl_(std::make_shared<Impl>(binder)) {
    binder.onDisconnect([weak = std::weak_ptr<Impl>(impl_)](ipc::EndpointId endpoint) {
        if (auto state = weak.lock())
            state->Disconnect(endpoint);
    });
}
std::shared_ptr<MCUMgr> MCUMgr::create(ipc::rpc::Binder binder) {
    (void)security::InstanceId(); // Validate trusted configuration before publication.

    return std::make_shared<MCUMgr>(binder);
}
MCUMgr::~MCUMgr() {
    Stop();
}
void MCUMgr::Stop() {
    if (impl_)
        impl_->Stop();
}
Reply<CapabilitiesResult> MCUMgr::GetCapabilities(const McuCall& call, const EmptyArgs& args) {
    return impl_->GetCapabilities(call, args);
}
Reply<NetworkStateResult> MCUMgr::GetNetworkState(const McuCall& call,
                                                  const GetNetworkStateArgs& args) {
    return impl_->GetNetworkState(call, args);
}
Reply<LeaseResult> MCUMgr::AcquireNetwork(const McuCall& call, const AcquireNetworkArgs& args) {
    return impl_->AcquireNetwork(call, args);
}
Reply<LeaseResult> MCUMgr::RenewNetwork(const McuCall& call, const RenewNetworkArgs& args) {
    return impl_->RenewNetwork(call, args);
}
Reply<ReleaseNetworkResult> MCUMgr::ReleaseNetwork(const McuCall& call,
                                                   const ReleaseNetworkArgs& args) {
    return impl_->ReleaseNetwork(call, args);
}
Reply<TransferResult> MCUMgr::BeginTransfer(const McuCall& call, const BeginTransferArgs& args) {
    return impl_->BeginTransfer(call, args);
}
Reply<ReadChunkResult> MCUMgr::ReadChunk(const McuCall& call, const ReadChunkArgs& args) {
    return impl_->ReadChunk(call, args);
}
Reply<AckRecordsResult> MCUMgr::AckRecords(const McuCall& call, const AckRecordsArgs& args) {
    return impl_->AckRecords(call, args);
}
Reply<TransferResult> MCUMgr::GetTransfer(const McuCall& call, const TransferSelector& args) {
    return impl_->GetTransfer(call, args);
}
Reply<TransferResult> MCUMgr::CloseTransfer(const McuCall& call, const TransferSelector& args) {
    return impl_->CloseTransfer(call, args);
}
Reply<TransferResult> MCUMgr::CancelTransfer(const McuCall& call, const TransferSelector& args) {
    return impl_->CancelTransfer(call, args);
}
Reply<MaintenanceResult> MCUMgr::SendMaintenance(const McuCall& call,
                                                 const SendMaintenanceArgs& args) {
    return impl_->SendMaintenance(call, args);
}
Reply<StatsResult> MCUMgr::GetStats(const McuCall& call, const EmptyArgs& args) {
    return impl_->GetStats(call, args);
}
Reply<ConfigureFaultsResult> MCUMgr::ConfigureFaults(const McuCall& call,
                                                     const FaultSettings& args) {
    return impl_->ConfigureFaults(call, args);
}
} // namespace tcu::mcu::service
