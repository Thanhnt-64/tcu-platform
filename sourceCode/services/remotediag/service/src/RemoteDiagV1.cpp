#include "RemoteDiagV1.h"
#include "Log.h"
#include <algorithm>
#include <atomic>
#include <cctype>
#include <condition_variable>
#include <thread>
#include <limits>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>
#include <utility>

namespace tcu::remotediag::service {
namespace {
using v1::Json;
constexpr std::int64_t ms = 1000000;
constexpr std::int64_t replyReserve = 20 * ms;
constexpr std::int64_t cleanupReserve = 120 * ms;
constexpr const char* mcuName = "tcu.mcu";
constexpr std::uint32_t mcuId = 0x1201;

std::uint64_t Decimal(const Json& value) {
    if (!value.is_string()) throw std::invalid_argument("decimal string required");
    const auto text = value.get<std::string>();
    if (text.empty() || text.size() > 20 || !std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; }))
        throw std::invalid_argument("invalid decimal string");
    std::size_t used = 0;
    const auto result = std::stoull(text, &used);
    if (used != text.size()) throw std::invalid_argument("invalid decimal string");
    return result;
}
std::int64_t Deadline(const Json& value) {
    const auto n = Decimal(value);
    if (n > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
        throw std::invalid_argument("deadline overflow");
    return static_cast<std::int64_t>(n);
}
unsigned Integer(const Json& value, unsigned low, unsigned high) {
    if (!value.is_number_unsigned() && !value.is_number_integer())
        throw std::invalid_argument("integer required");
    const auto number = value.get<std::int64_t>();
    if (number < low || number > high) throw std::invalid_argument("integer outside bounds");
    return static_cast<unsigned>(number);
}
std::string Identifier(const Json& value) {
    if (!value.is_string()) throw std::invalid_argument("identifier string required");
    auto text = value.get<std::string>();
    if (text.empty() || text.size() > 64 || !std::all_of(text.begin(), text.end(), [](unsigned char c) { return c >= 0x21 && c <= 0x7e; }))
        throw std::invalid_argument("identifier outside bounds");
    return text;
}
ipc::Bytes BootBytes(const std::string& text) {
    if (text.size() != 36) throw std::invalid_argument("MCU boot UUID required");
    std::string hex;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (text[i] != '-') throw std::invalid_argument("invalid UUID delimiter");
        } else {
            const auto c = static_cast<unsigned char>(text[i]);
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
                throw std::invalid_argument("canonical MCU boot UUID required");
            hex.push_back(static_cast<char>(std::toupper(c)));
        }
    }
    return v1::ParseHex(hex);
}
std::uint64_t Be(const ipc::Bytes& bytes, std::size_t offset, unsigned length) {
    std::uint64_t out = 0;
    for (unsigned i = 0; i < length; ++i) out = (out << 8) | bytes.at(offset + i);
    return out;
}
struct Assembly {
    unsigned response = 0, bus = 0, source = 0, total = 0;
    std::uint64_t receivedAt = 0;
    ipc::Bytes bytes;
};
struct Context {
    std::string id, request, operation, boot;
    v1::Peer owner;
    Json handle = nullptr;
    Json tx = Json::array();
    unsigned profile = 1, maxBytes = 24576, maxPdus = 6;
    std::set<std::pair<unsigned, unsigned>> sources;
    std::int64_t outerEnd = 0, lifetimeEnd = 0;
    std::atomic<std::int64_t> receiveEnd{0}, disconnectedAt{0};
    std::uint64_t cursor = 0;
    unsigned lastResponse = 0, totalBytes = 0, pdus = 0;
    Assembly assembly;
    std::atomic<bool> closed{false};
    std::atomic<std::int64_t> closedAt{0};
    std::mutex readMutex, metadataMutex;
};
Json Result(const std::string& request, const std::string& error = "OK", const std::string& detail = "") {
    return Json{{"request_id", request}, {"error", error}, {"detail", detail},
                {"responses", Json::array()}, {"partial_data", Json::array()},
                {"context_id", nullptr}, {"terminal", true}, {"dispatch_outcomes", Json::array()}};
}
Json ContextResult(const Context& context, const std::string& error = "OK", const std::string& detail = "") {
    auto result = Result(context.request, error, detail);
    result["context_id"] = context.id;
    result["terminal"] = context.closed.load();
    result["receive_deadline_mono_ns"] = std::to_string(context.receiveEnd.load());
    return result;
}
void Partial(const Context& context, Json& result, const std::string& cause) {
    const auto& assembly = context.assembly;
    if (!assembly.bytes.empty()) {
        result["partial_data"].push_back(Json{{"bus_id", assembly.bus}, {"responder_id", assembly.source},
            {"response_id", assembly.response}, {"expected_length", assembly.total},
            {"received_length", assembly.bytes.size()}, {"prefix_hex", v1::UpperHex(assembly.bytes)},
            {"cause", cause}});
    }
}
}

