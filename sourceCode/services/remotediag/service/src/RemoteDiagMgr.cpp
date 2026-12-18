#include "RemoteDiagMgr.h"
#include "BinderAuth.h"
#include "IDiagnosticMgr.h"
#include "IMCUMgr.h"
#include "RemoteDiagInputMgr.h"
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>

namespace tcu::remotediag::service {
namespace {
namespace mcu = tcu::mcu;
constexpr support::Deadline ms = 1000000;
constexpr auto replyReserve = 20 * ms;
constexpr auto cleanupReserve = 120 * ms;
bool Identifier(const std::string& text) {
    return !text.empty() && text.size() <= 64 &&
        std::all_of(
            text.begin(), text.end(), [](unsigned char c) { return c >= 0x21 && c <= 0x7e; });
}
ipc::Bytes BootBytes(const std::string& text) {
    if (text.size() != 36)
        throw std::invalid_argument("MCU boot UUID required");
    std::string hex;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (text[i] != '-')
                throw std::invalid_argument("Invalid UUID delimiter");
        } else {
            const auto c = text[i];
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
                throw std::invalid_argument("Canonical MCU boot UUID required");
            hex.push_back(c >= 'a' && c <= 'f' ? static_cast<char>(c - 'a' + 'A') : c);
        }
    }
    return support::ParseHex(hex);
}
struct Assembly {
    std::uint32_t response = 0, total = 0;
    std::uint16_t bus = 0, source = 0;
    std::uint64_t receivedAt = 0;
    ipc::Bytes bytes;
};
struct Context {
    std::string id, request, operation, boot;
    security::Peer owner;
    std::optional<mcu::TransferHandle> handle;
    std::vector<DispatchOutcome> tx;
    std::uint32_t profile = 1, maxBytes = maxResultBytes, maxPduCount = maxPdus;
    std::set<std::pair<std::uint16_t, std::uint16_t>> sources;
    support::Deadline outerEnd = 0, lifetimeEnd = 0;
    std::atomic<support::Deadline> receiveEnd{0}, disconnectedAt{0};
    std::uint64_t cursor = 0;
    std::uint32_t lastResponse = 0, totalBytes = 0, pdus = 0;
    Assembly assembly;
    std::atomic<bool> closed{false}, beginPending{true};
    std::atomic<support::Deadline> closedAt{0}, beginUncertainUntil{0};
    std::mutex readMutex, metadataMutex, cleanupMutex;
};
ExecutionResult
Result(const std::string& request, Error error = Error::Ok, std::string detail = {}) {
    ExecutionResult result;
    result.request_id = request;
    result.error = error;
    result.detail = std::move(detail);
    return result;
}
ExecutionResult
ContextResult(const Context& context, Error error = Error::Ok, std::string detail = {}) {
    auto result = Result(context.request, error, std::move(detail));
    result.context_id = context.id;
    result.terminal = context.closed;
    result.receive_deadline = context.receiveEnd;
    return result;
}
void Partial(const Context& context, ExecutionResult& result, Error cause) {
    const auto& a = context.assembly;
    if (!a.bytes.empty())
        result.partial_data.push_back({a.bus,
                                       a.source,
                                       a.response,
                                       a.total,
                                       static_cast<std::uint32_t>(a.bytes.size()),
                                       a.bytes,
                                       cause});
}
} // namespace
struct RemoteDiagMgr::Impl {
    explicit Impl(ipc::rpc::Binder value) : binder(value), sweeper([this] { Sweep(); }) {
    }
    ~Impl() {
        Stop();
    }
    ipc::rpc::Binder binder;
    std::mutex mutex;
    std::map<std::string, std::shared_ptr<Context>> contexts;
    std::shared_ptr<Context> active;
    bool localActive = false;
    std::atomic<bool> stopped{false};
    std::mutex sweepMutex;
    std::condition_variable sweepWake;
    std::thread sweeper;

