#include "ADAV1Mgr.h"
#include "IADAV1.h"
#include "UdsValidation.h"
#include "Log.h"
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <thread>

namespace tcu::ada::service {
namespace rpc = tcu::v1;
using Json = rpc::Json;
namespace {
constexpr std::int64_t nsPerMs = 1000000;
constexpr std::int64_t cleanupReserve = 650 * nsPerMs;
constexpr std::size_t maxResultBytes = 24576;
constexpr std::size_t maxPdus = 6;
constexpr std::uint32_t mcuService = 0x1201;
constexpr std::uint32_t remoteService = 0x1001;
struct Failure : std::runtime_error {
    std::string code;
    Failure(std::string c, const std::string& message) : std::runtime_error(message), code(std::move(c)) {}
};
std::int64_t Decimal(const Json& value) {
    if (!value.is_string()) throw Failure("INVALID_REQUEST", "Monotonic deadline must be a decimal string");
    const auto text = value.get<std::string>();
    if (text.empty() || text.size() > 19 || !std::all_of(text.begin(), text.end(), [](char c){ return c >= '0' && c <= '9'; }))
        throw Failure("INVALID_REQUEST", "Invalid monotonic deadline");
    std::size_t used = 0;
    const auto parsed = std::stoll(text, &used);
    if (used != text.size()) throw Failure("INVALID_REQUEST", "Invalid monotonic deadline");
    return parsed;
}
bool Identifier(const std::string& value) {
    return !value.empty() && value.size() <= 64 && std::all_of(value.begin(), value.end(), [](unsigned char c){ return c >= 32 && c <= 126; });
}
Json Result(const std::string& id, const std::string& error, const std::string& detail = {}) {
    return {{"api_major",1},{"request_id",id},{"error",error},{"detail",detail},
            {"responses",Json::array()},{"partial_data",Json::array()}};
}
std::map<std::uint16_t,std::size_t> LocalDidLengths(const Json& metadata) {
    std::map<std::uint16_t,std::size_t> lengths{{0xf190,17},{0xf189,8},{0x0100,2},{0x0101,4}};
    if (!metadata.is_object() || metadata.size() > 8)
        throw Failure("INVALID_RESPONSE","Invalid local DID catalog metadata");
    for (const auto& item : metadata.items()) {
        const auto key = rpc::ParseHex(item.key());
        if (key.size() != 2 || !item.value().is_number_integer())
            throw Failure("INVALID_RESPONSE","Invalid local DID length entry");
        const auto did = static_cast<std::uint16_t>((key[0] << 8) | key[1]);
        const auto size = item.value().get<std::int64_t>();
        const auto known = lengths.find(did);
        if (known != lengths.end()) {
            if (size != static_cast<std::int64_t>(known->second))
                throw Failure("INVALID_RESPONSE","Local static DID length differs from configured catalog");
        } else {
            if (did < 0xf300 || did > 0xf303 || size < 1 || size > 32)
                throw Failure("INVALID_RESPONSE","Local dynamic DID metadata outside selected profile");
            lengths.emplace(did,static_cast<std::size_t>(size));
        }
    }
    return lengths;
}
std::string Source(unsigned bus, unsigned responder) {
    if (bus == 1 && responder == 1) return "ECU_A";
    if (bus == 1 && responder == 2) return "ECU_B";
    if (bus == 2 && responder == 257) return "ECU_C";
    return "UNKNOWN";
}
struct Plan {
    bool local = false;
    bool functional = false;
    bool extended = false;
    int receive_ms = 1000;
    bool first_positive = false;
    ipc::Bytes uds;
    Json branches = Json::array();
    Json sources = Json::array();
};
Plan Resolve(const Json& request) {
    if (!request.is_object() || !request.contains("api_major") || !request.at("api_major").is_number_integer() || request.at("api_major") != 1 ||
        request.value("operation",std::string{}) != "Execute")
        throw Failure("INVALID_REQUEST", "Unsupported tester API envelope");
    const auto id = request.at("request_id").get<std::string>();
    const auto target = request.at("target").get<std::string>();
    const auto addressing = request.at("addressing").get<std::string>();
    if (!Identifier(id) || !Identifier(target) || (addressing != "PHYSICAL" && addressing != "FUNCTIONAL"))
        throw Failure("INVALID_REQUEST", "Missing or invalid tester identity/target/addressing");
    const auto hex = request.at("uds_hex").get<std::string>();
    if (hex.empty() || hex.size() > 8190) throw Failure("INVALID_REQUEST", "UDS request length outside profile");
    Plan plan;
    plan.uds = rpc::ParseHex(hex);
    plan.functional = addressing == "FUNCTIONAL";
    auto branch = [&](unsigned bus, unsigned target_id, unsigned group_id) {
        Json value{{"bus_id",bus},{"network_id",bus == 1 ? "PN_CAN_1" : "PN_CAN_2"}};
        if (plan.functional) value["group_id"] = group_id;
        else value["target_id"] = target_id;
        plan.branches.push_back(value);
    };
    auto source = [&](unsigned bus, unsigned id) { plan.sources.push_back({{"bus_id",bus},{"responder_id",id}}); };
    if (target == "CURRENT_TCU") plan.local = true;
    else if (target == "ECU_A" && !plan.functional) { branch(1,1,0); source(1,1); }
    else if (target == "ECU_B" && !plan.functional) { branch(1,2,0); source(1,2); }
    else if (target == "ECU_C" && !plan.functional) { branch(2,257,0); source(2,257); }
    else if (target == "GROUP_CAN_1" && plan.functional) { branch(1,0,1); source(1,1); source(1,2); }
    else if (target == "GROUP_ALL" && plan.functional) { branch(1,0,1); branch(2,0,1); source(1,1); source(1,2); source(2,257); }
    else throw Failure("UNKNOWN_TARGET", "Target/addressing combination has no selected configuration");
    const auto sid = plan.uds[0];
    switch (sid) {
    case 0x22: {
        if (plan.uds.size() < 3 || plan.uds.size() % 2 == 0) throw Failure("INVALID_REQUEST", "RDBI requires complete two-byte DIDs");
        if (plan.local) {
            if (plan.uds.size() > 9) throw Failure("INVALID_REQUEST","Local RDBI supports at most four DID occurrences");
            break;
        }
        if (plan.uds.size() != 3) throw Failure("UNSUPPORTED_OPERATION", "External operation policy supports one DID per request");
        const auto did = static_cast<unsigned>((plan.uds[1] << 8) | plan.uds[2]);
        if (plan.functional && did != 0xf190) throw Failure("UNSUPPORTED_OPERATION", "No functional policy for selected DID");
        plan.first_positive = plan.functional;
        plan.extended = did == 0xf1a0 || did == 0xf1a1 || did == 0xf1a2 || did == 0xf200;
        if (did == 0xf1a0 || did == 0xf1a2 || did == 0xf200) plan.receive_ms = 5000;
        break;
    }
    case 0x19:
        if (plan.uds.size() < 2) throw Failure("INVALID_REQUEST", "ReadDTCInformation subfunction missing");
        if ((plan.uds[1] & (plan.local ? 0x7f : 0xff)) < 1 || (plan.uds[1] & (plan.local ? 0x7f : 0xff)) > 3)
            throw Failure("UNSUPPORTED_OPERATION", "No selected DTC subfunction policy");
        if (plan.uds.size() != ((plan.uds[1] & 0x7f) == 3 ? 2U : 3U)) throw Failure("INVALID_REQUEST", "Invalid DTC request length");
        break;
    case 0x10:
        if (plan.functional || plan.uds.size() != 2 || (plan.uds[1] != 1 && plan.uds[1] != 3))
            throw Failure("UNSUPPORTED_OPERATION", "Only physical default/extended session requests are selected");
        break;
    case 0x11:
        if (plan.functional || plan.uds.size() != 2 || plan.uds[1] != 1)
            throw Failure("UNSUPPORTED_OPERATION", "Only physical ECUReset response simulation is selected");
        break;
    case 0x3e:
        if (plan.functional || plan.uds.size() != 2 || plan.uds[1] != 0)
            throw Failure("UNSUPPORTED_OPERATION", "Only physical unsuppressed TesterPresent request is selected");
        break;
    case 0x2c:
        if ((!plan.local && plan.functional) || plan.uds.size() < 2 ||
            (plan.uds[1] & (plan.local ? 0x7f : 0xff)) < 1 || (plan.uds[1] & (plan.local ? 0x7f : 0xff)) > 3)
            throw Failure("UNSUPPORTED_OPERATION", "Dynamic DID operation profile is unsupported");
        break;
    default:
        throw Failure("UNSUPPORTED_OPERATION", "SID has no selected V1 operation policy");
    }
    return plan;
}
} // namespace

struct ADAV1Mgr::Impl {
    explicit Impl(rpc::Runtime& r) : runtime(r) {}
    rpc::Runtime& runtime;
    std::mutex mutex;
    std::condition_variable changed;
    std::deque<std::uint64_t> queue;
    std::set<std::string> request_keys;
    std::string active_remote_request; // mutex: cancellation before first RPC reply
    std::uint64_t next_ticket = 0;
    bool active = false;
    std::atomic<bool> stopping{false};
    std::atomic<std::uint64_t> dispatched{0};
    struct Resources {
        std::string boot;
        int revision = 1;
        std::vector<Json> grants;
        std::string context;
        std::string context_request;
        std::string cleanup_error;
        bool guard_due = false;
    };
    void CheckTime(std::int64_t deadline) const {
        if (stopping) throw Failure("CANCELLED", "ADA is stopping");
        if (rpc::NowNs() >= deadline) throw Failure("RESPONSE_TIMEOUT", "Request deadline reached; no retransmission");
    }
    void Wait(std::int64_t deadline, int milliseconds) {
        const auto end = std::min(deadline, rpc::NowNs() + static_cast<std::int64_t>(milliseconds) * nsPerMs);
        std::unique_lock<std::mutex> lock(mutex);
        changed.wait_until(lock,std::chrono::steady_clock::time_point(std::chrono::nanoseconds(end)),[&]{return stopping.load();});
        lock.unlock();
        CheckTime(deadline);
    }
    Json Mcu(const std::string& operation, const Json& arguments, Resources& resources,
             std::int64_t outer, int ceiling_ms) {
        if (operation == "ReleaseNetwork") {
            if (rpc::NowNs() >= outer) throw Failure("RESPONSE_TIMEOUT", "Network cleanup deadline reached");
        } else CheckTime(outer);
        const auto allowance = operation == "SendMaintenance" ? ceiling_ms : ceiling_ms + 20;
        const auto deadline = std::min(outer,rpc::NowNs()+static_cast<std::int64_t>(allowance)*nsPerMs);
        Json request{{"api_major",1},{"rpc_id",rpc::Uuid()},{"caller_instance_id",runtime.InstanceId()},
                     {"call_deadline_mono_ns",std::to_string(deadline)},{"operation",operation},{"arguments",arguments}};
        if (operation != "GetCapabilities") request["expected_mcu_boot_id"] = resources.boot;
        const auto remaining = std::max<std::int64_t>(1,(deadline-rpc::NowNs())/nsPerMs);
        const auto reply = runtime.Call("tcu.mcu",mcuService,request,std::chrono::milliseconds(remaining));
        if (!reply.is_object() || reply.value("rpc_id",std::string{}) != request.at("rpc_id") ||
            !reply.contains("code") || !reply.at("code").is_number_integer() || !reply.contains("error"))
            throw Failure("REMOTE_ERROR", "Invalid MCU reply envelope");
        if (operation != "GetCapabilities" && reply.value("mcu_boot_id",std::string{}) != resources.boot)
            throw Failure("INTERRUPTED", "MCU boot generation changed");
        return reply;
    }
    Json Remote(const Json& request, std::int64_t deadline) {
        const auto operation=request.value("operation",std::string{});
        if(operation=="Close" || operation=="Cancel") {
            if(rpc::NowNs()>=deadline)throw Failure("RESPONSE_TIMEOUT","Backend cleanup deadline reached");
        } else CheckTime(deadline);
        const auto remaining = std::max<std::int64_t>(1,(deadline-rpc::NowNs())/nsPerMs);
        return runtime.Call("tcu.remotediag",remoteService,request,std::chrono::milliseconds(std::min<std::int64_t>(remaining,15000)));
    }
    void CloseContext(Resources& resources, std::int64_t deadline, bool cancel) {
        if (resources.context.empty()) return;
        for (const auto* operation : {cancel ? "Cancel" : "Close", "Close"}) {
            if (rpc::NowNs() >= deadline) { resources.cleanup_error = "Backend cleanup deadline exceeded"; break; }
            Json request{{"api_major",1},{"operation",operation},{"request_id",resources.context_request},
                         {"context_id",resources.context},{"caller_deadline_mono_ns",std::to_string(std::min(deadline,rpc::NowNs()+120*nsPerMs))}};
            try {
                auto result = Remote(request,std::min(deadline,rpc::NowNs()+120*nsPerMs));
                if (result.value("error",std::string{}) != "OK" && result.value("error",std::string{}) != "UNKNOWN_CONTEXT")
                    resources.cleanup_error = result.value("error",std::string("Backend cleanup failed"));
            } catch (const std::exception&) { resources.cleanup_error = "Backend cleanup outcome uncertain"; }
            if (!cancel) break;
        }
        resources.context.clear();
        resources.guard_due = true;
    }
    void Cleanup(Resources& resources, std::int64_t outer, bool cancel) {
        CloseContext(resources,outer,cancel);
        if (resources.guard_due && !stopping && rpc::NowNs()+250*nsPerMs < outer) {
            try { Wait(outer,250); } catch (...) {}
            resources.guard_due = false;
        }
        for (auto it=resources.grants.rbegin();it!=resources.grants.rend();++it) {
            try {
                Json args=Json::object();
                if(it->contains("lease_token"))args["lease_token"]=it->at("lease_token");
                else {args["network_id"]=it->at("network_id");args["acquire_id"]=it->at("acquire_id");}
                for(const auto* field:{"server_generation","profile_generation","network_epoch"})
                    if(it->contains(field))args[field]=it->at(field);
                auto result=Mcu("ReleaseNetwork",args,resources,outer,100);
                if(result.value("code",-1)!=0)resources.cleanup_error=result.value("error",std::string("Release failed"));
            } catch(const std::exception&) {resources.cleanup_error="Network release outcome uncertain";}
        }
        resources.grants.clear();
    }
    void Acquire(Plan& plan, Resources& resources, std::int64_t deadline) {
        auto capabilities=Mcu("GetCapabilities",Json::object(),resources,deadline,100);
        if(capabilities.value("code",-1)!=0)throw Failure("NETWORK_PREPARATION_FAILED",capabilities.value("error",std::string("MCU unavailable")));
        resources.boot=capabilities.at("mcu_boot_id").get<std::string>();
        resources.revision=capabilities.at("result").value("profile_revision",1);
        if(resources.revision!=1)throw Failure("CONFIGURATION_ERROR","Unsupported MCU profile revision");
        for(auto& branch:plan.branches) {
            const auto acquire=rpc::Uuid();
            Json args{{"network_id",branch.at("network_id")},{"acquire_id",acquire},{"attempt_no",1},
                      {"expected_profile_revision",resources.revision},{"requested_lease_ms",120000}};
            bool acquired=false;
            for(int attempt=1;attempt<=3;++attempt) {
                CheckTime(deadline);
                args["attempt_no"]=attempt;
                Json reply;
                try {reply=Mcu("AcquireNetwork",args,resources,deadline,2000);}
                catch(...) {
                    // A lost reply can conceal a committed lease. Revoke by the
                    // stable acquisition ID instead of retrying with a new ID.
                    resources.grants.push_back({{"network_id",branch.at("network_id")},{"acquire_id",acquire}});
                    throw;
                }
                if(reply.value("code",-1)==0) {
                    auto grant=reply.at("result");
                    if(!grant.contains("lease_token") || grant.value("state",std::string("READY"))!="READY")
                        throw Failure("NETWORK_PREPARATION_FAILED","MCU acquisition did not return a committed READY grant");
                    grant["network_id"]=branch.at("network_id");
                    grant["acquire_id"]=acquire;
                    resources.grants.push_back(grant);
                    branch["lease_token"]=grant.at("lease_token");
                    acquired=true;
                    break;
                }
                if(reply.value("error",std::string{})!="NETWORK_START_FAILED" || attempt==3) {
                    if(reply.value("error",std::string{})!="NETWORK_START_FAILED")
                        resources.grants.push_back({{"network_id",branch.at("network_id")},{"acquire_id",acquire}});
                    throw Failure("NETWORK_PREPARATION_FAILED",reply.value("error",std::string("Network preparation failed")));
                }
                Wait(deadline,attempt==1?200:400);
            }
            if(!acquired)throw Failure("NETWORK_PREPARATION_FAILED","Network could not become READY");
        }
    }
    Json Collect(const Plan& plan, Resources& resources, const ipc::Bytes& uds,
                 const std::string& remote_request, std::int64_t outer, int window_ms,
                 bool preparation=false) {
        const auto work_end=outer-cleanupReserve;
        CheckTime(work_end);
        struct ActiveRemote {
            Impl& self;
            explicit ActiveRemote(Impl& value, const std::string& request) : self(value) {
                std::lock_guard<std::mutex> lock(self.mutex);self.active_remote_request=request;
            }
            ~ActiveRemote(){std::lock_guard<std::mutex> lock(self.mutex);self.active_remote_request.clear();}
        } activeRemote(*this,remote_request);
        Json output=Result(remote_request,"RESPONSE_TIMEOUT","No complete ECU response in configured window");
        Json request{{"api_major",1},{"operation","Execute"},{"request_id",remote_request},
                     {"route",plan.local?"LOCAL":"EXTERNAL"},{"addressing",plan.functional?"FUNCTIONAL":"PHYSICAL"},
                     {"uds_hex",rpc::UpperHex(uds)},{"caller_deadline_mono_ns",std::to_string(work_end)},
                     {"receive_deadline_mono_ns",std::to_string(work_end)},{"receive_window_ms",window_ms},
                     {"timer_start",plan.local?"LOCAL_DISPATCH":"CONFIRMED_TX"},{"tx_budget_ms",1000},
                     {"lifetime_ms",static_cast<int>(std::min<std::int64_t>(15000,std::max<std::int64_t>(1,(work_end-rpc::NowNs())/nsPerMs)))},
                     {"max_result_bytes",maxResultBytes},{"max_pdus",maxPdus}};
        if(!plan.local) {
            request["expected_mcu_boot_id"]=resources.boot;
            request["expected_profile_revision"]=resources.revision;
            request["branches"]=plan.branches;
            request["allowed_sources"]=plan.sources;
        }
        std::set<std::pair<unsigned,unsigned>> completed;
        std::size_t byte_count=0;
        bool negative=false;
        auto receive_end=std::min(work_end,rpc::NowNs()+static_cast<std::int64_t>(window_ms)*nsPerMs);
        bool first=true;
        for(;;) {
            if(stopping || rpc::NowNs()>=work_end) {
                output["error"]=stopping?"CANCELLED":"RESPONSE_TIMEOUT";
                output["detail"]="Execution stopped or absolute request deadline reached";
                return output;
            }
            Json reply;
            try {reply=Remote(request,work_end);}
            catch(const ipc::rpc::Error& error) {
                output["error"]=error.code()==ipc::rpc::ErrorCode::Timeout?"RESPONSE_TIMEOUT":"BACKEND_UNAVAILABLE";
                output["detail"]="Dependent RPC failed; diagnostic request was not replayed";
                return output;
            } catch(const std::exception&) {
                output["error"]="INVALID_RESPONSE";output["detail"]="Invalid RemoteDiag API reply";
                return output;
            }
            if(!reply.is_object() || reply.value("request_id",std::string{})!=remote_request) {
                output["error"]="INVALID_RESPONSE";output["detail"]="RemoteDiag result identity mismatch";
                return output;
            }
            IPC_LOG_DEBUG("Diagnostic receive result error=" << reply.value("error",std::string{})
                          << " terminal=" << reply.value("terminal",false)
                          << " remaining_ms=" << (receive_end-rpc::NowNs())/nsPerMs
                          << " detail=" << reply.value("detail",std::string{}));
            if(reply.contains("context_id") && reply.at("context_id").is_string()) {
                resources.context=reply.at("context_id").get<std::string>();
                resources.context_request=remote_request;
            }
            if(stopping) {
                output["error"]="CANCELLED";output["detail"]="ADA stop interrupted diagnostic receive";
                return output;
            }
            if(first && reply.contains("receive_deadline_mono_ns"))
                receive_end=std::min(work_end,Decimal(reply.at("receive_deadline_mono_ns")));
            first=false;
            bool pending=false;
            bool physical_final=false;
            if (plan.local && reply.value("error",std::string{}) == "OK" && reply.value("suppressed",false)) {
                const bool maySuppress = plan.functional ||
                    ((uds[0]==0x19 || uds[0]==0x2c) && uds.size()>=2 && (uds[1]&0x80));
                if (!maySuppress || !reply.value("responses",Json::array()).empty()) {
                    output["error"]="INVALID_RESPONSE";output["detail"]="Suppressed local result contains response PDU";
                } else {
                    output["error"]="OK";output["detail"]="Local operation completed with UDS response suppressed";
                    output["suppressed"]=true;
                }
                return output;
            }
            const auto lengths = plan.local ? LocalDidLengths(reply.value("did_lengths",Json::object())) :
                std::map<std::uint16_t,std::size_t>{{0xf190,17},{0xf1a0,4092},{0xf1a1,17},{0xf1a2,4092},{0xf200,4092}};
            for(const auto& raw:reply.value("responses",Json::array())) {
                if(!raw.is_object() || !raw.contains("uds_hex") || !raw.at("uds_hex").is_string() || raw.at("uds_hex").get_ref<const std::string&>().size()>8190) {
                    output["error"]="INVALID_RESPONSE";output["detail"]="Missing or oversized raw ECU response";return output;
                }
                const auto bus=raw.value("bus_id",0U), source=raw.value("responder_id",0U);
                const auto name=Source(bus,source);
                const bool selected=plan.local ? (bus==0 && source==0) : std::any_of(plan.sources.begin(),plan.sources.end(),[&](const Json& item){return item.at("bus_id")==bus && item.at("responder_id")==source;});
                ipc::Bytes bytes;
                try { bytes=rpc::ParseHex(raw.at("uds_hex").get<std::string>()); }
                catch(const std::exception&) { output["error"]="INVALID_RESPONSE";output["detail"]="Invalid raw ECU response bytes";return output; }
                if(output["responses"].size()>=maxPdus || byte_count+bytes.size()>maxResultBytes) {
                    output["error"]="RESOURCE_EXHAUSTED";output["detail"]="Final response collection exceeds configured capacity";return output;
                }
                byte_count+=bytes.size();
                auto validation=tcu::ada::v1::ValidateResponse(uds,bytes,lengths);
                if(!selected || (!plan.local && name=="UNKNOWN"))validation={tcu::ada::v1::ResponseKind::Invalid,"Response ECU/source is outside the resolved plan"};
                std::string kind="INVALID";
                switch(validation.kind) {
                case tcu::ada::v1::ResponseKind::Positive:kind="POSITIVE";break;
                case tcu::ada::v1::ResponseKind::Negative:kind="NEGATIVE";break;
                case tcu::ada::v1::ResponseKind::Pending:kind="PENDING";break;
                case tcu::ada::v1::ResponseKind::Invalid:break;
                }
                Json entry{{"source_ecu",plan.local?"CURRENT_TCU":name},{"bus_id",bus},{"responder_id",source},
                           {"uds_hex",rpc::UpperHex(bytes)},{"response_kind",kind},{"validation_error",validation.error.empty()?Json(nullptr):Json(validation.error)}};
                output["responses"].push_back(entry);
                if(validation.kind==tcu::ada::v1::ResponseKind::Invalid) {
                    output["error"]="INVALID_RESPONSE";output["detail"]=validation.error;
                    return output;
                }
                if(validation.kind==tcu::ada::v1::ResponseKind::Pending) {
                    pending=true;
                    receive_end=std::min(work_end,rpc::NowNs()+2000*nsPerMs);
                    continue;
                }
                completed.emplace(bus,source);
                negative=negative || validation.kind==tcu::ada::v1::ResponseKind::Negative;
                if(!plan.functional || plan.local)physical_final=true;
                if(plan.functional && plan.first_positive && validation.kind==tcu::ada::v1::ResponseKind::Positive) {
                    output["error"]="OK";output["detail"]="First valid positive functional response";
                    return output;
                }
            }
            for(const auto& partial:reply.value("partial_data",Json::array())) {
                const auto count=partial.value("received_length",0U);
                if(byte_count+count>maxResultBytes) {output["error"]="RESOURCE_EXHAUSTED";output["detail"]="Partial response collection exceeds capacity";return output;}
                byte_count+=count;
                output["partial_data"].push_back(partial);
            }
            const auto remote_error=reply.value("error",std::string("REMOTE_ERROR"));
            if(remote_error!="OK" && remote_error!="RESPONSE_TIMEOUT" && remote_error!="NO_DATA") {
                output["error"]=remote_error=="BACKEND_UNAVAILABLE"?"BACKEND_UNAVAILABLE":
                    remote_error=="INTEGRITY_ERROR"?"INVALID_RESPONSE":
                    remote_error=="RESOURCE_EXHAUSTED"?"RESOURCE_EXHAUSTED":"REMOTE_ERROR";
                output["detail"]=reply.value("detail",remote_error);
                return output;
            }
            if(physical_final) {
                output["error"]=negative?"ECU_NEGATIVE_RESPONSE":"OK";
                output["detail"]=negative?"ECU returned a final negative response":"Validated complete ECU response";
                return output;
            }
            const bool terminal=reply.value("terminal",false);
            if(terminal || rpc::NowNs()>=receive_end || resources.context.empty() || !output["partial_data"].empty()) {
                if(plan.functional) {
                    if(completed.size()<plan.sources.size()) output["error"]="PARTIAL_RESPONSE";
                    else if(negative)output["error"]="ECU_NEGATIVE_RESPONSE";
                    else if(completed.empty())output["error"]="RESPONSE_TIMEOUT";
                    else output["error"]="OK";
                } else output["error"]="RESPONSE_TIMEOUT";
                output["detail"]="Configured receive window ended";
                return output;
            }
            (void)pending;
            request={{"api_major",1},{"operation","ContinueReceive"},{"request_id",remote_request},
                     {"context_id",resources.context},{"caller_deadline_mono_ns",std::to_string(work_end)},
                     {"receive_deadline_mono_ns",std::to_string(receive_end)}};
            if(preparation && plan.functional)throw Failure("SESSION_PREPARATION_FAILED","No functional session preparation policy");
        }
    }
    Json Work(const Json& request, const Plan& plan_in, std::int64_t outer) {
        const auto original=request.at("request_id").get<std::string>();
        Json result=Result(original,"REMOTE_ERROR");
        Resources resources;
        Plan plan=plan_in;
        const auto work_end=outer-cleanupReserve;
        std::thread maintenance;
        std::mutex maintenance_mutex;
        std::condition_variable maintenance_changed;
        bool maintenance_stop=false;
        auto stop_maintenance=[&] {
            {std::lock_guard<std::mutex> lock(maintenance_mutex);maintenance_stop=true;}
            maintenance_changed.notify_all();
            if(maintenance.joinable())maintenance.join();
        };
        try {
            CheckTime(work_end);
            if(!plan.local)Acquire(plan,resources,work_end);
            if(plan.extended && !plan.local) {
                auto prep=Collect(plan,resources,{0x10,0x03},rpc::Uuid(),outer,1000,true);
                const auto prep_error=prep.value("error",std::string{});
                CloseContext(resources,work_end,prep_error!="OK");
                if(prep_error!="OK") {
                    result=prep;result["request_id"]=original;result["error"]="SESSION_PREPARATION_FAILED";
                    result["detail"]="Extended-session preparation failed; main request was not dispatched";
                    throw Failure("SESSION_PREPARATION_FAILED","Extended session failed");
                }
                Wait(work_end,250);
                resources.guard_due=false;
                maintenance=std::thread([&,outer] {
                    std::unique_lock<std::mutex> lock(maintenance_mutex);
                    while(!maintenance_changed.wait_for(lock,std::chrono::seconds(2),[&]{return maintenance_stop;})) {
                        lock.unlock();
                        for(const auto& branch:plan.branches) {
                            try {
                                Json args=branch;args.erase("target_id");args["group_id"]=1;args["uds_hex"]="3E80";
                                (void)Mcu("SendMaintenance",args,resources,std::min(outer-cleanupReserve,rpc::NowNs()+120*nsPerMs),100);
                            }catch(const std::exception&) { /* main deadlines remain authoritative */ }
                        }
                        lock.lock();
                    }
                });
            }
            ++dispatched;
            result=Collect(plan,resources,plan.uds,original,outer,plan.receive_ms);
        } catch(const Failure& error) {
            if(result.value("error",std::string{})!="SESSION_PREPARATION_FAILED") {result["error"]=error.code;result["detail"]=error.what();}
        } catch(const ipc::rpc::Error& error) {
            result["error"]=error.code()==ipc::rpc::ErrorCode::Timeout?"RESPONSE_TIMEOUT":"BACKEND_UNAVAILABLE";
            result["detail"]="Dependent RPC failed; diagnostic request was not replayed";
        } catch(const std::exception&) {
            result["error"]="REMOTE_ERROR";result["detail"]="Invalid dependent service result";
        }
        stop_maintenance();
        Cleanup(resources,outer,result.value("error",std::string{})!="OK");
        result["request_id"]=original;
        if(!resources.cleanup_error.empty()) {
            result["cleanup_error"]=resources.cleanup_error;
            if(result.value("error",std::string{})=="OK")result["error"]="CLEANUP_FAILED";
        }
        return result;
    }
};

ADAV1Mgr::ADAV1Mgr(rpc::Runtime& runtime) : impl_(std::make_unique<Impl>(runtime)) {}
ADAV1Mgr::~ADAV1Mgr(){Stop();}
void ADAV1Mgr::Stop(){
    if(impl_->stopping.exchange(true))return;
    const auto stopEnd=std::chrono::steady_clock::now()+std::chrono::seconds(5);
    impl_->changed.notify_all();
    std::string request;
    {std::lock_guard<std::mutex> lock(impl_->mutex);request=impl_->active_remote_request;}
    if(!request.empty()) {
        try {
            Json cancel{{"api_major",1},{"operation","Cancel"},{"request_id",request},
                        {"caller_deadline_mono_ns",std::to_string(rpc::NowNs()+120*nsPerMs)}};
            (void)impl_->runtime.Call("tcu.remotediag",remoteService,cancel,std::chrono::milliseconds(120));
        }catch(const std::exception&) { /* endpoint drain is the final fallback */ }
    }
    std::unique_lock<std::mutex> lock(impl_->mutex);
    impl_->changed.wait_until(lock,stopEnd,[&]{return !impl_->active;});
}
Json ADAV1Mgr::Invoke(const Json& request) {
    const auto peer=rpc::CurrentCaller();
    const auto id=request.is_object() && request.contains("request_id") && request.at("request_id").is_string()?request.at("request_id").get<std::string>():std::string{};
    if(request.is_object() && request.value("operation",std::string{})=="GetStats") {
        if(peer.role!="TEST_ADMIN")return Result(id,"ACCESS_DENIED","Administrative operation");
        std::lock_guard<std::mutex> lock(impl_->mutex);
        return {{"error","OK"},{"active",impl_->active},{"queued",impl_->queue.size()},{"dispatch_count",impl_->dispatched.load()}};
    }
    if(peer.role!="TESTER")return Result(id,"ACCESS_DENIED","Only authenticated tester callers may execute diagnostics");
    try {
        auto plan=Resolve(request);
        const auto outer=Decimal(request.at("call_deadline_mono_ns"));
        const auto now=rpc::NowNs();
        if(outer<=now)return Result(id,"RESPONSE_TIMEOUT","Tester deadline already expired; no dispatch");
        if(outer-now>15000*nsPerMs)return Result(id,"INVALID_REQUEST","V1 request lifetime is limited to15seconds");
        const auto work_end=outer-cleanupReserve;
        if(work_end<=now)return Result(id,"RESPONSE_TIMEOUT","Insufficient budget for execution and cleanup");
        std::unique_lock<std::mutex> lock(impl_->mutex);
        if(impl_->stopping)return Result(id,"CANCELLED","ADA is stopping");
        const auto key=peer.instance+":"+id;
        if(impl_->request_keys.count(key))return Result(id,"REQUEST_ID_CONFLICT","Request identity already queued or active");
        if(impl_->active && impl_->queue.size()>=8)return Result(id,"QUEUE_FULL","ADA waiting queue is full");
        const auto ticket=++impl_->next_ticket;
        impl_->queue.push_back(ticket);impl_->request_keys.insert(key);
        const auto ready=[&]{return impl_->stopping || (!impl_->active && !impl_->queue.empty() && impl_->queue.front()==ticket);};
        const auto timed=impl_->changed.wait_until(lock,std::chrono::steady_clock::time_point(std::chrono::nanoseconds(work_end)),ready);
        if(!timed || impl_->stopping) {
            auto found=std::find(impl_->queue.begin(),impl_->queue.end(),ticket);
            if(found!=impl_->queue.end())impl_->queue.erase(found);
            impl_->request_keys.erase(key);impl_->changed.notify_all();
            return Result(id,impl_->stopping?"CANCELLED":"QUEUE_TIMEOUT","No dispatch while queued");
        }
        impl_->queue.pop_front();impl_->active=true;
        lock.unlock();
        Json result;
        try {result=impl_->Work(request,plan,outer);}
        catch(...) {result=Result(id,"REMOTE_ERROR","Unhandled diagnostic execution failure");}
        lock.lock();impl_->active=false;impl_->request_keys.erase(key);lock.unlock();impl_->changed.notify_all();
        return result;
    }catch(const Failure& error){return Result(id,error.code,error.what());}
    catch(const std::exception&){return Result(id,"INVALID_REQUEST","Missing or malformed tester request fields");}
}
} // namespace tcu::ada::service

#ifdef TCU_ADA_V1_MAIN
int main(int argc,char** argv){return tcu::v1::RunService<tcu::ada::v1api::ADAApi,tcu::ada::service::ADAV1Mgr>(argc,argv);}
#endif