struct RemoteDiagV1::Impl : public std::enable_shared_from_this<RemoteDiagV1::Impl> {
    explicit Impl(v1::Runtime& value) : runtime(value), sweeper([this] { Sweep(); }) {}
    ~Impl() { Stop(); }
    v1::Runtime& runtime;
    std::mutex mutex;
    std::map<std::string, std::shared_ptr<Context>> contexts;
    std::shared_ptr<Context> active;
    bool localActive = false; // protected by mutex; shares main admission slot
    std::atomic<bool> stopped{false};
    std::mutex sweepMutex;
    std::condition_variable sweepWake;
    std::thread sweeper;

    Json Mcu(Context& context, const std::string& operation, const Json& arguments,
             std::int64_t deadline, unsigned ceilingMs) {
        const auto now = v1::NowNs();
        const auto end = std::min(deadline, now + static_cast<std::int64_t>(ceilingMs) * ms);
        if (end <= now + ms) throw std::runtime_error("MCU call budget exhausted");
        Json request{{"api_major", 1}, {"rpc_id", v1::Uuid()},
            {"caller_instance_id", runtime.InstanceId()}, {"expected_mcu_boot_id", context.boot},
            {"call_deadline_mono_ns", std::to_string(end)}, {"operation", operation}, {"arguments", arguments}};
        const auto timeout = std::chrono::milliseconds(std::max<std::int64_t>(1, (end - now) / ms));
        auto reply = runtime.Call(mcuName, mcuId, request, timeout);
        if (reply.is_object() && reply.contains("mcu_boot_id") && reply.at("mcu_boot_id") != context.boot)
            throw std::runtime_error("STALE_MCU_BOOT");
        if (!reply.is_object() || reply.at("rpc_id") != request.at("rpc_id") ||
            !reply.at("code").is_number_integer() ||
            !reply.at("error").is_string() || !reply.contains("result"))
            throw std::invalid_argument("MCU reply context mismatch");
        Integer(reply.at("code"), 0, 35);
        return reply;
    }
    Json Metadata(Context& context) {
        std::lock_guard<std::mutex> lock(context.metadataMutex);
        if (!context.handle.is_null()) return Json{{"transfer_handle", context.handle}};
        return Json{{"operation_id", context.operation}};
    }
    Json CompleteResult(Context& context, Json result) {
        std::lock_guard<std::mutex> lock(context.metadataMutex);
        result["dispatch_outcomes"] = context.tx;
        return result;
    }
    void Finish(Context& context) {
        context.closed = true;
        context.closedAt = v1::NowNs();
        std::lock_guard<std::mutex> lock(mutex);
        if (active.get() == &context) active.reset();
    }
    std::string Cleanup(Context& context, bool cancel, std::int64_t deadline) {
        std::string uncertainty;
        const auto metadata = Metadata(context);
        try {
            if (cancel) {
                auto args = metadata;
                args["reason"] = "REMOTE_DIAG_STOP";
                const auto result = Mcu(context, "CancelTransfer", args, deadline, 100);
                if (result.at("code") != 0 && result.at("error") != "HANDLE_CLOSED")
                    uncertainty = result.at("error").get<std::string>();
            }
            auto args = metadata;
            args["reason"] = "REMOTE_DIAG_CLOSE";
            const auto result = Mcu(context, "CloseTransfer", args, deadline, 100);
            if (result.at("code") != 0 && result.at("error") != "HANDLE_CLOSED")
                uncertainty = result.at("error").get<std::string>();
        } catch (const std::exception&) { uncertainty = "MCU_CLEANUP_UNCERTAIN"; }
        Finish(context);
        return uncertainty;
    }
    std::shared_ptr<Context> Find(const Json& input, const v1::Peer& owner) {
        const auto request = Identifier(input.at("request_id"));
        std::lock_guard<std::mutex> lock(mutex);
        std::shared_ptr<Context> context;
        if (!input.contains("context_id") && input.at("operation") == "Cancel") {
            // The owner can interrupt a still-blocking first Execute call using
            // its known request ID before a context handle has been returned.
            if (!active || active->request != request) return {};
            context = active;
        } else {
            const auto found = contexts.find(Identifier(input.at("context_id")));
            if (found == contexts.end()) return {};
            context = found->second;
        }
        if (context->request != request || context->owner.instance != owner.instance || context->owner.role != owner.role)
            throw std::runtime_error("ACCESS_DENIED");
        context->owner.endpoint = owner.endpoint;
        context->disconnectedAt = 0;
        return context;
    }
    void Disconnect(ipc::EndpointId endpoint) {
        std::lock_guard<std::mutex> lock(mutex);
        if (active && active->owner.endpoint == endpoint) active->disconnectedAt = v1::NowNs();
        sweepWake.notify_all();
    }
    void Sweep() {
        while (!stopped.load()) {
            std::unique_lock<std::mutex> waitLock(sweepMutex);
            sweepWake.wait_for(waitLock, std::chrono::milliseconds(50));
            waitLock.unlock();
            std::shared_ptr<Context> context;
            {
                std::lock_guard<std::mutex> lock(mutex);
                if (active) {
                    const auto now = v1::NowNs();
                    const auto lost = active->disconnectedAt.load();
                    if (now >= active->outerEnd || now >= active->lifetimeEnd ||
                        (lost && now - lost >= 5000 * ms)) context = active;
                }
            }
            if (context && !context->closed.load()) Cleanup(*context, true, v1::NowNs() + 100 * ms);
        }
    }
    std::shared_ptr<Context> Admit(const Json& input, const v1::Peer& owner) {
        auto context = std::make_shared<Context>();
        context->id = v1::Uuid();
        context->operation = v1::Uuid();
        context->owner = owner;
        context->request = Identifier(input.at("request_id"));
        context->boot = input.at("expected_mcu_boot_id").get<std::string>();
        BootBytes(context->boot);
        context->profile = Integer(input.at("expected_profile_revision"), 1, 0x7fffffff);
        context->outerEnd = Deadline(input.at("caller_deadline_mono_ns"));
        context->receiveEnd = Deadline(input.at("receive_deadline_mono_ns"));
        const auto lifetime = Integer(input.at("lifetime_ms"), 1, 30000);
        context->lifetimeEnd = v1::NowNs() + static_cast<std::int64_t>(lifetime) * ms;
        context->maxBytes = input.contains("max_result_bytes") ? Integer(input.at("max_result_bytes"), 1, 24576) : 24576;
        context->maxPdus = input.contains("max_pdus") ? Integer(input.at("max_pdus"), 1, 6) : 6;
        if (context->outerEnd <= v1::NowNs() + cleanupReserve + replyReserve ||
            context->receiveEnd <= v1::NowNs() || context->receiveEnd > context->outerEnd)
            throw std::invalid_argument("invalid response/caller deadlines");
        const auto addressing = input.at("addressing").get<std::string>();
        if (addressing != "PHYSICAL" && addressing != "FUNCTIONAL")
            throw std::invalid_argument("invalid addressing");
        const auto uds = v1::ParseHex(input.at("uds_hex").get<std::string>());
        if (uds.empty() || uds.size() > 4095 || (addressing == "FUNCTIONAL" && uds.size() > 7))
            throw std::invalid_argument("invalid UDS payload length");
        const auto& branches = input.at("branches");
        if (!branches.is_array() || branches.empty() || branches.size() > 2 ||
            (addressing == "PHYSICAL" && branches.size() != 1))
            throw std::invalid_argument("invalid branch plan");
        std::set<unsigned> buses;
        for (const auto& branch : branches) {
            const auto bus = Integer(branch.at("bus_id"), 1, 2);
            if (!buses.insert(bus).second || Identifier(branch.at("network_id")).empty())
                throw std::invalid_argument("duplicate/invalid branch");
            const auto token = branch.at("lease_token").get<std::string>();
            if (token.empty() || token.size() > 128) throw std::invalid_argument("invalid delegated lease");
            if (addressing == "PHYSICAL") {
                Integer(branch.at("target_id"), 1, 65535);
                if (branch.contains("group_id")) throw std::invalid_argument("ambiguous physical target");
            } else {
                Integer(branch.at("group_id"), 1, 65535);
                if (branch.contains("target_id")) throw std::invalid_argument("ambiguous functional target");
            }
        }
        const auto& sources = input.at("allowed_sources");
        if (!sources.is_array() || sources.empty() || sources.size() > 8)
            throw std::invalid_argument("invalid source allowance");
        for (const auto& source : sources) {
            const auto bus = Integer(source.at("bus_id"), 1, 2);
            const auto ecu = Integer(source.at("responder_id"), 1, 65535);
            if (!buses.count(bus) || !context->sources.emplace(bus, ecu).second)
                throw std::invalid_argument("invalid/duplicate source allowance");
        }
        if (addressing == "PHYSICAL" && (context->sources.size() != 1 ||
            context->sources.begin()->second != branches.at(0).at("target_id").get<unsigned>()))
            throw std::invalid_argument("physical source does not match supplied target");
        Integer(input.at("tx_budget_ms"), 1, 5000);
        if (input.contains("timer_start")) {
            if (input.at("timer_start") != "CONFIRMED_TX") throw std::invalid_argument("unsupported timer start");
            Integer(input.at("receive_window_ms"), 1, 10000);
        }
        std::lock_guard<std::mutex> lock(mutex);
        const auto now = v1::NowNs();
        for (auto it = contexts.begin(); it != contexts.end();) {
            if (it->second->closed.load() && now - it->second->closedAt.load() > 5000 * ms)
                it = contexts.erase(it);
            else ++it;
        }
        if (stopped || active || localActive) throw std::runtime_error("BUSY");
        if (contexts.size() >= 64) throw std::runtime_error("RESOURCE_EXHAUSTED");
        contexts.emplace(context->id, context);
        active = context;
        return context;
    }
    void SetHandle(Context& context, const Json& result) {
        if (!result.is_object() || !result.contains("transfer_handle"))
            throw std::invalid_argument("MCU admission handle absent");
        const auto& handle = result.at("transfer_handle");
        if (handle.at("mcu_boot_id") != context.boot || Decimal(handle.at("transfer_id")) == 0)
            throw std::invalid_argument("MCU admission handle invalid");
        std::lock_guard<std::mutex> lock(context.metadataMutex);
        context.handle = handle;
        if (result.contains("tx_outcomes")) {
            if (!result.at("tx_outcomes").is_array() || result.at("tx_outcomes").size() > 2)
                throw std::invalid_argument("invalid TX outcomes");
            context.tx = result.at("tx_outcomes");
        }
    }
    Json ExecuteLocal(const Json& input) {
        const auto request = Identifier(input.at("request_id"));
        const auto callerEnd = Deadline(input.at("caller_deadline_mono_ns"));
        auto receiveEnd = Deadline(input.at("receive_deadline_mono_ns"));
        if (input.contains("receive_window_ms"))
            receiveEnd = std::min(receiveEnd,v1::NowNs()+static_cast<std::int64_t>(Integer(input.at("receive_window_ms"),1,10000))*ms);
        const auto addressing = input.at("addressing").get<std::string>();
        const auto bytes = v1::ParseHex(input.at("uds_hex").get<std::string>());
        if (input.contains("timer_start") && input.at("timer_start") != "LOCAL_DISPATCH")
            return Result(request,"INVALID_ARGUMENT","Local receive window starts at local dispatch");
        if ((addressing != "PHYSICAL" && addressing != "FUNCTIONAL") || bytes.empty() || bytes.size() > 4095 ||
            receiveEnd > callerEnd || std::min(callerEnd, receiveEnd) <= v1::NowNs() + replyReserve)
            return Result(request, "INVALID_ARGUMENT", "Invalid local request or expired deadline");
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (stopped || active || localActive) return Result(request, "BUSY", "Main admission slot occupied");
            localActive = true;
        }
        struct Release {
            Impl& self;
            ~Release() { std::lock_guard<std::mutex> lock(self.mutex); self.localActive = false; }
        } release{*this};
        const auto end = std::min(callerEnd, receiveEnd) - replyReserve;
        auto result = Result(request);
        try {
            Json local{{"api_major",1},{"operation","Execute"},{"request_id",request},
                       {"target","CURRENT_TCU"},{"addressing",addressing},{"uds_hex",input.at("uds_hex")},
                       {"call_deadline_mono_ns",std::to_string(end)}};
            const auto timeout = std::chrono::milliseconds(std::max<std::int64_t>(1,(end-v1::NowNs())/ms));
            const auto reply = runtime.Call("tcu.diagnostic",0x1301,local,timeout);
            if (reply.at("api_major") != 1 || reply.at("request_id") != request ||
                reply.at("source") != "CURRENT_TCU" || !reply.at("error").is_string() ||
                !reply.at("suppressed").is_boolean())
                throw std::invalid_argument("Local Diagnostic reply identity/type mismatch");
            if (reply.at("error") != "OK") {
                const auto error = reply.at("error").get<std::string>();
                result["error"] = error == "BACKEND_UNAVAILABLE" || error == "NOT_READY" ? "BACKEND_UNAVAILABLE" :
                    error == "API_DEADLINE_EXCEEDED" ? "RESPONSE_TIMEOUT" :
                    error == "RESOURCE_EXHAUSTED" ? "RESOURCE_EXHAUSTED" : "DIAGNOSTIC_ERROR";
                result["detail"] = "Local Diagnostic returned a platform error";
                return result;
            }
            const bool suppressed = reply.at("suppressed").get<bool>();
            result["suppressed"] = suppressed;
            if (suppressed) {
                if (!reply.at("uds_hex").is_null()) throw std::invalid_argument("Suppressed reply contains PDU");
            } else {
                const auto pdu = v1::ParseHex(reply.at("uds_hex").get<std::string>());
                if (pdu.empty() || pdu.size() > 128) throw std::invalid_argument("Invalid local PDU size");
                result["responses"].push_back({{"bus_id",0},{"responder_id",0},{"response_id",1},
                    {"uds_hex",v1::UpperHex(pdu)},{"rx_monotonic_ns",std::to_string(v1::NowNs())}});
            }
            if (reply.contains("did_lengths")) {
                const auto& lengths = reply.at("did_lengths");
                if (!lengths.is_object() || lengths.size() > 8) throw std::invalid_argument("Invalid local DID catalog");
                for (const auto& entry : lengths.items()) {
                    const auto did = v1::ParseHex(entry.key());
                    if (did.size() != 2) throw std::invalid_argument("Invalid local DID key");
                    Integer(entry.value(),1,32);
                }
                result["did_lengths"] = lengths;
            }
            return result;
        } catch (const ipc::rpc::Error& error) {
            return Result(request,error.code() == ipc::rpc::ErrorCode::Timeout ? "RESPONSE_TIMEOUT" : "BACKEND_UNAVAILABLE",
                          "Local Diagnostic RPC failed; operation not replayed");
        } catch (const std::exception&) {
            return Result(request,"INTEGRITY_ERROR","Invalid local Diagnostic reply");
        }
    }
    Json Execute(const Json& input, const v1::Peer& owner) {
        const auto request = Identifier(input.at("request_id"));
        const auto route = input.at("route").get<std::string>();
        if (route == "LOCAL") {
            return ExecuteLocal(input);
        }
        if (route != "EXTERNAL") return Result(request, "INVALID_ARGUMENT", "Unknown supplied route");
        auto context = Admit(input, owner);
        std::unique_lock<std::mutex> readLock(context->readMutex);
        try {
            auto arguments = Json{{"operation_id", context->operation}, {"expected_profile_revision", context->profile},
                {"addressing", input.at("addressing")}, {"branches", input.at("branches")},
                {"uds_hex", input.at("uds_hex")}, {"tx_budget_ms", input.at("tx_budget_ms")},
                {"lifetime_ms", input.at("lifetime_ms")}};
            Json begin;
            try {
                begin = Mcu(*context, "BeginTransfer", arguments, context->outerEnd - cleanupReserve, 5000);
            } catch (const ipc::rpc::Error&) {
                // Lost Begin response: query the same operation, never issue a new UDS request.
                begin = Mcu(*context, "GetTransfer", Json{{"operation_id", context->operation}},
                            context->outerEnd - replyReserve, 100);
                if (begin.at("code") != 0 || !begin.at("result").is_object() ||
                    !begin.at("result").contains("transfer_handle")) {
                    auto result = ContextResult(*context, "DISPATCH_UNCERTAIN", "Begin reply lost; operation outcome not established");
                    result["cleanup_error"] = Cleanup(*context, true, std::min(context->outerEnd - replyReserve, v1::NowNs() + 100 * ms));
                    result["terminal"] = true;
                    return CompleteResult(*context, std::move(result));
                }
            }
            if (begin.at("result").is_object() && begin.at("result").contains("transfer_handle"))
                SetHandle(*context, begin.at("result"));
            if (context->closed.load()) {
                // Cancel may race a queued Begin before MCU admission exists.
                // Reconcile the returned handle instead of abandoning an
                // operation that could have been admitted after early cleanup.
                auto result=ContextResult(*context,"CANCELLED","Cancelled while transport admission was pending");
                result["cleanup_error"]=Cleanup(*context,true,std::min(context->outerEnd-replyReserve,v1::NowNs()+100*ms));
                result["terminal"]=true;
                return CompleteResult(*context,std::move(result));
            }
            if (begin.at("code") != 0) {
                auto result = ContextResult(*context, "MCU_ERROR", begin.at("error").get<std::string>());
                result["mcu_error"] = begin.at("error");
                result["mcu_code"] = begin.at("code");
                result["cleanup_error"] = Cleanup(*context, true, std::min(context->outerEnd - replyReserve, v1::NowNs() + 100 * ms));
                result["terminal"] = true;
                return CompleteResult(*context, std::move(result));
            }
            if (context->handle.is_null() || begin.at("result").value("profile_revision", 0U) != context->profile)
                throw std::invalid_argument("MCU admitted profile/handle mismatch");
            if (input.contains("timer_start")) {
                std::uint64_t lastTx = 0;
                for (const auto& outcome : context->tx) {
                    if (outcome.at("code") != 0) throw std::invalid_argument("failed TX in successful admission");
                    const auto timestamp = Decimal(outcome.at("tx_monotonic_ns"));
                    if (timestamp == 0 || timestamp > static_cast<std::uint64_t>(v1::NowNs() + 100 * ms))
                        throw std::invalid_argument("invalid confirmed TX timestamp");
                    lastTx = std::max(lastTx, timestamp);
                }
                if (!lastTx) throw std::invalid_argument("confirmed TX marker unavailable");
                const auto window = Integer(input.at("receive_window_ms"), 1, 10000);
                context->receiveEnd = std::min(context->receiveEnd.load(), static_cast<std::int64_t>(lastTx) + window * ms);
            }
            IPC_LOG_DEBUG("Remote receive window_ms=" << (context->receiveEnd-v1::NowNs())/ms
                          << " lifetime_ms=" << (context->lifetimeEnd-v1::NowNs())/ms);
            return Read(*context, context->receiveEnd.load(), context->outerEnd);
        } catch (const std::invalid_argument&) {
            auto result = ContextResult(*context, "INTEGRITY_ERROR", "Invalid MCU admission/record metadata");
            Partial(*context, result, "INTEGRITY_ERROR");
            result["cleanup_error"] = Cleanup(*context, true, std::min(context->outerEnd - replyReserve, v1::NowNs() + 100 * ms));
            result["terminal"] = true;
            return CompleteResult(*context, std::move(result));
        } catch (const std::exception&) {
            auto result = ContextResult(*context, "MCU_ERROR", "MCU call failed without retransmission");
            Partial(*context, result, "MCU_ERROR");
            result["cleanup_error"] = Cleanup(*context, true, std::min(context->outerEnd - replyReserve, v1::NowNs() + 100 * ms));
            result["terminal"] = true;
            return CompleteResult(*context, std::move(result));
        }
    }
    Json Read(Context& context, std::int64_t receiveEnd, std::int64_t callerEnd) {
        context.receiveEnd = std::min({receiveEnd, callerEnd - cleanupReserve, context.lifetimeEnd});
        std::optional<Json> retainedResponse;
        auto fail = [&](const std::string& error, const std::string& detail) {
            auto result = ContextResult(context, error, detail);
            Partial(context, result, error);
            if (retainedResponse) result["responses"].push_back(*retainedResponse);
            result["cleanup_error"] = Cleanup(context, true, std::min(callerEnd - replyReserve, v1::NowNs() + 100 * ms));
            result["terminal"] = true;
            return CompleteResult(context, std::move(result));
        };
        try {
            while (!context.closed.load()) {
                const auto now = v1::NowNs();
                if (context.receiveEnd <= now + replyReserve)
                    return fail("RESPONSE_TIMEOUT", "Receive/assembly window expired");
                const auto waitMs = static_cast<unsigned>(std::min<std::int64_t>(1000, (context.receiveEnd - now - replyReserve) / ms));
                auto arguments = Metadata(context);
                arguments["cursor"] = std::to_string(context.cursor);
                arguments["max_wait_ms"] = waitMs;
                const auto reply = Mcu(context, "ReadChunk", arguments,
                    // Reserve IPC resolution/delivery as well as MCU's20ms
                    // reply margin. The overall receive deadline never moves.
                    std::min<std::int64_t>(context.receiveEnd.load(), now + (waitMs + 40LL) * ms), 1040);
                const auto code = reply.at("code").get<unsigned>();
                if (code == 27) continue; // NO_DATA is not a UDS timeout by itself.
                if (code == 35) {
                    auto result = ContextResult(context, "END_OF_STREAM", "Backend record stream ended");
                    result["cleanup_error"] = Cleanup(context, false, std::min(callerEnd - replyReserve, v1::NowNs() + 100 * ms));
                    result["terminal"] = true;
                    return CompleteResult(context, std::move(result));
                }
                if (code != 0) {
                    if (code == 7 && v1::NowNs() + replyReserve >= context.receiveEnd)
                        return fail("RESPONSE_TIMEOUT", "Read reached configured window");
                    return fail(code == 15 ? "INTERRUPTED" : "MCU_ERROR", reply.at("error").get<std::string>());
                }
                const auto bytes = v1::ParseHex(reply.at("result").at("record_hex").get<std::string>());
                auto complete = AcceptRecord(context, bytes);
                if (complete && complete->contains("uds_hex")) retainedResponse = *complete;
                auto ackArguments = Metadata(context);
                ackArguments["through_sequence"] = std::to_string(context.cursor);
                Json ack;
                try {
                    ack = Mcu(context, "AckRecords", ackArguments,
                        std::min(callerEnd - replyReserve, v1::NowNs() + 100 * ms), 100);
                } catch (const ipc::rpc::Error&) {
                    // Idempotent ACK retry may release bytes once; never reissues UDS.
                    ack = Mcu(context, "AckRecords", ackArguments,
                        std::min(callerEnd - replyReserve, v1::NowNs() + 100 * ms), 100);
                }
                if (ack.at("code") != 0) return fail("MCU_ERROR", "MCU ACK rejected retained record");
                ++context.cursor;
                if (complete.has_value()) {
                    const auto& response = *complete;
                    if (response.contains("event_error")) {
                        const auto eventCode = response.at("event_code").get<unsigned>();
                        const auto error = eventCode == 0 ? "END_OF_STREAM" : eventCode == 30 ? "RESPONSE_TIMEOUT" : "TRANSPORT_ERROR";
                        auto result = fail(error, response.at("event_error").get<std::string>());
                        result["transport_errors"] = Json::array({response});
                        return result;
                    }
                    auto result = ContextResult(context);
                    result["responses"].push_back(response);
                    return CompleteResult(context, std::move(result));
                }
            }
            auto result = ContextResult(context, "CONTEXT_CLOSED", "Context closed while receive was waiting");
            Partial(context, result, "CONTEXT_CLOSED");
            result["terminal"] = true;
            return CompleteResult(context, std::move(result));
        } catch (const Json::exception&) {
            return fail("INTEGRITY_ERROR", "Missing/wrong typed MCU record metadata");
        } catch (const std::invalid_argument&) {
            return fail("INTEGRITY_ERROR", "Invalid MCU record metadata");
        } catch (const ipc::rpc::Error& error) {
            return fail(error.code() == ipc::rpc::ErrorCode::Timeout ? "RESPONSE_TIMEOUT" : "MCU_ERROR",
                        "MCU read/ACK call failed; no UDS retransmission");
        } catch (const std::exception& error) {
            const std::string cause = error.what();
            return fail(cause == "RESOURCE_EXHAUSTED" ? cause : cause == "STALE_MCU_BOOT" ? "INTERRUPTED" : "MCU_ERROR",
                        cause == "RESOURCE_EXHAUSTED" ? "Bounded result capacity exhausted" : "MCU read/ACK call failed");
        }
    }
    std::optional<Json> AcceptRecord(Context& context, const ipc::Bytes& bytes) {
        if (bytes.size() < 64 || Be(bytes, 0, 2) != 1)
            throw std::invalid_argument("invalid record major/length");
        const auto type = bytes[2], flags = bytes[3];
        const auto boot = BootBytes(context.boot);
        if (!std::equal(boot.begin(), boot.end(), bytes.begin() + 4))
            throw std::invalid_argument("stale MCU record boot");
        const auto metadata = Metadata(context);
        if (Be(bytes, 20, 8) != Decimal(metadata.at("transfer_handle").at("transfer_id")) ||
            Be(bytes, 28, 8) != context.cursor)
            throw std::invalid_argument("record handle/sequence mismatch");
        const auto response = static_cast<unsigned>(Be(bytes, 36, 4));
        const auto bus = static_cast<unsigned>(Be(bytes, 40, 2));
        const auto source = static_cast<unsigned>(Be(bytes, 42, 2));
        const auto offset = static_cast<unsigned>(Be(bytes, 44, 4));
        const auto total = static_cast<unsigned>(Be(bytes, 48, 4));
        const auto count = static_cast<unsigned>(Be(bytes, 52, 2));
        const auto code = static_cast<unsigned>(Be(bytes, 54, 2));
        const auto timestamp = Be(bytes, 56, 8);
        if (bytes.size() != 64 + count || timestamp == 0 ||
            timestamp > static_cast<std::uint64_t>(v1::NowNs() + 100 * ms))
            throw std::invalid_argument("invalid record size/timestamp");
        if (type != 1) {
            if ((type != 2 && type != 3) || flags || response || offset || total || count || code > 35 ||
                (!bus && source) || (bus && !std::any_of(context.sources.begin(), context.sources.end(),
                    [bus](const auto& entry) { return entry.first == bus; })) ||
                (source && !context.sources.count({bus, source})))
                throw std::invalid_argument("invalid event record");
            if (type == 2 && code == 0) throw std::invalid_argument("transport error has no cause");
            return Json{{"event_error", type == 3 && code == 0 ? "END_OF_STREAM" : "MCU_TRANSPORT_EVENT"},
                        {"event_code", code}, {"bus_id", bus}, {"responder_id", source},
                        {"rx_monotonic_ns", std::to_string(timestamp)}};
        }
        if ((flags & ~1U) || !response || !bus || !source || code || !count || count > 256 ||
            !total || total > 4095 || offset > total || count > total - offset ||
            !context.sources.count({bus, source}) || (flags == 0 && (count != 256 || offset + count >= total)) ||
            (flags == 1 && offset + count != total))
            throw std::invalid_argument("invalid DATA invariants/source");
        auto& assembly = context.assembly;
        if (assembly.bytes.empty()) {
            if (offset != 0 || response != context.lastResponse + 1)
                throw std::invalid_argument("new PDU order mismatch");
            if (context.pdus >= context.maxPdus) throw std::runtime_error("RESOURCE_EXHAUSTED");
            assembly = Assembly{response, bus, source, total, timestamp, {}};
        }
        if (assembly.response != response || assembly.bus != bus || assembly.source != source ||
            assembly.total != total || assembly.receivedAt != timestamp || assembly.bytes.size() != offset)
            throw std::invalid_argument("PDU chunk continuity mismatch");
        if (context.totalBytes > context.maxBytes || count > context.maxBytes - context.totalBytes)
            throw std::runtime_error("RESOURCE_EXHAUSTED");
        assembly.bytes.insert(assembly.bytes.end(), bytes.begin() + 64, bytes.end());
        context.totalBytes += count;
        if (!flags) return std::nullopt;
        Json result{{"bus_id", bus}, {"responder_id", source}, {"response_id", response},
                    {"uds_hex", v1::UpperHex(assembly.bytes)}, {"rx_monotonic_ns", std::to_string(timestamp)}};
        context.lastResponse = response;
        ++context.pdus;
        assembly = Assembly{};
        return result;
    }
    Json Invoke(const Json& input) {
        std::string request;
        try {
            if (!input.is_object() || !input.at("api_major").is_number_integer() || input.at("api_major") != 1)
                return Result("", "UNSUPPORTED_VERSION", "RemoteDiag API major1 required");
            request = Identifier(input.at("request_id"));
            const auto owner = v1::CurrentCaller();
            if (owner.role != "NETWORK_MANAGER") return Result(request, "ACCESS_DENIED", "ADA authority required");
            const auto operation = input.at("operation").get<std::string>();
            if (stopped) return Result(request, "UNAVAILABLE", "RemoteDiag is stopping");
            if (operation == "Execute") return Execute(input, owner);
            if (operation != "ContinueReceive" && operation != "Close" && operation != "Cancel")
                return Result(request, "UNSUPPORTED_OPERATION", "Unknown RemoteDiag operation");
            auto context = Find(input, owner);
            if (!context) return Result(request, "UNKNOWN_CONTEXT", "Context not retained");
            if (context->closed.load()) {
                auto result = ContextResult(*context, operation == "ContinueReceive" ? "CONTEXT_CLOSED" : "OK");
                result["terminal"] = true;
                return CompleteResult(*context, std::move(result));
            }
            const auto callerEnd = std::min(Deadline(input.at("caller_deadline_mono_ns")), context->outerEnd);
            if (callerEnd <= v1::NowNs() + replyReserve)
                return CompleteResult(*context, ContextResult(*context, "API_DEADLINE_EXCEEDED", "Caller deadline exhausted"));
            if (operation != "ContinueReceive") {
                auto result = ContextResult(*context);
                result["cleanup_error"] = Cleanup(*context, operation == "Cancel", std::min(callerEnd - replyReserve, v1::NowNs() + 100 * ms));
                result["terminal"] = true;
                return CompleteResult(*context, std::move(result));
            }
            std::unique_lock<std::mutex> readLock(context->readMutex, std::try_to_lock);
            if (!readLock.owns_lock()) return CompleteResult(*context, ContextResult(*context, "BUSY", "One read per active context"));
            return Read(*context, Deadline(input.at("receive_deadline_mono_ns")), callerEnd);
        } catch (const Json::exception&) { return Result(request, "INVALID_ARGUMENT", "Missing/wrong typed RemoteDiag field"); }
        catch (const std::invalid_argument&) { return Result(request, "INVALID_ARGUMENT", "Invalid RemoteDiag field/bounds"); }
        catch (const std::exception& error) {
            const std::string what = error.what();
            if (what == "ACCESS_DENIED" || what == "BUSY" || what == "RESOURCE_EXHAUSTED")
                return Result(request, what, "RemoteDiag admission/ownership rejected");
            return Result(request, "MCU_ERROR", "RemoteDiag backend call failed");
        }
    }
    void Stop() {
        if (stopped.exchange(true)) return;
        sweepWake.notify_all();
        if (sweeper.joinable()) sweeper.join();
        std::shared_ptr<Context> context;
        { std::lock_guard<std::mutex> lock(mutex); context = active; }
        if (context && !context->closed.load()) Cleanup(*context, true, v1::NowNs() + 100 * ms);
    }
};
RemoteDiagV1::RemoteDiagV1(v1::Runtime& runtime) : impl_(std::make_shared<Impl>(runtime)) {
    runtime.OnDisconnect([weak = std::weak_ptr<Impl>(impl_)](ipc::EndpointId endpoint) {
        if (auto owner = weak.lock()) owner->Disconnect(endpoint);
    });
}
RemoteDiagV1::~RemoteDiagV1() { Stop(); }
Json RemoteDiagV1::Invoke(const Json& input) { return impl_->Invoke(input); }
void RemoteDiagV1::Stop() { impl_->Stop(); }
} // namespace tcu::remotediag::service

#ifdef TCU_REMOTEDIAG_V1_MAIN
int main(int argc, char** argv) {
    return tcu::v1::RunService<tcu::remotediag::RemoteDiagV1Api,
                             tcu::remotediag::service::RemoteDiagV1>(argc, argv);
}
#endif
