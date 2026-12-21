#define IPC_LOG_CLASS "ADAMgr"
#include "ADAMgr.h"
#include "ADAInputMgr.h"
#include "Binder.h"
#include "IMCUMgr.h"
#include "IRemoteDiagMgr.h"
#include "ProtocolMessage.h"
#include "UdsValidation.h"
#include "services/Deadline.h"
#include "services/LinuxIds.h"
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <ipc/log/Log.h>
#include <map>
#include <mutex>
#include <set>
#include <stdexcept>

namespace tcu::ada::service {
namespace {
namespace remote = tcu::remotediag;
namespace mcu = tcu::mcu;
constexpr timing::Deadline ms = 1000000;
constexpr auto cleanupReserve = 650 * ms;
constexpr std::size_t maxResultBytes = 24576, maxPdus = 6;
struct Failure : std::runtime_error {
    Error code;
    Failure(Error value, const std::string& message) : std::runtime_error(message), code(value) {
    }
};
bool Identifier(const std::string& value) {
    return !value.empty() && value.size() <= 64 &&
        std::all_of(
            value.begin(), value.end(), [](unsigned char c) { return c >= 32 && c <= 126; });
}
Result ResultFor(const std::string& id, Error error, std::string detail = {}) {
    Result result;
    result.request_id = id;
    result.error = error;
    result.detail = std::move(detail);
    return result;
}
std::map<std::uint16_t, std::size_t>
LocalDidLengths(const std::map<std::uint16_t, std::uint16_t>& metadata) {
    std::map<std::uint16_t, std::size_t> lengths{
        {0xf190, 17}, {0xf189, 8}, {0x0100, 2}, {0x0101, 4}};
    if (metadata.size() > 8)
        throw Failure(Error::InvalidResponse, "Invalid local DID catalog metadata");
    for (const auto& item : metadata) {
        const auto known = lengths.find(item.first);
        if (known != lengths.end()) {
            if (item.second != known->second)
                throw Failure(Error::InvalidResponse,
                              "Local static DID length differs from configured catalog");
        } else {
            if (item.first < 0xf300 || item.first > 0xf303 || item.second < 1 || item.second > 32)
                throw Failure(Error::InvalidResponse,
                              "Local dynamic DID metadata outside selected profile");
            lengths.emplace(item.first, item.second);
        }
    }
    return lengths;
}
std::string Source(unsigned bus, unsigned responder) {
    if (bus == 1 && responder == 1)
        return "ECU_A";
    if (bus == 1 && responder == 2)
        return "ECU_B";
    if (bus == 2 && responder == 257)
        return "ECU_C";
    return "UNKNOWN";
}
struct Plan {
    bool local = false, functional = false, extended = false, firstPositive = false;
    std::uint32_t receiveMs = 1000;
    ipc::Bytes uds;
    std::vector<remote::Branch> branches;
    std::vector<remote::Source> sources;
};
Plan Resolve(const Request& request) {
    if (!Identifier(request.request_id) || !Identifier(request.target) ||
        (request.addressing != Addressing::Physical &&
         request.addressing != Addressing::Functional) ||
        request.uds_request.empty() || request.uds_request.size() > maxUdsBytes)
        throw Failure(Error::InvalidRequest,
                      "Missing or invalid tester identity/target/addressing/UDS");
    Plan plan;
    plan.uds = request.uds_request;
    plan.functional = request.addressing == Addressing::Functional;
    auto branch = [&](std::uint16_t bus, std::uint16_t target, std::uint16_t group) {
        plan.branches.push_back({bus, bus == 1 ? "PN_CAN_1" : "PN_CAN_2", {}, target, group});
    };
    auto source = [&](std::uint16_t bus, std::uint16_t id) { plan.sources.push_back({bus, id}); };
    if (request.target == "CURRENT_TCU")
        plan.local = true;
    else if (request.target == "ECU_A" && !plan.functional) {
        branch(1, 1, 0);
        source(1, 1);
    } else if (request.target == "ECU_B" && !plan.functional) {
        branch(1, 2, 0);
        source(1, 2);
    } else if (request.target == "ECU_C" && !plan.functional) {
        branch(2, 257, 0);
        source(2, 257);
    } else if (request.target == "GROUP_CAN_1" && plan.functional) {
        branch(1, 0, 1);
        source(1, 1);
        source(1, 2);
    } else if (request.target == "GROUP_ALL" && plan.functional) {
        branch(1, 0, 1);
        branch(2, 0, 1);
        source(1, 1);
        source(1, 2);
        source(2, 257);
    } else
        throw Failure(Error::UnknownTarget,
                      "Target/addressing combination has no selected configuration");
    const auto sid = plan.uds[0];
    switch (sid) {
    case 0x22: {
        if (plan.uds.size() < 3 || plan.uds.size() % 2 == 0)
            throw Failure(Error::InvalidRequest, "RDBI requires complete two-byte DIDs");
        if (plan.local) {
            if (plan.uds.size() > 9)
                throw Failure(Error::InvalidRequest,
                              "Local RDBI supports at most four DID occurrences");
            break;
        }
        if (plan.uds.size() != 3)
            throw Failure(Error::UnsupportedOperation,
                          "External operation policy supports one DID per request");
        const auto did = static_cast<unsigned>((plan.uds[1] << 8) | plan.uds[2]);
        if (plan.functional && did != 0xf190)
            throw Failure(Error::UnsupportedOperation, "No functional policy for selected DID");
        plan.firstPositive = plan.functional;
        plan.extended = did == 0xf1a0 || did == 0xf1a1 || did == 0xf1a2 || did == 0xf200;
        if (did == 0xf1a0 || did == 0xf1a2 || did == 0xf200)
            plan.receiveMs = 5000;
        break;
    }
    case 0x19:
        if (plan.uds.size() < 2)
            throw Failure(Error::InvalidRequest, "ReadDTCInformation subfunction missing");
        if ((plan.uds[1] & (plan.local ? 0x7f : 0xff)) < 1 ||
            (plan.uds[1] & (plan.local ? 0x7f : 0xff)) > 3)
            throw Failure(Error::UnsupportedOperation, "No selected DTC subfunction policy");
        if (plan.uds.size() != ((plan.uds[1] & 0x7f) == 3 ? 2U : 3U))
            throw Failure(Error::InvalidRequest, "Invalid DTC request length");
        break;
    case 0x10:
        if (plan.functional || plan.uds.size() != 2 || (plan.uds[1] != 1 && plan.uds[1] != 3))
            throw Failure(Error::UnsupportedOperation,
                          "Only physical default/extended session requests are selected");
        break;
    case 0x11:
        if (plan.functional || plan.uds.size() != 2 || plan.uds[1] != 1)
            throw Failure(Error::UnsupportedOperation,
                          "Only physical ECUReset response simulation is selected");
        break;
    case 0x3e:
        if (plan.functional || plan.uds.size() != 2 || plan.uds[1] != 0)
            throw Failure(Error::UnsupportedOperation,
                          "Only physical unsuppressed TesterPresent request is selected");
        break;
    case 0x2c:
        if ((!plan.local && plan.functional) || plan.uds.size() < 2 ||
            (plan.uds[1] & (plan.local ? 0x7f : 0xff)) < 1 ||
            (plan.uds[1] & (plan.local ? 0x7f : 0xff)) > 3)
            throw Failure(Error::UnsupportedOperation,
                          "Dynamic DID operation profile is unsupported");
        break;
    default:
        throw Failure(Error::UnsupportedOperation, "SID has no selected operation policy");
    }
    return plan;
}
} // namespace
struct ADAMgr::Impl {
    explicit Impl(ipc::rpc::Binder value) : binder(value) {
    }
    ipc::rpc::Binder binder;
    std::mutex mutex;
    std::condition_variable changed;
    struct Waiter {
        std::uint64_t ticket;
        ipc::EndpointId endpoint;
        bool disconnected = false;
    };
    std::deque<std::shared_ptr<Waiter>> queue;
    std::set<std::string> requestKeys;
    std::string activeRemoteRequest;
    ipc::EndpointId activePeer = 0;
    std::uint64_t nextTicket = 0;
    bool active = false;
    std::atomic<bool> stopping{false}, ownerLost{false};
    std::atomic<std::uint64_t> dispatched{0};
    struct Resources {
        std::string boot;
        std::uint32_t revision = 1;
        std::vector<mcu::ReleaseNetworkArgs> grants;
        std::string context, contextRequest, cleanupError;
        bool guardDue = false;
    };
    void CheckTime(timing::Deadline deadline) const {
        if (stopping || ownerLost)
            throw Failure(Error::Cancelled, "ADA stopped or tester disconnected");
        if (timing::NowNs() >= deadline)
            throw Failure(Error::ResponseTimeout, "Request deadline reached; no retransmission");
    }
    void Wait(timing::Deadline deadline, unsigned milliseconds) {
        const auto end = std::min(deadline, timing::NowNs() + milliseconds * ms);
        std::unique_lock<std::mutex> lock(mutex);
        changed.wait_until(lock,
                           std::chrono::steady_clock::time_point(std::chrono::nanoseconds(end)),
                           [&] { return stopping || ownerLost; });
        lock.unlock();
        CheckTime(deadline);
    }
    mcu::McuCall
    Call(Resources& resources, timing::Deadline outer, unsigned ceilingMs, bool cleanup = false) {
        if (!cleanup)
            CheckTime(outer);
        const auto end = std::min(outer, timing::NowNs() + (ceilingMs + 20) * ms);
        if (end <= timing::NowNs())
            throw Failure(Error::ResponseTimeout, "MCU operation deadline reached");
        mcu::McuCall call;
        call.rpc_id = ids::Uuid();
        call.caller_instance_id = "endpoint-" + std::to_string(binder.identity());
        call.call_deadline_mono_ns = end;
        if (!resources.boot.empty())
            call.expected_mcu_boot_id = resources.boot;
        return call;
    }
    auto Mcu(const mcu::McuCall& call) {
        return binder.getService<mcu::MCUApi>(mcu::MCUApi::name,
                                              timing::Remaining(call.call_deadline_mono_ns));
    }
    template <class T>
    void
    Validate(const Resources& resources, const mcu::McuCall& call, const mcu::Reply<T>& reply) {
        if (reply.rpc_id != call.rpc_id || reply.code > 35)
            throw Failure(Error::RemoteError, "Invalid MCU reply identity");
        if (!resources.boot.empty() && reply.mcu_boot_id != resources.boot)
            throw Failure(Error::Interrupted, "MCU boot generation changed");
    }
    auto Remote(timing::Deadline deadline, bool cleanup = false) {
        if (!cleanup)
            CheckTime(deadline);
        if (timing::NowNs() >= deadline)
            throw Failure(Error::ResponseTimeout, "RemoteDiag deadline reached");
        return binder.getService<remote::RemoteDiagApi>(remote::RemoteDiagApi::name,
                                                        timing::Remaining(deadline));
    }
    void CloseContext(Resources& resources, timing::Deadline deadline, bool cancel) {
        if (resources.context.empty())
            return;
        try {
            if (cancel) {
                const auto end = std::min(deadline, timing::NowNs() + 120 * ms);
                const auto reply =
                    Remote(end, true).Cancel({resources.contextRequest, resources.context, end});
                if (reply.error != remote::Error::Ok &&
                    reply.error != remote::Error::UnknownContext)
                    resources.cleanupError = remote::ToString(reply.error);
            }
            const auto end = std::min(deadline, timing::NowNs() + 120 * ms);
            const auto reply =
                Remote(end, true).Close({resources.contextRequest, resources.context, end});
            if (reply.error != remote::Error::Ok && reply.error != remote::Error::UnknownContext)
                resources.cleanupError = remote::ToString(reply.error);
            if (!reply.cleanup_error.empty())
                resources.cleanupError = reply.cleanup_error;
        } catch (const std::exception&) {
            resources.cleanupError = "Backend cleanup outcome uncertain";
        }
        resources.context.clear();
        resources.guardDue = true;
    }
    void Cleanup(Resources& resources, timing::Deadline outer, bool cancel) {
        CloseContext(resources, outer, cancel);
        if (resources.guardDue && !stopping && !ownerLost && timing::NowNs() + 250 * ms < outer) {
            try {
                Wait(outer, 250);
            } catch (...) {
            }
            resources.guardDue = false;
        }
        for (auto it = resources.grants.rbegin(); it != resources.grants.rend(); ++it) {
            try {
                const auto call = Call(resources, outer, 100, true);
                const auto result = Mcu(call).ReleaseNetwork(call, *it);
                Validate(resources, call, result);
                if (result.code)
                    resources.cleanupError = result.error;
            } catch (const std::exception&) {
                resources.cleanupError = "Network release outcome uncertain";
            }
        }
        resources.grants.clear();
    }
    void Acquire(Plan& plan, Resources& resources, timing::Deadline deadline) {
        const auto call = Call(resources, deadline, 100);
        const auto capabilities = Mcu(call).GetCapabilities(call, {});
        Validate(resources, call, capabilities);
        if (capabilities.code || !capabilities.result)
            throw Failure(Error::NetworkPreparationFailed, capabilities.error);
        resources.boot = capabilities.mcu_boot_id;
        resources.revision = capabilities.result->profile_revision;
        if (resources.revision != 1)
            throw Failure(Error::ConfigurationError, "Unsupported MCU profile revision");
        for (auto& branch : plan.branches) {
            mcu::AcquireNetworkArgs args;
            args.network_id = branch.network_id;
            args.acquire_id = ids::Uuid();
            args.expected_profile_revision = resources.revision;
            mcu::ReleaseNetworkArgs revoke;
            revoke.acquire_id = args.acquire_id;
            bool acquired = false;
            for (unsigned attempt = 1; attempt <= 3; ++attempt) {
                CheckTime(deadline);
                args.attempt_no = attempt;
                mcu::Reply<mcu::LeaseResult> reply;
                try {
                    const auto acquireCall = Call(resources, deadline, 2000);
                    reply = Mcu(acquireCall).AcquireNetwork(acquireCall, args);
                    Validate(resources, acquireCall, reply);
                } catch (...) {
                    resources.grants.push_back(revoke); // Lost reply may conceal a committed lease.
                    throw;
                }
                if (!reply.code) {
                    if (!reply.result || reply.result->lease_token.empty() ||
                        reply.result->state != "READY") {
                        resources.grants.push_back(revoke);
                        throw Failure(Error::NetworkPreparationFailed,
                                      "MCU did not return a committed READY grant");
                    }
                    const auto& grant = *reply.result;
                    revoke.lease_token = grant.lease_token;
                    revoke.acquire_id.reset();
                    revoke.generation.server_generation = grant.server_generation;
                    revoke.generation.profile_generation = grant.profile_generation;
                    revoke.generation.network_epoch = grant.network_epoch;
                    resources.grants.push_back(revoke);
                    branch.lease_token = grant.lease_token;
                    acquired = true;
                    break;
                }
                if (reply.error != "NETWORK_START_FAILED" || attempt == 3) {
                    if (reply.error != "NETWORK_START_FAILED")
                        resources.grants.push_back(revoke);
                    throw Failure(Error::NetworkPreparationFailed, reply.error);
                }
                Wait(deadline, attempt == 1 ? 200 : 400);
            }
            if (!acquired)
                throw Failure(Error::NetworkPreparationFailed, "Network could not become READY");
        }
    }
    Result Collect(const Plan& plan,
                   Resources& resources,
                   const ipc::Bytes& uds,
                   const std::string& requestId,
                   timing::Deadline outer,
                   unsigned windowMs) {
        const auto workEnd = outer - cleanupReserve;
        CheckTime(workEnd);
        struct ActiveRemote {
            Impl& self;
            ActiveRemote(Impl& value, const std::string& id) : self(value) {
                std::lock_guard<std::mutex> lock(self.mutex);
                self.activeRemoteRequest = id;
            }
            ~ActiveRemote() {
                std::lock_guard<std::mutex> lock(self.mutex);
                self.activeRemoteRequest.clear();
            }
        } activeRemote(*this, requestId);
        auto output = ResultFor(
            requestId, Error::ResponseTimeout, "No complete ECU response in configured window");
        remote::ExecutionRequest request;
        request.request_id = requestId;
        request.route = plan.local ? remote::Route::Local : remote::Route::External;
        request.addressing =
            plan.functional ? remote::Addressing::Functional : remote::Addressing::Physical;
        request.uds_request = uds;
        request.caller_deadline = workEnd;
        request.receive_deadline = workEnd;
        request.receive_window_ms = windowMs;
        request.timer_start =
            plan.local ? remote::TimerStart::LocalDispatch : remote::TimerStart::ConfirmedTx;
        request.lifetime_ms = static_cast<unsigned>(std::min<timing::Deadline>(
            15000, std::max<timing::Deadline>(1, (workEnd - timing::NowNs()) / ms)));
        if (!plan.local) {
            request.expected_mcu_boot_id = resources.boot;
            request.expected_profile_revision = resources.revision;
            request.branches = plan.branches;
            request.allowed_sources = plan.sources;
        }
        std::set<std::pair<unsigned, unsigned>> completed;
        std::size_t byteCount = 0;
        bool negative = false, first = true;
        auto receiveEnd = std::min(workEnd, timing::NowNs() + windowMs * ms);
        for (;;) {
            if (stopping || ownerLost || timing::NowNs() >= workEnd) {
                output.error = stopping || ownerLost ? Error::Cancelled : Error::ResponseTimeout;
                output.detail = "Execution stopped or absolute request deadline reached";
                return output;
            }
            remote::ExecutionResult reply;
            try {
                if (first)
                    reply = Remote(workEnd).Execute(request);
                else
                    reply = Remote(workEnd).ContinueReceive(
                        {requestId, resources.context, workEnd, receiveEnd});
            } catch (const ipc::rpc::Error& error) {
                output.error = error.code() == ipc::rpc::ErrorCode::Timeout
                    ? Error::ResponseTimeout
                    : Error::BackendUnavailable;
                output.detail = "Dependent RPC failed; diagnostic request was not replayed";
                // Cancel by stable request identity if Execute's reply, including
                // its context handle, was lost after downstream admission.
                if (resources.context.empty()) {
                    try {
                        const auto end = std::min(outer, timing::NowNs() + 120 * ms);
                        const auto cancelled = Remote(end, true).Cancel({requestId, {}, end});
                        if (cancelled.error != remote::Error::Ok &&
                            cancelled.error != remote::Error::UnknownContext)
                            resources.cleanupError = remote::ToString(cancelled.error);
                    } catch (...) {
                        resources.cleanupError = "Backend cleanup outcome uncertain";
                    }
                }
                return output;
            } catch (const std::exception&) {
                output.error = Error::InvalidResponse;
                output.detail = "Invalid RemoteDiag API reply";
                return output;
            }
            if (reply.request_id != requestId) {
                output.error = Error::InvalidResponse;
                output.detail = "RemoteDiag result identity mismatch";
                return output;
            }
            if (!reply.context_id.empty()) {
                resources.context = reply.context_id;
                resources.contextRequest = requestId;
            }
            if (stopping || ownerLost) {
                output.error = Error::Cancelled;
                output.detail = "ADA execution interrupted";
                return output;
            }
            if (first && reply.receive_deadline)
                receiveEnd = std::min(workEnd, reply.receive_deadline);
            first = false;
            if (plan.local && reply.error == remote::Error::Ok && reply.suppressed) {
                const bool maySuppress = plan.functional ||
                    ((uds[0] == 0x19 || uds[0] == 0x2c) && uds.size() >= 2 && (uds[1] & 0x80));
                if (!maySuppress || !reply.responses.empty()) {
                    output.error = Error::InvalidResponse;
                    output.detail = "Invalid suppressed local result";
                } else {
                    output.error = Error::Ok;
                    output.detail = "Local operation completed with UDS response suppressed";
                    output.suppressed = true;
                }
                return output;
            }
            const auto lengths = plan.local
                ? LocalDidLengths(reply.did_lengths)
                : std::map<std::uint16_t, std::size_t>{
                      {0xf190, 17}, {0xf1a0, 4092}, {0xf1a1, 17}, {0xf1a2, 4092}, {0xf200, 4092}};
            bool physicalFinal = false;
            for (const auto& raw : reply.responses) {
                const auto bus = raw.bus_id, source = raw.responder_id;
                const auto name = Source(bus, source);
                const bool selected = plan.local
                    ? (!bus && !source)
                    : std::any_of(plan.sources.begin(),
                                  plan.sources.end(),
                                  [&](const remote::Source& item) {
                                      return item.bus_id == bus && item.responder_id == source;
                                  });
                if (raw.uds.empty() || raw.uds.size() > 4095) {
                    output.error = Error::InvalidResponse;
                    output.detail = "Missing or oversized raw ECU response";
                    return output;
                }
                if (output.responses.size() >= maxPdus ||
                    raw.uds.size() > maxResultBytes - byteCount) {
                    output.error = Error::ResourceExhausted;
                    output.detail = "Final response collection exceeds configured capacity";
                    return output;
                }
                byteCount += raw.uds.size();
                auto validation = ValidateResponse(uds, raw.uds, lengths);
                if (!selected || (!plan.local && name == "UNKNOWN"))
                    validation = {ResponseKind::Invalid,
                                  "Response ECU/source is outside the resolved plan"};
                output.responses.push_back({plan.local ? "CURRENT_TCU" : name,
                                            bus,
                                            source,
                                            raw.uds,
                                            validation.kind,
                                            validation.error});
                if (validation.kind == ResponseKind::Invalid) {
                    output.error = Error::InvalidResponse;
                    output.detail = validation.error;
                    return output;
                }
                if (validation.kind == ResponseKind::Pending) {
                    receiveEnd = std::min(workEnd, timing::NowNs() + 2000 * ms);
                    continue;
                }
                completed.emplace(bus, source);
                negative = negative || validation.kind == ResponseKind::Negative;
                if (!plan.functional || plan.local)
                    physicalFinal = true;
                if (plan.functional && plan.firstPositive &&
                    validation.kind == ResponseKind::Positive) {
                    output.error = Error::Ok;
                    output.detail = "First valid positive functional response";
                    return output;
                }
            }
            for (const auto& partial : reply.partial_data) {
                if (partial.received_length != partial.prefix.size() ||
                    partial.received_length > partial.expected_length ||
                    partial.expected_length > 4095 || output.partial_data.size() >= maxPdus ||
                    partial.received_length > maxResultBytes - byteCount) {
                    output.error = Error::ResourceExhausted;
                    output.detail = "Partial response collection exceeds capacity";
                    return output;
                }
                byteCount += partial.received_length;
                output.partial_data.push_back({partial.bus_id,
                                               partial.responder_id,
                                               partial.response_id,
                                               partial.expected_length,
                                               partial.received_length,
                                               partial.prefix,
                                               remote::ToString(partial.cause)});
            }
            if (reply.error != remote::Error::Ok && reply.error != remote::Error::ResponseTimeout &&
                reply.error != remote::Error::NoData) {
                output.error = reply.error == remote::Error::BackendUnavailable
                    ? Error::BackendUnavailable
                    : reply.error == remote::Error::IntegrityError    ? Error::InvalidResponse
                    : reply.error == remote::Error::ResourceExhausted ? Error::ResourceExhausted
                    : reply.error == remote::Error::Interrupted       ? Error::Interrupted
                                                                      : Error::RemoteError;
                output.detail = reply.detail.empty() ? remote::ToString(reply.error) : reply.detail;
                return output;
            }
            if (physicalFinal) {
                output.error = negative ? Error::EcuNegativeResponse : Error::Ok;
                output.detail = negative ? "ECU returned a final negative response"
                                         : "Validated complete ECU response";
                return output;
            }
            if (reply.terminal || timing::NowNs() >= receiveEnd || resources.context.empty() ||
                !output.partial_data.empty()) {
                if (plan.functional) {
                    if (completed.empty())
                        output.error = Error::ResponseTimeout;
                    else if (completed.size() < plan.sources.size())
                        output.error = Error::PartialResponse;
                    else
                        output.error = negative ? Error::EcuNegativeResponse : Error::Ok;
                } else
                    output.error = Error::ResponseTimeout;
                output.detail = "Configured receive window ended";
                return output;
            }
        }
    }
    Result Work(const Request& request, Plan plan) {
        const auto outer = request.call_deadline, workEnd = outer - cleanupReserve;
        auto result = ResultFor(request.request_id, Error::RemoteError);
        Resources resources;
        std::thread maintenance;
        std::mutex maintenanceMutex;
        std::condition_variable maintenanceChanged;
        bool maintenanceStop = false;
        auto stopMaintenance = [&] {
            {
                std::lock_guard<std::mutex> lock(maintenanceMutex);
                maintenanceStop = true;
            }
            maintenanceChanged.notify_all();
            if (maintenance.joinable())
                maintenance.join();
        };
        try {
            CheckTime(workEnd);
            if (!plan.local)
                Acquire(plan, resources, workEnd);
            bool prepared = true;
            if (plan.extended && !plan.local) {
                auto prep = Collect(plan, resources, {0x10, 0x03}, ids::Uuid(), outer, 1000);
                CloseContext(resources, workEnd, prep.error != Error::Ok);
                if (prep.error != Error::Ok) {
                    result = std::move(prep);
                    result.request_id = request.request_id;
                    result.error = Error::SessionPreparationFailed;
                    result.detail =
                        "Extended-session preparation failed; main request was not dispatched";
                    prepared = false;
                } else {
                    Wait(workEnd, 250);
                    resources.guardDue = false;
                    maintenance = std::thread([&, workEnd] {
                        std::unique_lock<std::mutex> lock(maintenanceMutex);
                        while (!maintenanceChanged.wait_for(
                            lock, std::chrono::seconds(2), [&] { return maintenanceStop; })) {
                            lock.unlock();
                            for (const auto& branch : plan.branches) {
                                try {
                                    // Call reserves 20ms for the RPC response. The
                                    // complete maintenance API budget must stay
                                    // within MCU's 100ms admission ceiling.
                                    const auto call = Call(resources, workEnd, 80);
                                    const auto sent = Mcu(call).SendMaintenance(
                                        call, {branch.bus_id, 1, branch.lease_token, {0x3e, 0x80}});
                                    Validate(resources, call, sent);
                                } catch (const std::exception&) { /* Main deadline remains
                                                                     authoritative. */
                                }
                            }
                            lock.lock();
                        }
                    });
                }
            }
            if (prepared) {
                ++dispatched;
                result =
                    Collect(plan, resources, plan.uds, request.request_id, outer, plan.receiveMs);
            }
        } catch (const Failure& error) {
            result.error = error.code;
            result.detail = error.what();
        } catch (const ipc::rpc::Error& error) {
            result.error = error.code() == ipc::rpc::ErrorCode::Timeout ? Error::ResponseTimeout
                                                                        : Error::BackendUnavailable;
            result.detail = "Dependent RPC failed; diagnostic request was not replayed";
        } catch (const std::exception&) {
            result.error = Error::RemoteError;
            result.detail = "Invalid dependent service result";
        }
        stopMaintenance();
        Cleanup(resources, outer, result.error != Error::Ok);
        result.request_id = request.request_id;
        if (!resources.cleanupError.empty()) {
            result.cleanup_error = resources.cleanupError;
            if (result.error == Error::Ok)
                result.error = Error::CleanupFailed;
        }
        return result;
    }
    void CancelActiveRemote() {
        std::string request;
        {
            std::lock_guard<std::mutex> lock(mutex);
            request = activeRemoteRequest;
        }
        if (!request.empty()) {
            try {
                const auto end = timing::NowNs() + 120 * ms;
                (void)Remote(end, true).Cancel({request, {}, end});
            } catch (const std::exception&) { /* Bounded backend lifetime is the final fallback. */
            }
        }
    }
    void Disconnect(ipc::EndpointId endpoint) {
        bool cancel = false;
        {
            std::lock_guard<std::mutex> lock(mutex);
            for (const auto& waiter : queue) {
                if (!endpoint || waiter->endpoint == endpoint)
                    waiter->disconnected = true;
            }
            if (active && (!endpoint || activePeer == endpoint)) {
                ownerLost = true;
                cancel = true;
            }
        }
        changed.notify_all();
        if (cancel)
            CancelActiveRemote();
    }
    void Stop() {
        if (stopping.exchange(true))
            return;
        const auto stopEnd = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        changed.notify_all();
        CancelActiveRemote();
        std::unique_lock<std::mutex> lock(mutex);
        changed.wait_until(lock, stopEnd, [&] { return !active; });
    }
};
std::shared_ptr<ADAMgr> ADAMgr::create(ipc::rpc::Binder binder) {

    auto service = std::make_shared<ADAMgr>(binder);
    binder.onDisconnect([weak = std::weak_ptr<ADAMgr>(service)](ipc::EndpointId peer) {
        if (auto owner = weak.lock())
            owner->input_mgr_->OnPeerDisconnected({peer});
    });
    return service;
}
ADAMgr::ADAMgr(ipc::rpc::Binder binder)
    : impl_(std::make_unique<Impl>(binder)),
      input_mgr_(std::make_unique<ADAInputMgr>(main_looper_, *this)),
      main_thread_([this] { main_looper_.loop(); }) {
}
ADAMgr::~ADAMgr() {
    Stop();
}
void ADAMgr::Stop() {
    impl_->Stop();
    input_mgr_->Deactivate();
    main_looper_.quit();
    if (main_thread_.joinable())
        main_thread_.join();
}
Result ADAMgr::Execute(const Request& request) {
    const auto peer = ipc::rpc::Binder::callingPeer();
    try {
        auto plan = Resolve(request);
        const auto outer = request.call_deadline, now = timing::NowNs();
        if (outer <= now)
            return ResultFor(request.request_id,
                             Error::ResponseTimeout,
                             "Tester deadline already expired; no dispatch");
        if (outer - now > 15000 * ms)
            return ResultFor(request.request_id,
                             Error::InvalidRequest,
                             "Request lifetime is limited to 15 seconds");
        const auto workEnd = outer - cleanupReserve;
        if (workEnd <= now)
            return ResultFor(request.request_id,
                             Error::ResponseTimeout,
                             "Insufficient budget for execution and cleanup");
        std::unique_lock<std::mutex> lock(impl_->mutex);
        if (impl_->stopping)
            return ResultFor(request.request_id, Error::Cancelled, "ADA is stopping");
        const auto key = std::to_string(peer) + ":" + request.request_id;
        if (impl_->requestKeys.count(key))
            return ResultFor(request.request_id,
                             Error::RequestIdConflict,
                             "Request identity already queued or active");
        if (impl_->queue.size() + (impl_->active ? 1 : 0) >= 9)
            return ResultFor(request.request_id, Error::QueueFull, "ADA waiting queue is full");
        auto waiter = std::make_shared<Impl::Waiter>();
        waiter->ticket = ++impl_->nextTicket;
        waiter->endpoint = peer;
        impl_->queue.push_back(waiter);
        impl_->requestKeys.insert(key);
        const auto ready = [&] {
            return impl_->stopping || waiter->disconnected ||
                (!impl_->active && !impl_->queue.empty() && impl_->queue.front() == waiter);
        };
        const auto timed = impl_->changed.wait_until(
            lock, std::chrono::steady_clock::time_point(std::chrono::nanoseconds(workEnd)), ready);
        if (!timed || impl_->stopping || waiter->disconnected) {
            const auto found = std::find(impl_->queue.begin(), impl_->queue.end(), waiter);
            if (found != impl_->queue.end())
                impl_->queue.erase(found);
            impl_->requestKeys.erase(key);
            impl_->changed.notify_all();
            return ResultFor(request.request_id,
                             impl_->stopping || waiter->disconnected ? Error::Cancelled
                                                                     : Error::QueueTimeout,
                             "No dispatch while queued");
        }
        impl_->queue.pop_front();
        impl_->active = true;
        impl_->activePeer = peer;
        impl_->ownerLost = false;
        lock.unlock();
        IPC_LOG_INFO("Started request_id=" << request.request_id << " target=" << request.target);
        Result result;
        try {
            result = impl_->Work(request, std::move(plan));
        } catch (...) {
            result = ResultFor(
                request.request_id, Error::RemoteError, "Unhandled diagnostic execution failure");
        }
        lock.lock();
        impl_->active = false;
        impl_->activePeer = 0;
        impl_->requestKeys.erase(key);
        lock.unlock();
        impl_->changed.notify_all();
        IPC_LOG_INFO("Completed request_id=" << request.request_id
                                             << " error=" << ToString(result.error)
                                             << " responses=" << result.responses.size());
        return result;
    } catch (const Failure& error) {
        return ResultFor(request.request_id, error.code, error.what());
    } catch (const std::exception&) {
        return ResultFor(request.request_id, Error::InvalidRequest, "Malformed tester request");
    }
}
Stats ADAMgr::GetStats(const StatsRequest&) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return {Error::Ok,
            impl_->active,
            static_cast<std::uint32_t>(impl_->queue.size()),
            impl_->dispatched};
}
void ADAMgr::HandlePeerDisconnected(const PeerDisconnectedEvent& event) {
    impl_->Disconnect(event.peer);
}
} // namespace tcu::ada::service