    mcu::McuCall Call(Context& context, support::Deadline end, unsigned ceilingMs) {
        const auto now = support::NowNs();
        const auto deadline = std::min(end, now + ceilingMs * ms);
        if (deadline <= now + ms)
            throw std::runtime_error("MCU call budget exhausted");
        mcu::McuCall call;
        call.rpc_id = support::Uuid();
        call.caller_instance_id = security::InstanceId();
        call.expected_mcu_boot_id = context.boot;
        call.call_deadline_mono_ns = deadline;
        return call;
    }
    auto Mcu(const mcu::McuCall& call) {
        return binder.getService<mcu::MCUApi>(mcu::MCUApi::name,
                                              support::Remaining(call.call_deadline_mono_ns));
    }
    template <class T>
    void Validate(const Context& context, const mcu::McuCall& call, const mcu::Reply<T>& reply) {
        if (reply.mcu_boot_id != context.boot)
            throw std::runtime_error("STALE_MCU_BOOT");
        if (reply.rpc_id != call.rpc_id || reply.code > 35)
            throw std::invalid_argument("MCU reply context mismatch");
    }
    mcu::TransferSelector Metadata(Context& context) {
        std::lock_guard<std::mutex> lock(context.metadataMutex);
        mcu::TransferSelector selector;
        if (context.handle)
            selector.transfer_handle = context.handle;
        else
            selector.operation_id = context.operation;
        return selector;
    }
    ExecutionResult Complete(Context& context, ExecutionResult result) {
        std::lock_guard<std::mutex> lock(context.metadataMutex);
        result.dispatch_outcomes = context.tx;
        return result;
    }
    void Finish(Context& context) {
        context.closed = true;
        context.closedAt = support::NowNs();
        std::lock_guard<std::mutex> lock(mutex);
        // Early cancellation must not admit a second transfer until a late
        // Begin reply has been reconciled and its handle cleaned up.
        if (!context.beginPending && active.get() == &context)
            active.reset();
    }
    std::string Cleanup(Context& context, bool cancel, support::Deadline deadline) {
        std::lock_guard<std::mutex> cleanup(context.cleanupMutex);
        std::string uncertainty;
        const auto selector = Metadata(context);
        try {
            if (cancel) {
                const auto call = Call(context, deadline, 100);
                const auto reply = Mcu(call).CancelTransfer(call, selector);
                Validate(context, call, reply);
                if (reply.code != 0 && reply.error != "HANDLE_CLOSED")
                    uncertainty = reply.error;
            }
            const auto call = Call(context, deadline, 100);
            const auto reply = Mcu(call).CloseTransfer(call, selector);
            Validate(context, call, reply);
            if (reply.code != 0 && reply.error != "HANDLE_CLOSED")
                uncertainty = reply.error;
        } catch (const std::exception&) {
            uncertainty = "MCU_CLEANUP_UNCERTAIN";
        }
        Finish(context);
        return uncertainty;
    }
    std::shared_ptr<Context> Find(const ControlRequest& request, const security::Peer& owner) {
        if (!Identifier(request.request_id) ||
            (!request.context_id.empty() && !Identifier(request.context_id)))
            throw std::invalid_argument("Invalid context identity");
        std::lock_guard<std::mutex> lock(mutex);
        std::shared_ptr<Context> context;
        if (request.context_id.empty()) {
            if (!active || active->request != request.request_id)
                return {};
            context = active;
        } else {
            const auto found = contexts.find(request.context_id);
            if (found == contexts.end())
                return {};
            context = found->second;
        }
        if (context->request != request.request_id || context->owner.instance != owner.instance ||
            context->owner.role != owner.role)
            throw std::runtime_error("ACCESS_DENIED");
        context->owner.endpoint = owner.endpoint;
        context->disconnectedAt = 0;
        return context;
    }
    void Disconnect(ipc::EndpointId endpoint) {
        std::lock_guard<std::mutex> lock(mutex);
        if (active && (!endpoint || active->owner.endpoint == endpoint))
            active->disconnectedAt = support::NowNs();
        sweepWake.notify_all();
    }
    void Sweep() {
        while (!stopped) {
            std::unique_lock<std::mutex> waitLock(sweepMutex);
            sweepWake.wait_for(waitLock, std::chrono::milliseconds(50));
            waitLock.unlock();
            std::shared_ptr<Context> context;
            {
                std::lock_guard<std::mutex> lock(mutex);
                if (active) {
                    const auto now = support::NowNs(), lost = active->disconnectedAt.load();
                    if ((active->beginUncertainUntil && now >= active->beginUncertainUntil) ||
                        now >= active->outerEnd || now >= active->lifetimeEnd ||
                        (lost && now - lost >= 5000 * ms))
                        context = active;
                }
            }
            if (context && context->beginUncertainUntil &&
                support::NowNs() >= context->beginUncertainUntil) {
                // A failed first RPC may have left Begin queued on MCU. Its
                // signed deadline has now expired, so no later admission can
                // occur. Reconcile and revoke by the same operation identity.
                try {
                    const auto call = Call(*context, support::NowNs() + 100 * ms, 100);
                    mcu::TransferSelector selector;
                    selector.operation_id = context->operation;
                    const auto reply = Mcu(call).GetTransfer(call, selector);
                    Validate(*context, call, reply);
                    if (reply.result && reply.result->transfer_handle.transfer_id)
                        SetHandle(*context, *reply.result);
                } catch (const std::exception&) { /* Cleanup by operation identity below. */
                }
                context->beginUncertainUntil = 0;
                context->beginPending = false;
                Cleanup(*context, true, support::NowNs() + 100 * ms);
            } else if (context && !context->closed)
                Cleanup(*context, true, support::NowNs() + 100 * ms);
        }
    }
    std::shared_ptr<Context> Admit(const ExecutionRequest& input, const security::Peer& owner) {
        auto context = std::make_shared<Context>();
        context->id = support::Uuid();
        context->operation = support::Uuid();
        context->owner = owner;
        context->request = input.request_id;
        context->boot = input.expected_mcu_boot_id;
        BootBytes(context->boot);
        context->profile = input.expected_profile_revision;
        context->outerEnd = input.caller_deadline;
        context->receiveEnd = input.receive_deadline;
        context->lifetimeEnd = support::NowNs() + input.lifetime_ms * ms;
        context->maxBytes = input.max_result_bytes;
        context->maxPduCount = input.max_pdus;
        if (!context->profile || !input.lifetime_ms || input.lifetime_ms > 30000 ||
            !input.max_result_bytes || input.max_result_bytes > maxResultBytes || !input.max_pdus ||
            input.max_pdus > maxPdus ||
            context->outerEnd <= support::NowNs() + cleanupReserve + replyReserve ||
            context->receiveEnd <= support::NowNs() || context->receiveEnd > context->outerEnd ||
            input.timer_start != TimerStart::ConfirmedTx || !input.receive_window_ms ||
            input.receive_window_ms > 10000 || !input.tx_budget_ms || input.tx_budget_ms > 5000)
            throw std::invalid_argument("Invalid response/caller budgets");
        if (input.uds_request.empty() || input.uds_request.size() > 4095 ||
            (input.addressing == Addressing::Functional && input.uds_request.size() > 7) ||
            (input.addressing != Addressing::Physical &&
             input.addressing != Addressing::Functional) ||
            input.branches.empty() || input.branches.size() > 2 ||
            (input.addressing == Addressing::Physical && input.branches.size() != 1))
            throw std::invalid_argument("Invalid UDS/branch plan");
        std::set<unsigned> buses;
        for (const auto& branch : input.branches) {
            if (branch.bus_id < 1 || branch.bus_id > 2 || !buses.insert(branch.bus_id).second ||
                !Identifier(branch.network_id) || branch.lease_token.empty() ||
                branch.lease_token.size() > 128 ||
                (input.addressing == Addressing::Physical ? (!branch.target_id || branch.group_id)
                                                          : (!branch.group_id || branch.target_id)))
                throw std::invalid_argument("Invalid delegated branch");
        }
        if (input.allowed_sources.empty() || input.allowed_sources.size() > 8)
            throw std::invalid_argument("Invalid source allowance");
        for (const auto& source : input.allowed_sources) {
            if (!source.responder_id || !buses.count(source.bus_id) ||
                !context->sources.emplace(source.bus_id, source.responder_id).second)
                throw std::invalid_argument("Invalid/duplicate source allowance");
        }
        if (input.addressing == Addressing::Physical &&
            (context->sources.size() != 1 ||
             context->sources.begin()->first != input.branches[0].bus_id ||
             context->sources.begin()->second != input.branches[0].target_id))
            throw std::invalid_argument("Physical source/target mismatch");
        std::lock_guard<std::mutex> lock(mutex);
        const auto now = support::NowNs();
        for (auto it = contexts.begin(); it != contexts.end();) {
            if (it->second->closed && now - it->second->closedAt > 5000 * ms)
                it = contexts.erase(it);
            else
                ++it;
        }
        if (stopped || active || localActive)
            throw std::runtime_error("BUSY");
        if (contexts.size() >= 64)
            throw std::runtime_error("RESOURCE_EXHAUSTED");
        contexts.emplace(context->id, context);
        active = context;
        return context;
    }
    void SetHandle(Context& context, const mcu::TransferResult& result) {
        if (result.transfer_handle.mcu_boot_id != context.boot ||
            !result.transfer_handle.transfer_id || result.tx_outcomes.size() > 2)
            throw std::invalid_argument("Invalid MCU admission metadata");
        std::lock_guard<std::mutex> lock(context.metadataMutex);
        context.handle = result.transfer_handle;
        for (const auto& tx : result.tx_outcomes) {
            if (tx.bus_id > 65535 || tx.code > 35)
                throw std::invalid_argument("Invalid TX outcome");
            context.tx.push_back({static_cast<std::uint16_t>(tx.bus_id),
                                  static_cast<std::uint16_t>(tx.code),
                                  tx.tx_monotonic_ns,
                                  tx.status == "UNCERTAIN",
                                  tx.error,
                                  tx.detail,
                                  tx.status});
        }
    }
    ExecutionResult ExecuteLocal(const ExecutionRequest& input) {
        const auto now = support::NowNs();
        const auto receiveEnd =
            std::min(input.receive_deadline, now + input.receive_window_ms * ms);
        if (input.timer_start != TimerStart::LocalDispatch || !input.receive_window_ms ||
            input.receive_window_ms > 10000 ||
            (input.addressing != Addressing::Physical &&
             input.addressing != Addressing::Functional) ||
            input.uds_request.empty() || input.uds_request.size() > 4095 ||
            receiveEnd > input.caller_deadline ||
            std::min(input.caller_deadline, receiveEnd) <= now + replyReserve ||
            !input.branches.empty() || !input.allowed_sources.empty())
            return Result(input.request_id, Error::InvalidArgument, "Invalid local route/deadline");
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (stopped || active || localActive)
                return Result(input.request_id, Error::Busy, "Main admission slot occupied");
            localActive = true;
        }
        struct Release {
            Impl& self;
            ~Release() {
                std::lock_guard<std::mutex> lock(self.mutex);
                self.localActive = false;
            }
        } release{*this};
        const auto end = std::min(input.caller_deadline, receiveEnd) - replyReserve;
        try {
            diagnostic::ExecutionRequest request;
            request.request_id = input.request_id;
            request.call_deadline_mono_ns = end;
            request.addressing = input.addressing == Addressing::Physical
                ? diagnostic::Addressing::Physical
                : diagnostic::Addressing::Functional;
            request.uds_request = input.uds_request;
            const auto reply = binder
                                   .getService<diagnostic::DiagnosticApi>(
                                       diagnostic::DiagnosticApi::name, support::Remaining(end))
                                   .Execute(request);
            if (reply.api_major != 1 || reply.request_id != request.request_id ||
                reply.source != "CURRENT_TCU")
                throw std::invalid_argument("Local reply identity mismatch");
            if (reply.error != diagnostic::Error::Ok)
                return Result(input.request_id,
                              reply.error == diagnostic::Error::ApiDeadlineExceeded
                                  ? Error::ResponseTimeout
                                  : reply.error == diagnostic::Error::ResourceExhausted
                                  ? Error::ResourceExhausted
                                  : reply.error == diagnostic::Error::BackendUnavailable ||
                                      reply.error == diagnostic::Error::Unavailable
                                  ? Error::BackendUnavailable
                                  : Error::DiagnosticError,
                              reply.detail);
            if ((reply.suppressed && !reply.uds_response.empty()) ||
                (!reply.suppressed &&
                 (reply.uds_response.empty() || reply.uds_response.size() > 128)))
                throw std::invalid_argument("Invalid suppressed local response");
            auto result = Result(input.request_id);
            result.receive_deadline = receiveEnd;
            result.suppressed = reply.suppressed;
            for (const auto& did : reply.did_lengths) {
                if (!result.did_lengths.emplace(did.did, did.length).second)
                    throw std::invalid_argument("Duplicate local DID length");
            }
            if (!reply.suppressed)
                result.responses.push_back(
                    {0, 0, 1, reply.uds_response, static_cast<std::uint64_t>(support::NowNs())});
            return result;
        } catch (const ipc::rpc::Error& error) {
            return Result(input.request_id,
                          error.code() == ipc::rpc::ErrorCode::Timeout ? Error::ResponseTimeout
                                                                       : Error::BackendUnavailable,
                          "Local Diagnostic RPC failed; operation not replayed");
        } catch (const std::exception&) {
            return Result(
                input.request_id, Error::IntegrityError, "Invalid local Diagnostic reply");
        }
    }
    std::optional<RawResponse>
    AcceptRecord(Context& context, const ipc::Bytes& bytes, std::optional<TransportError>& event) {
        // Decode the exact ICD header; validate all metadata before retaining payload.
        const auto record = mcu::DecodeRecord(bytes);
        if (bytes.size() < 64 || record.record_version != 1 ||
            record.mcu_boot_id != BootBytes(context.boot))
            throw std::invalid_argument("Invalid record version/boot");
        const auto metadata = Metadata(context);
        if (!metadata.transfer_handle ||
            record.transfer_id != metadata.transfer_handle->transfer_id ||
            record.sequence != context.cursor || bytes.size() != 64U + record.payload_length ||
            !record.received_mono_ns ||
            record.received_mono_ns > static_cast<std::uint64_t>(support::NowNs() + 100 * ms))
            throw std::invalid_argument("Invalid record handle/sequence/size/timestamp");
        const auto bus = record.bus_id, source = record.responder_id;
        if (record.type != 1) {
            if ((record.type != 2 && record.type != 3) || record.flags || record.response_id ||
                record.offset || record.total_length || record.payload_length || record.code > 35 ||
                (!bus && source) ||
                (bus &&
                 !std::any_of(context.sources.begin(),
                              context.sources.end(),
                              [bus](const auto& entry) { return entry.first == bus; })) ||
                (source && !context.sources.count({bus, source})) ||
                (record.type == 2 && !record.code))
                throw std::invalid_argument("Invalid event record");
            event = TransportError{bus, source, record.code, record.received_mono_ns};
            return std::nullopt;
        }
        const auto count = record.payload_length;
        const auto flags = record.flags;
        const auto total = record.total_length, offset = record.offset;
        if ((flags & ~1U) || !record.response_id || !bus || !source || record.code || !count ||
            count > 256 || !total || total > 4095 || offset > total || count > total - offset ||
            record.payload.size() != count || !context.sources.count({bus, source}) ||
            (!flags && (count != 256 || offset + count >= total)) ||
            (flags == 1 && offset + count != total))
            throw std::invalid_argument("Invalid DATA invariants/source");
        auto& assembly = context.assembly;
        if (assembly.bytes.empty()) {
            if (offset || record.response_id != context.lastResponse + 1)
                throw std::invalid_argument("New PDU order mismatch");
            if (context.pdus >= context.maxPduCount)
                throw std::runtime_error("RESOURCE_EXHAUSTED");
            assembly.response = record.response_id;
            assembly.bus = bus;
            assembly.source = source;
            assembly.total = total;
            assembly.receivedAt = record.received_mono_ns;
        }
        if (assembly.response != record.response_id || assembly.bus != bus ||
            assembly.source != source || assembly.total != total ||
            assembly.receivedAt != record.received_mono_ns || assembly.bytes.size() != offset)
            throw std::invalid_argument("PDU chunk continuity mismatch");
        if (context.totalBytes > context.maxBytes || count > context.maxBytes - context.totalBytes)
            throw std::runtime_error("RESOURCE_EXHAUSTED");
        assembly.bytes.insert(assembly.bytes.end(), record.payload.begin(), record.payload.end());
        context.totalBytes += count;
        if (!flags)
            return std::nullopt;
        RawResponse response{bus, source, assembly.response, assembly.bytes, assembly.receivedAt};
        context.lastResponse = record.response_id;
        ++context.pdus;
        assembly = Assembly{};
        return response;
    }
    ExecutionResult
    Read(Context& context, support::Deadline receiveEnd, support::Deadline callerEnd) {
        context.receiveEnd =
            std::min({receiveEnd, callerEnd - cleanupReserve, context.lifetimeEnd});
        std::optional<RawResponse> retained;
        auto fail = [&](Error error, const std::string& detail) {
            auto result = ContextResult(context, error, detail);
            Partial(context, result, error);
            if (retained)
                result.responses.push_back(*retained);
            result.cleanup_error = Cleanup(
                context, true, std::min(callerEnd - replyReserve, support::NowNs() + 100 * ms));
            result.terminal = true;
            return Complete(context, std::move(result));
        };
        try {
            while (!context.closed) {
                const auto now = support::NowNs();
                if (context.receiveEnd <= now + replyReserve)
                    return fail(Error::ResponseTimeout, "Receive/assembly window expired");
                const auto waitMs = static_cast<unsigned>(std::min<support::Deadline>(
                    1000, (context.receiveEnd - now - replyReserve) / ms));
                const auto call = Call(context,
                                       std::min<support::Deadline>(context.receiveEnd.load(),
                                                                   now + (waitMs + 40LL) * ms),
                                       1040);
                mcu::Reply<mcu::ReadChunkResult> reply;
                try {
                    reply = Mcu(call).ReadChunk(call, {Metadata(context), context.cursor, waitMs});
                    Validate(context, call, reply);
                } catch (const ipc::rpc::Error&) {
                    const auto retry = Call(context, context.receiveEnd.load(), 100);
                    reply = Mcu(retry).ReadChunk(retry, {Metadata(context), context.cursor, 0});
                    Validate(context, retry, reply);
                }
                if (reply.code == 27)
                    continue;
                if (reply.code == 35) {
                    if (!context.assembly.bytes.empty())
                        return fail(Error::IntegrityError, "Stream ended inside a PDU");
                    auto result =
                        ContextResult(context, Error::EndOfStream, "Backend record stream ended");
                    result.cleanup_error =
                        Cleanup(context,
                                false,
                                std::min(callerEnd - replyReserve, support::NowNs() + 100 * ms));
                    result.terminal = true;
                    return Complete(context, std::move(result));
                }
                if (reply.code != 0) {
                    if (reply.code == 7 && support::NowNs() + replyReserve >= context.receiveEnd)
                        return fail(Error::ResponseTimeout, "Read reached configured window");
                    return fail(reply.code == 15 ? Error::Interrupted : Error::McuError,
                                reply.error);
                }
                if (!reply.result)
                    throw std::invalid_argument("Missing successful read result");
                std::optional<TransportError> event;
                auto complete = AcceptRecord(context, reply.result->record, event);
                if (complete)
                    retained = complete;
                const auto ackCall = Call(
                    context, std::min(callerEnd - replyReserve, support::NowNs() + 100 * ms), 100);
                mcu::Reply<mcu::AckRecordsResult> ack;
                try {
                    ack = Mcu(ackCall).AckRecords(ackCall, {Metadata(context), context.cursor});
                    Validate(context, ackCall, ack);
                } catch (const ipc::rpc::Error&) {
                    const auto retry =
                        Call(context,
                             std::min(callerEnd - replyReserve, support::NowNs() + 100 * ms),
                             100);
                    ack = Mcu(retry).AckRecords(retry, {Metadata(context), context.cursor});
                    Validate(context, retry, ack);
                }
                if (ack.code || !ack.result || ack.result->acked_through != context.cursor)
                    return fail(Error::McuError, "MCU ACK rejected retained record");
                ++context.cursor;
                if (event) {
                    auto result = fail(!event->code            ? Error::EndOfStream
                                           : event->code == 30 ? Error::ResponseTimeout
                                                               : Error::TransportError,
                                       !event->code ? "END_OF_STREAM" : "MCU_TRANSPORT_EVENT");
                    result.transport_errors.push_back(*event);
                    return result;
                }
                if (complete) {
                    auto result = ContextResult(context);
                    result.responses.push_back(std::move(*complete));
                    return Complete(context, std::move(result));
                }
            }
            auto result = ContextResult(
                context, Error::ContextClosed, "Context closed while receive was waiting");
            Partial(context, result, Error::ContextClosed);
            result.terminal = true;
            return Complete(context, std::move(result));
        } catch (const std::invalid_argument&) {
            return fail(Error::IntegrityError, "Invalid MCU record metadata");
        } catch (const ipc::rpc::Error& error) {
            return fail(error.code() == ipc::rpc::ErrorCode::Timeout ? Error::ResponseTimeout
                                                                     : Error::McuError,
                        "MCU read/ACK failed; no UDS retransmission");
        } catch (const std::exception& error) {
            const std::string cause = error.what();
            return fail(cause == "RESOURCE_EXHAUSTED"   ? Error::ResourceExhausted
                            : cause == "STALE_MCU_BOOT" ? Error::Interrupted
                                                        : Error::McuError,
                        cause == "RESOURCE_EXHAUSTED" ? "Bounded result capacity exhausted"
                                                      : "MCU read/ACK failed");
        }
    }
    ExecutionResult Execute(const ExecutionRequest& input, const security::Peer& owner) {
        if (input.route == Route::Local)
            return ExecuteLocal(input);
        if (input.route != Route::External)
            return Result(input.request_id, Error::InvalidArgument, "Unknown supplied route");
        auto context = Admit(input, owner);
        std::unique_lock<std::mutex> readLock(context->readMutex);
        try {
            mcu::BeginTransferArgs args;
            args.operation_id = context->operation;
            args.expected_profile_revision = context->profile;
            args.addressing = input.addressing == Addressing::Physical ? "PHYSICAL" : "FUNCTIONAL";
            args.uds = input.uds_request;
            args.tx_budget_ms = input.tx_budget_ms;
            args.lifetime_ms = input.lifetime_ms;
            for (const auto& branch : input.branches) {
                mcu::TransferBranch b;
                b.bus_id = branch.bus_id;
                b.network_id = branch.network_id;
                b.lease_token = branch.lease_token;
                if (branch.target_id)
                    b.target_id = branch.target_id;
                if (branch.group_id)
                    b.group_id = branch.group_id;
                args.branches.push_back(std::move(b));
            }
            mcu::Reply<mcu::TransferResult> begin;
            const auto beginCall = Call(*context, context->outerEnd - cleanupReserve, 5000);
            try {
                begin = Mcu(beginCall).BeginTransfer(beginCall, args);
                Validate(*context, beginCall, begin);
            } catch (const ipc::rpc::Error&) {
                // Query the stable operation after a lost Begin reply. Never
                // send a second UDS request to establish its outcome.
                bool reconciled = false;
                try {
                    const auto call = Call(*context, context->outerEnd - replyReserve, 100);
                    mcu::TransferSelector selector;
                    selector.operation_id = context->operation;
                    begin = Mcu(call).GetTransfer(call, selector);
                    Validate(*context, call, begin);
                    reconciled = begin.result && begin.result->transfer_handle.transfer_id;
                } catch (
                    const std::exception&) { /* Retain uncertainty until signed Begin expiry. */
                }
                if (!reconciled) {
                    if (support::NowNs() <
                        static_cast<support::Deadline>(beginCall.call_deadline_mono_ns))
                        context->beginUncertainUntil = beginCall.call_deadline_mono_ns;
                    else
                        context->beginPending = false;
                    auto result = ContextResult(*context,
                                                Error::DispatchUncertain,
                                                "Begin reply lost; outcome not established");
                    result.cleanup_error = Cleanup(
                        *context,
                        true,
                        std::min(context->outerEnd - replyReserve, support::NowNs() + 100 * ms));
                    result.terminal = true;
                    return Complete(*context, std::move(result));
                }
            }
            if (begin.result && begin.result->transfer_handle.transfer_id)
                SetHandle(*context, *begin.result);
            context->beginPending = false;
            if (context->closed) {
                auto result = ContextResult(
                    *context, Error::Cancelled, "Cancelled while transport admission was pending");
                result.cleanup_error = Cleanup(
                    *context,
                    true,
                    std::min(context->outerEnd - replyReserve, support::NowNs() + 100 * ms));
                result.terminal = true;
                return Complete(*context, std::move(result));
            }
            if (begin.code) {
                auto result = ContextResult(*context, Error::McuError, begin.error);
                result.mcu_code = begin.code;
                result.mcu_error = begin.error;
                result.cleanup_error = Cleanup(
                    *context,
                    true,
                    std::min(context->outerEnd - replyReserve, support::NowNs() + 100 * ms));
                result.terminal = true;
                return Complete(*context, std::move(result));
            }
            if (!begin.result || !context->handle ||
                begin.result->profile_revision != context->profile)
                throw std::invalid_argument("MCU admitted profile/handle mismatch");
            std::uint64_t lastTx = 0;
            {
                std::lock_guard<std::mutex> lock(context->metadataMutex);
                if (context->tx.size() != input.branches.size())
                    throw std::invalid_argument("Missing branch TX outcomes");
                std::set<std::uint16_t> buses;
                for (const auto& tx : context->tx) {
                    const bool selected = std::any_of(
                        input.branches.begin(), input.branches.end(), [&](const Branch& branch) {
                            return branch.bus_id == tx.bus_id;
                        });
                    if (!selected || !buses.insert(tx.bus_id).second || tx.code ||
                        !tx.tx_monotonic_ns ||
                        tx.tx_monotonic_ns >
                            static_cast<std::uint64_t>(support::NowNs() + 100 * ms))
                        throw std::invalid_argument("Invalid confirmed TX outcome");
                    lastTx = std::max(lastTx, tx.tx_monotonic_ns);
                }
            }
            if (!lastTx)
                throw std::invalid_argument("Confirmed TX marker unavailable");
            context->receiveEnd =
                std::min(context->receiveEnd.load(),
                         static_cast<support::Deadline>(lastTx) + input.receive_window_ms * ms);
            return Read(*context, context->receiveEnd, context->outerEnd);
        } catch (const std::exception& error) {
            context->beginPending = false;
            const bool invalid = dynamic_cast<const std::invalid_argument*>(&error) != nullptr;
            auto result = ContextResult(*context,
                                        invalid ? Error::IntegrityError : Error::McuError,
                                        invalid ? "Invalid MCU admission metadata"
                                                : "MCU call failed without retransmission");
            Partial(*context, result, result.error);
            result.cleanup_error =
                Cleanup(*context,
                        true,
                        std::min(context->outerEnd - replyReserve, support::NowNs() + 100 * ms));
            result.terminal = true;
            return Complete(*context, std::move(result));
        }
    }
    ExecutionResult Control(const ControlRequest& input, bool cancel) {
        if (security::CurrentCaller().role != "NETWORK_MANAGER")
            return Result(input.request_id, Error::AccessDenied, "ADA authority required");
        try {
            auto context = Find(input, security::CurrentCaller());
            if (!context)
                return Result(input.request_id, Error::UnknownContext, "Context not retained");
            if (context->closed)
                return Complete(*context, ContextResult(*context));
            const auto end = std::min(input.caller_deadline, context->outerEnd);
            if (end <= support::NowNs() + replyReserve)
                return Complete(*context,
                                ContextResult(*context,
                                              Error::ApiDeadlineExceeded,
                                              "Caller deadline exhausted"));
            auto result = ContextResult(*context);
            result.cleanup_error = Cleanup(
                *context, cancel, std::min(end - replyReserve, support::NowNs() + 100 * ms));
            result.terminal = true;
            return Complete(*context, std::move(result));
        } catch (const std::invalid_argument&) {
            return Result(input.request_id, Error::InvalidArgument, "Invalid context identity");
        } catch (const std::exception&) {
            return Result(input.request_id, Error::AccessDenied, "Context ownership rejected");
        }
    }
    void Stop() {
        if (stopped.exchange(true))
            return;
        sweepWake.notify_all();
        if (sweeper.joinable())
            sweeper.join();
        std::shared_ptr<Context> context;
        {
            std::lock_guard<std::mutex> lock(mutex);
            context = active;
        }
        if (context && !context->closed)
            Cleanup(*context, true, support::NowNs() + 100 * ms);
    }
};
std::shared_ptr<RemoteDiagMgr> RemoteDiagMgr::create(ipc::rpc::Binder binder) {
    (void)security::InstanceId(); // Validate trusted configuration before publication.

    auto service = std::make_shared<RemoteDiagMgr>(binder);
    binder.onDisconnect([weak = std::weak_ptr<RemoteDiagMgr>(service)](ipc::EndpointId peer) {
        if (auto owner = weak.lock())
            owner->input_mgr_->OnPeerDisconnected({peer});
    });
    return service;
}
RemoteDiagMgr::RemoteDiagMgr(ipc::rpc::Binder binder)
    : impl_(std::make_unique<Impl>(binder)),
      input_mgr_(std::make_unique<RemoteDiagInputMgr>(main_looper_, *this)),
      main_thread_([this] { main_looper_.loop(); }) {
}
RemoteDiagMgr::~RemoteDiagMgr() {
    Stop();
}
void RemoteDiagMgr::Stop() {
    impl_->Stop();
    input_mgr_->Deactivate();
    main_looper_.quit();
    if (main_thread_.joinable())
        main_thread_.join();
}
ExecutionResult RemoteDiagMgr::Execute(const ExecutionRequest& input) {
    if (security::CurrentCaller().role != "NETWORK_MANAGER")
        return Result(input.request_id, Error::AccessDenied, "ADA authority required");
    if (!Identifier(input.request_id))
        return Result(input.request_id, Error::InvalidArgument, "Invalid request identity");
    if (impl_->stopped)
        return Result(input.request_id, Error::Unavailable, "RemoteDiag is stopping");
    try {
        return impl_->Execute(input, security::CurrentCaller());
    } catch (const std::invalid_argument&) {
        return Result(input.request_id, Error::InvalidArgument, "Invalid execution bounds");
    } catch (const std::exception& error) {
        const std::string cause = error.what();
        return Result(input.request_id,
                      cause == "BUSY"                     ? Error::Busy
                          : cause == "RESOURCE_EXHAUSTED" ? Error::ResourceExhausted
                                                          : Error::McuError,
                      "RemoteDiag admission/backend rejected");
    }
}
ExecutionResult RemoteDiagMgr::ContinueReceive(const ReceiveRequest& input) {
    if (security::CurrentCaller().role != "NETWORK_MANAGER")
        return Result(input.request_id, Error::AccessDenied, "ADA authority required");
    if (!Identifier(input.context_id))
        return Result(input.request_id, Error::InvalidArgument, "Context identity required");
    try {
        auto context = impl_->Find({input.request_id, input.context_id, input.caller_deadline},
                                   security::CurrentCaller());
        if (!context)
            return Result(input.request_id, Error::UnknownContext, "Context not retained");
        if (context->closed)
            return impl_->Complete(*context, ContextResult(*context, Error::ContextClosed));
        const auto end = std::min(input.caller_deadline, context->outerEnd);
        if (end <= support::NowNs() + replyReserve)
            return impl_->Complete(
                *context,
                ContextResult(*context, Error::ApiDeadlineExceeded, "Caller deadline exhausted"));
        std::unique_lock<std::mutex> readLock(context->readMutex, std::try_to_lock);
        if (!readLock.owns_lock())
            return impl_->Complete(
                *context, ContextResult(*context, Error::Busy, "One read per active context"));
        if (input.receive_deadline <= support::NowNs() ||
            input.receive_deadline > context->outerEnd)
            return impl_->Complete(
                *context,
                ContextResult(*context, Error::InvalidArgument, "Invalid continuation deadline"));
        return impl_->Read(*context, input.receive_deadline, end);
    } catch (const std::invalid_argument&) {
        return Result(input.request_id, Error::InvalidArgument, "Invalid context identity");
    } catch (const std::exception&) {
        return Result(input.request_id, Error::AccessDenied, "Context ownership rejected");
    }
}
ExecutionResult RemoteDiagMgr::Cancel(const ControlRequest& input) {
    return impl_->Control(input, true);
}
ExecutionResult RemoteDiagMgr::Close(const ControlRequest& input) {
    if (input.context_id.empty())
        return Result(input.request_id, Error::InvalidArgument, "Context identity required");
    return impl_->Control(input, false);
}
void RemoteDiagMgr::HandlePeerDisconnected(const PeerDisconnectedEvent& event) {
    impl_->Disconnect(event.peer);
}
} // namespace tcu::remotediag::service
