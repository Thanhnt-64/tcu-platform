#include "PowerState.h"
#include "BinaryCodec.h"
#include "HostIdentity.h"
#include <algorithm>
#include <limits>
#include <map>
#include <set>
#include <utility>

namespace tcu::power::service {
namespace {
constexpr support::Deadline ms = 1000000, stale = 3000 * ms, epochTime = 60000 * ms;
constexpr support::Deadline historyTime = 120000 * ms;
Status Result(const CallContext& ctx, Error error = Error::Ok, const std::string& detail = {}) {
    return {error, detail, ctx.request_id};
}
bool Identifier(const std::string& value, std::size_t maximum = 64) {
    return !value.empty() && value.size() <= maximum &&
        std::all_of(
            value.begin(), value.end(), [](unsigned char c) { return c >= 0x21 && c <= 0x7e; });
}
bool Active(Ignition value) {
    return value == Ignition::Acc || value == Ignition::On || value == Ignition::Start;
}
bool HoldRole(const security::Peer& peer) {
    return peer.role == "POWER_CLIENT" || peer.role == "SERVICE" ||
        peer.role == "NETWORK_MANAGER" || peer.role == "DIAG_BRIDGE" ||
        peer.role == "VEHICLE_SERVICE" || peer.role == "CONNECTIVITY_SERVICE";
}
std::string Fingerprint(const HoldRequest& request, unsigned kind) {
    support::Writer out;
    out.U32(kind);
    out.Text(request.operation_id);
    out.Text(request.power_generation);
    out.Text(request.boot_id);
    out.Text(request.clock_id);
    out.Text(request.epoch_id);
    out.Text(request.work_key);
    out.Text(request.token, 128);
    out.U32(request.ttl_ms);
    out.I64(request.not_after);
    return support::Digest(out.bytes);
}
} // namespace
bool CanRead(const security::Peer& peer) {
    return peer.role == "TESTER" || peer.role == "TEST_ADMIN" || peer.role == "CORE_CONSUMER" ||
        peer.role == "POWER_SERVICE" || HoldRole(peer);
}
Status CheckCall(const CallContext& ctx, const security::Peer& peer, support::Deadline now) {
    if (!CanRead(peer))
        return Result(ctx, Error::AuthDenied, "Caller cannot access Power");
    if (ctx.schema != 1)
        return Result(ctx, Error::UnsupportedVersion, "Expected schema1");
    if (!Identifier(ctx.request_id) || ctx.call_deadline <= now ||
        ctx.call_deadline - now > 1000 * ms)
        return Result(ctx, Error::InvalidRequest, "Request identity/deadline outside profile");
    return Result(ctx);
}
struct PowerState::Impl {
    struct Hold {
        std::string token, id, owner, work, epoch;
        support::Deadline expires = 0, terminalAt = 0;
        bool valid = true;
    };
    struct Receipt {
        std::string fingerprint;
        HoldResult original;
        support::Deadline expires = 0;
    };
    PowerSnapshot state;
    bool stopping = false, epochOpen = false, gateStopped = false;
    Gate lastKnownGate = Gate::Unknown;
    std::string inputOwner, gateOwner;
    ipc::EndpointId inputPeer = 0, gatePeer = 0;
    std::set<std::string> retiredInputs, retiredGates;
    std::map<std::string, Hold> holds;
    std::map<std::pair<std::string, std::string>, Receipt> receipts;
    std::uint64_t eventRevision = 1;
    Impl(std::string boot, std::string generation) {
        state.boot_id = std::move(boot);
        state.clock_id = support::monotonicClockId;
        state.generation = std::move(generation);
        state.revision = 1;
    }
    void Increment(std::uint64_t& value) {
        if (value == std::numeric_limits<std::uint64_t>::max())
            state.counters_saturated = true;
        else
            ++value;
    }
    void Changed() {
        Increment(state.revision);
        eventRevision = state.revision;
    }
    bool Effective(const Hold& hold, support::Deadline now) const {
        return hold.valid && now < hold.expires;
    }
    void Invalidate(support::Deadline now) {
        for (auto& entry : holds) {
            if (entry.second.valid) {
                entry.second.valid = false;
                entry.second.terminalAt = std::min(now, entry.second.expires);
            }
        }
    }
    void Evaluate(support::Deadline now) {
        const auto oldStatus = state.value_status;
        const auto oldCount = state.effective_holds;
        const auto oldEligible = state.idle_eligible;
        const auto oldBlockers = state.blockers;
        const auto wasOpen = epochOpen;
        if (epochOpen && state.epoch_ends_at && now >= *state.epoch_ends_at)
            epochOpen = false;
        state.epoch_open = epochOpen;
        state.evaluated_at = now;
        state.value_status = !state.last_valid_received_at ? ValueStatus::Unavailable
            : now - *state.last_valid_received_at >= stale ? ValueStatus::Stale
                                                           : ValueStatus::Fresh;
        if (state.last_valid_received_at)
            state.receive_age_ms = static_cast<std::uint64_t>(
                std::max<support::Deadline>(0, now - *state.last_valid_received_at) / ms);
        else
            state.receive_age_ms.reset();
        state.effective_holds = 0;
        state.reevaluate_at.reset();
        auto hint = [&](support::Deadline at) {
            if (at > now && (!state.reevaluate_at || at < *state.reevaluate_at))
                state.reevaluate_at = at;
        };
        for (auto it = holds.begin(); it != holds.end();) {
            auto& hold = it->second;
            if (hold.valid && now >= hold.expires) {
                hold.valid = false;
                hold.terminalAt = hold.expires;
            }
            if (!hold.valid && now >= hold.terminalAt + historyTime)
                it = holds.erase(it);
            else {
                if (Effective(hold, now)) {
                    ++state.effective_holds;
                    hint(hold.expires);
                }
                ++it;
            }
        }
        for (auto it = receipts.begin(); it != receipts.end();) {
            if (now >= it->second.expires)
                it = receipts.erase(it);
            else
                ++it;
        }
        if (state.last_valid_received_at)
            hint(*state.last_valid_received_at + stale);
        if (epochOpen && state.epoch_ends_at)
            hint(*state.epoch_ends_at);
        state.blockers.clear();
        if (stopping)
            state.blockers.push_back("STOPPING");
        if (!state.input_connected)
            state.blockers.push_back("INPUT_DISCONNECTED");
        if (state.supply != Supply::Available)
            state.blockers.push_back("SOURCE_NOT_AVAILABLE");
        if (state.ignition != Ignition::Off)
            state.blockers.push_back("IGNITION_NOT_OFF");
        if (state.value_status != ValueStatus::Fresh)
            state.blockers.push_back("IGNITION_NOT_FRESH");
        if (state.last_input_status != InputStatus::Valid)
            state.blockers.push_back("LAST_INPUT_NOT_VALID");
        if (!state.gate_connected || state.gate != Gate::Running)
            state.blockers.push_back("GATE_NOT_RUNNING");
        if (state.effective_holds)
            state.blockers.push_back("ACTIVE_HOLDS");
        state.idle_eligible = state.blockers.empty();
        if (oldStatus != state.value_status || oldCount != state.effective_holds ||
            oldEligible != state.idle_eligible || oldBlockers != state.blockers ||
            wasOpen != epochOpen)
            Changed();
    }
    Status Check(const CallContext& ctx, const security::Peer& peer, support::Deadline now) {
        auto result = CheckCall(ctx, peer, now);
        if (result.error != Error::Ok)
            Increment(state.rejected_calls);
        return result;
    }
    HoldResult Mutation(const HoldRequest& request,
                        const security::Peer& peer,
                        support::Deadline now,
                        unsigned kind) {
        Evaluate(now);
        HoldResult result;
        result.status = Check(request.ctx, peer, now);
        result.power_generation = state.generation;
        result.revision = state.revision;
        auto fail = [&](Error code, const std::string& detail) {
            result.status = Result(request.ctx, code, detail);
            return result;
        };
        if (result.status.error != Error::Ok)
            return result;
        if (!HoldRole(peer))
            return fail(Error::AuthDenied, "Caller cannot mutate holds");
        if (request.power_generation != state.generation)
            return fail(Error::StaleContext, "Power generation changed");
        if (request.boot_id != state.boot_id || request.clock_id != state.clock_id)
            return fail(Error::ClockDomainMismatch, "Host clock identity mismatch");
        if (!Identifier(request.operation_id) ||
            (!request.epoch_id.empty() && !Identifier(request.epoch_id)) ||
            (kind != 0 && request.epoch_id.empty()) ||
            (kind == 0 ? !Identifier(request.work_key) : !Identifier(request.token, 128)))
            return fail(Error::InvalidRequest, "Invalid operation/work/token envelope");
        const auto key = std::make_pair(peer.instance, request.operation_id);
        const auto fp = Fingerprint(request, kind);
        const auto cached = receipts.find(key);
        if (cached != receipts.end()) {
            if (cached->second.fingerprint != fp)
                return fail(Error::InvalidRequest, "Operation identity has different content");
            result = cached->second.original;
            result.status.request_id = request.ctx.request_id;
            result.replayed = true;
            const auto token = holds.find(result.token);
            result.token_effective = token != holds.end() && Effective(token->second, now);
            return result;
        }
        if (request.not_after <= now)
            return fail(Error::AdmissionExpired, "Immutable operation deadline expired; resync");
        if (request.not_after - now > 1000 * ms)
            return fail(Error::InvalidRequest, "Mutation deadline exceeds1000ms");
        if ((kind < 2 && (!request.ttl_ms || request.ttl_ms > 15000)) ||
            (kind == 0 && !request.token.empty()) || (kind == 2 && request.ttl_ms))
            return fail(Error::InvalidRequest, "Invalid TTL/token combination");
        if (receipts.size() >= 256)
            return fail(Error::ResourceExhausted, "Unexpired result history full; no mutation");
        // Reserve bounded history before any externally visible hold mutation.
        auto incomplete = result;
        incomplete.status = Result(request.ctx, Error::OutcomeUncertain, "Outcome not committed");
        auto inserted = receipts.emplace(key, Receipt{fp, incomplete, now + historyTime}).first;
        auto execute = [&] {
            if (stopping && kind != 2) {
                result.status = Result(request.ctx, Error::Stopping, "Power stopping");
                return;
            }
            typename std::map<std::string, Hold>::iterator existing = holds.end();
            if (kind != 0) {
                existing = holds.find(request.token);
                if (existing == holds.end()) {
                    result.status =
                        Result(request.ctx, Error::TokenUnknown, "Unknown retained token");
                    return;
                }
                if (existing->second.owner != peer.instance) {
                    result.status = Result(
                        request.ctx, Error::TokenOwnerMismatch, "Token owned by another instance");
                    return;
                }
                if (existing->second.epoch != request.epoch_id) {
                    result.status =
                        Result(request.ctx, Error::StaleContext, "Token epoch mismatch");
                    return;
                }
                result.token = existing->second.token;
                result.hold_id = existing->second.id;
                result.epoch_id = existing->second.epoch;
                result.granted_until = existing->second.expires;
                if (!Effective(existing->second, now)) {
                    result.status =
                        Result(request.ctx, Error::TokenExpired, "Retained token is ineffective");
                    return;
                }
                if (kind == 2) {
                    existing->second.valid = false;
                    existing->second.terminalAt = now;
                    Changed();
                    return;
                }
            }
            if (!state.gate_connected || state.gate == Gate::Unknown) {
                result.status =
                    Result(request.ctx, Error::GateUnavailable, "Lifecycle authority unknown");
                return;
            }
            if (state.gate == Gate::Stopping) {
                result.status = Result(request.ctx, Error::Stopping, "Observed stop gate");
                return;
            }
            if (!state.input_connected || state.supply != Supply::Available ||
                state.ignition != Ignition::Off || state.value_status != ValueStatus::Fresh ||
                state.last_input_status != InputStatus::Valid) {
                result.status = Result(request.ctx,
                                       Error::InputNotAuthoritative,
                                       "Source/ignition input not eligible");
                return;
            }
            if (!epochOpen || !state.epoch_ends_at || now >= *state.epoch_ends_at ||
                request.epoch_id != state.epoch_id) {
                result.status =
                    Result(request.ctx, Error::HoldBudgetUnavailable, "No current parking budget");
                return;
            }
            if (kind == 0) {
                std::size_t ownerCount = 0;
                for (auto it = holds.begin(); it != holds.end(); ++it) {
                    if (Effective(it->second, now) && it->second.owner == peer.instance) {
                        ++ownerCount;
                        if (it->second.work == request.work_key)
                            existing = it;
                    }
                }
                if (existing == holds.end()) {
                    if (state.effective_holds >= 32 || ownerCount >= 8 || holds.size() >= 256) {
                        result.status = Result(request.ctx,
                                               Error::ResourceExhausted,
                                               "Hold/owner/token history capacity full");
                        return;
                    }
                    const auto token = state.generation + ":" + support::Uuid();
                    Hold hold{token,
                              support::Uuid(),
                              peer.instance,
                              request.work_key,
                              state.epoch_id,
                              std::min(now + request.ttl_ms * ms, *state.epoch_ends_at),
                              0,
                              true};
                    existing = holds.emplace(token, std::move(hold)).first;
                    Changed();
                }
                // Acquire for existing owner/work never extends its deadline.
            } else {
                existing->second.expires =
                    std::min(now + request.ttl_ms * ms, *state.epoch_ends_at);
                Changed();
            }
            result.token = existing->second.token;
            result.hold_id = existing->second.id;
            result.epoch_id = existing->second.epoch;
            result.granted_until = existing->second.expires;
        };
        execute();
        Evaluate(now);
        result.revision = state.revision;
        const auto token = holds.find(result.token);
        result.token_effective = token != holds.end() && Effective(token->second, now);
        // Construct before the nonthrowing move, preserving the uncertain
        // receipt if copying an allocated result fails after the hold effect.
        inserted->second.original = HoldResult(result);
        return result;
    }
};
PowerState::PowerState(std::string boot, std::string generation)
    : impl_(std::make_unique<Impl>(std::move(boot), std::move(generation))) {
}
PowerState::~PowerState() = default;
PowerSnapshot PowerState::Snapshot(support::Deadline now) {
    impl_->Evaluate(now);
    return impl_->state;
}
std::uint64_t PowerState::EventRevision() const {
    return impl_->eventRevision;
}
ContextResult
PowerState::Read(const ReadRequest& request, const security::Peer& peer, support::Deadline now) {
    auto status = impl_->Check(request.ctx, peer, now);
    if (status.error != Error::Ok)
        return {status, {}};
    return {status, Snapshot(now)};
}
HoldsResult
PowerState::List(const ReadRequest& request, const security::Peer& peer, support::Deadline now) {
    HoldsResult result;
    result.status = impl_->Check(request.ctx, peer, now);
    impl_->Evaluate(now);
    if (result.status.error != Error::Ok)
        return result;
    for (const auto& entry : impl_->holds) {
        const auto& hold = entry.second;
        if (impl_->Effective(hold, now))
            result.holds.push_back({hold.id,
                                    hold.owner,
                                    hold.work,
                                    hold.epoch,
                                    hold.expires,
                                    static_cast<std::uint32_t>((hold.expires - now) / ms),
                                    true});
    }
    return result;
}
HoldResult PowerState::Acquire(const HoldRequest& r, const security::Peer& p, support::Deadline n) {
    return impl_->Mutation(r, p, n, 0);
}
HoldResult PowerState::Renew(const HoldRequest& r, const security::Peer& p, support::Deadline n) {
    return impl_->Mutation(r, p, n, 1);
}
HoldResult PowerState::Release(const HoldRequest& r, const security::Peer& p, support::Deadline n) {
    return impl_->Mutation(r, p, n, 2);
}
Ack PowerState::Input(const InputUpdate& request,
                      const security::Peer& peer,
                      support::Deadline now,
                      bool resync) {
    Ack result{impl_->Check(request.ctx, peer, now)};
    auto& state = impl_->state;
    auto fail = [&](Error code, const char* detail) {
        result.status = Result(request.ctx, code, detail);
        return result;
    };
    if (result.status.error != Error::Ok)
        return result;
    if (peer.role != "TEST_ADMIN")
        return fail(Error::AuthDenied, "Input fixture privilege required");
    if (impl_->stopping)
        return fail(Error::Stopping, "Power stopping");
    if (request.power_generation != state.generation)
        return fail(Error::StaleContext, "Power generation mismatch");
    if (request.boot_id != state.boot_id || request.clock_id != state.clock_id)
        return fail(Error::ClockDomainMismatch, "Input clock mismatch");
    const auto received = request.received_at.value_or(now);
    if (!Identifier(request.generation) || !request.revision || received < 0 || received > now ||
        (request.source_present && request.source == Supply::Unknown) ||
        (request.ignition_present && request.ignition_valid &&
         request.ignition == Ignition::Unavailable))
        return fail(Error::InvalidRequest, "Invalid input snapshot/time");
    if (resync) {
        if (request.expected_input_generation != state.input_generation)
            return fail(Error::StaleContext, "Resync fence changed");
        if (impl_->retiredInputs.count(request.generation))
            return fail(Error::StaleContext, "Retired input generation");
        if (request.generation == state.input_generation) {
            if (request.revision < state.input_revision)
                return fail(Error::StaleContext,
                            "Obsolete input snapshot cannot restore authority");
            if (request.connected && state.last_known_supply != Supply::Unknown &&
                !request.source_present)
                return fail(Error::InvalidRequest, "Reconnect requires current source assessment");
            if (request.revision == state.input_revision &&
                ((request.source_present && request.source != state.last_known_supply) ||
                 (request.ignition_present &&
                  (request.ignition_valid != (state.last_input_status == InputStatus::Valid) ||
                   (request.ignition_valid &&
                    (request.ignition != state.ignition ||
                     request.received_at != state.last_valid_received_at))))))
                return fail(Error::StaleContext, "Same input revision has different origin/facts");
        }
        if (request.generation != state.input_generation) {
            if (!state.input_generation.empty()) {
                if (impl_->retiredInputs.size() >= 64)
                    return fail(Error::ResourceExhausted, "Producer history requires restart");
                impl_->retiredInputs.insert(state.input_generation);
            }
            impl_->Invalidate(now);
            impl_->epochOpen = false;
            state.epoch_id.clear();
            state.epoch_started_at.reset();
            state.epoch_ends_at.reset();
            state.input_generation = request.generation;
            state.input_revision = 0;
            state.ignition_revision = 0;
            state.ignition = Ignition::Unavailable;
            state.last_input_status = InputStatus::None;
            state.last_valid_received_at.reset();
            state.last_known_supply = Supply::Unknown;
            state.supply = Supply::Unknown;
        }
        impl_->inputOwner = peer.instance;
        impl_->inputPeer = peer.endpoint;
        state.input_connected = request.connected;
        state.supply = request.connected ? state.last_known_supply : Supply::Unknown;
    } else if (request.generation != state.input_generation || peer.instance != impl_->inputOwner ||
               peer.endpoint != impl_->inputPeer || !state.input_connected) {
        impl_->Increment(state.obsolete_inputs);
        return fail(Error::StaleContext, "Active producer resync required");
    }
    if (request.revision <= state.input_revision) {
        impl_->Increment(state.obsolete_inputs);
        impl_->Changed();
        impl_->Evaluate(now);
        return result;
    }
    state.input_revision = request.revision;
    if (request.source_present) {
        state.last_known_supply = request.source;
        state.supply = state.input_connected ? request.source : Supply::Unknown;
    }
    if (request.ignition_present) {
        state.ignition_revision = request.revision;
        if (request.ignition_valid) {
            const auto previous = state.ignition;
            if (Active(request.ignition)) {
                impl_->epochOpen = false;
                impl_->Invalidate(received);
            } else if (request.ignition == Ignition::Off && Active(previous)) {
                impl_->epochOpen = true;
                state.epoch_id = support::Uuid();
                state.epoch_started_at = received;
                state.epoch_ends_at = received + epochTime;
            }
            state.ignition = request.ignition;
            state.last_valid_received_at = received;
            state.last_input_status = InputStatus::Valid;
        } else
            state.last_input_status = InputStatus::Invalid;
    }
    impl_->Changed();
    impl_->Evaluate(now);
    return result;
}
Ack PowerState::GateInput(const GateUpdate& request,
                          const security::Peer& peer,
                          support::Deadline now,
                          bool resync) {
    Ack result{impl_->Check(request.ctx, peer, now)};
    auto& state = impl_->state;
    auto fail = [&](Error code, const char* detail) {
        result.status = Result(request.ctx, code, detail);
        return result;
    };
    if (result.status.error != Error::Ok)
        return result;
    if (peer.role != "TEST_ADMIN")
        return fail(Error::AuthDenied, "Lifecycle fixture privilege required");
    if (impl_->stopping)
        return fail(Error::Stopping, "Power stopping");
    if (request.power_generation != state.generation)
        return fail(Error::StaleContext, "Power generation mismatch");
    if (request.boot_id != state.boot_id || request.clock_id != state.clock_id)
        return fail(Error::ClockDomainMismatch, "Gate clock mismatch");
    if (!Identifier(request.generation) || !request.revision)
        return fail(Error::InvalidRequest, "Invalid gate identity");
    if (resync) {
        if (request.expected_gate_generation != state.gate_generation ||
            impl_->retiredGates.count(request.generation))
            return fail(Error::StaleContext, "Gate resync fence/retired generation");
        if (request.generation == state.gate_generation &&
            (request.revision < state.gate_revision ||
             (request.revision == state.gate_revision && request.gate != impl_->lastKnownGate)))
            return fail(Error::StaleContext, "Obsolete/inconsistent gate snapshot");
        if (request.generation != state.gate_generation) {
            if (!state.gate_generation.empty()) {
                if (impl_->retiredGates.size() >= 64)
                    return fail(Error::ResourceExhausted, "Gate history requires restart");
                impl_->retiredGates.insert(state.gate_generation);
            }
            state.gate_generation = request.generation;
            state.gate_revision = 0;
            state.gate = Gate::Unknown;
            impl_->gateStopped = false;
            impl_->lastKnownGate = Gate::Unknown;
        }
        impl_->gateOwner = peer.instance;
        impl_->gatePeer = peer.endpoint;
        state.gate_connected = true;
        if (request.revision == state.gate_revision) {
            state.gate = impl_->lastKnownGate;
            impl_->Changed();
            impl_->Evaluate(now);
            return result;
        }
    } else if (!state.gate_connected || request.generation != state.gate_generation ||
               peer.instance != impl_->gateOwner || peer.endpoint != impl_->gatePeer)
        return fail(Error::StaleContext, "Gate resync required");
    if (request.revision <= state.gate_revision) {
        impl_->Increment(state.obsolete_inputs);
        return result;
    }
    if (impl_->gateStopped && request.gate == Gate::Running)
        return fail(Error::Stopping, "STOPPING is latched in current gate generation");
    state.gate_revision = request.revision;
    state.gate = request.gate;
    impl_->lastKnownGate = request.gate;
    if (request.gate == Gate::Stopping)
        impl_->gateStopped = true;
    impl_->Changed();
    impl_->Evaluate(now);
    return result;
}
Ack PowerState::DisconnectInput(const ReadRequest& request,
                                const security::Peer& peer,
                                support::Deadline now,
                                bool gate) {
    auto status = impl_->Check(request.ctx, peer, now);
    if (status.error == Error::Ok && peer.role != "TEST_ADMIN")
        status = Result(request.ctx, Error::AuthDenied, "Fixture control required");
    if (status.error == Error::Ok) {
        if (gate) {
            impl_->state.gate_connected = false;
            impl_->state.gate = Gate::Unknown;
        } else {
            impl_->state.input_connected = false;
            impl_->state.supply = Supply::Unknown;
        }
        impl_->Changed();
        impl_->Evaluate(now);
    }
    return {status};
}
void PowerState::PeerDisconnected(ipc::EndpointId peer, support::Deadline now) {
    bool changed = false;
    if (!peer || peer == impl_->inputPeer) {
        impl_->state.input_connected = false;
        impl_->state.supply = Supply::Unknown;
        changed = true;
    }
    if (!peer || peer == impl_->gatePeer) {
        impl_->state.gate_connected = false;
        impl_->state.gate = Gate::Unknown;
        changed = true;
    }
    if (changed) {
        impl_->Changed();
        impl_->Evaluate(now);
    }
}
void PowerState::Stop(support::Deadline now) {
    if (!impl_->stopping) {
        impl_->stopping = true;
        impl_->Changed();
        impl_->Evaluate(now);
    }
}
} // namespace tcu::power::service
