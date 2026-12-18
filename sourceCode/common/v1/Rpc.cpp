#include "v1/Rpc.hpp"
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>
#include <algorithm>
#include <cstdlib>
#include <cctype>
#include <limits>
#include <map>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <utility>

namespace tcu::v1 {
namespace {
constexpr std::size_t maxMessage = 65536;
struct Credential { std::string actor, role, instance; ipc::Bytes key; };
thread_local std::optional<Peer> current;
Json ReadRegistry() {
    const char* env = std::getenv("TCU_V1_AUTH_JSON");
    if (!env) throw std::invalid_argument("TCU_V1_AUTH_JSON required; no default credentials");
    auto registry = Json::parse(env);
    if (!registry.is_object() || registry.empty() || registry.size() > 32)
        throw std::invalid_argument("invalid trusted actor registry");
    return registry;
}
Credential Lookup(const Json& registry, const std::string& actor) {
    if (actor.empty() || actor.size() > 64 || !registry.contains(actor))
        throw std::invalid_argument("unknown actor");
    const auto& entry = registry.at(actor);
    Credential result{actor, entry.at("role").get<std::string>(),
                      entry.at("instance").get<std::string>(),
                      ParseHex([&]{ auto key=entry.at("key").get<std::string>(); std::transform(key.begin(),key.end(),key.begin(),[](unsigned char c){return static_cast<char>(std::toupper(c));}); return key; }())};
    if (result.key.size() != 32 || result.instance.empty() || result.instance.size() > 64 ||
        result.role.empty() || result.role.size() > 64)
        throw std::invalid_argument("invalid actor configuration");
    return result;
}
std::string Mac(const Credential& credential, const std::string& content) {
    unsigned char output[EVP_MAX_MD_SIZE];
    unsigned size = 0;
    if (!HMAC(EVP_sha256(), credential.key.data(), static_cast<int>(credential.key.size()),
              reinterpret_cast<const unsigned char*>(content.data()), content.size(), output, &size))
        throw std::runtime_error("HMAC computation failed");
    return UpperHex(ipc::Bytes(output, output + size));
}
bool EqualMac(const std::string& a, const std::string& b) {
    if (a.size() != 64 || b.size() != 64) return false;
    return CRYPTO_memcmp(a.data(), b.data(), 64) == 0;
}
ipc::Bytes Encode(const Json& value) {
    const auto text = value.dump();
    if (text.size() > maxMessage) throw std::invalid_argument("encoded IPC message exceeds64KiB");
    return ipc::Bytes(text.begin(), text.end());
}
Json Decode(const ipc::Bytes& bytes) {
    if (bytes.empty() || bytes.size() > maxMessage) throw std::invalid_argument("invalid IPC message size");
    return Json::parse(bytes.begin(), bytes.end());
}
std::uint64_t Decimal(const Json& value) {
    if (!value.is_string()) throw std::invalid_argument("decimal string required");
    const auto text = value.get<std::string>();
    if (text.empty() || text.size() > 20 || !std::all_of(text.begin(), text.end(), [](char c){ return c >= '0' && c <= '9'; }))
        throw std::invalid_argument("invalid decimal string");
    std::size_t used = 0;
    const auto result = std::stoull(text, &used);
    if (used != text.size()) throw std::invalid_argument("invalid decimal string");
    return result;
}
} // namespace
std::int64_t NowNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
std::string UpperHex(const ipc::Bytes& bytes) {
    constexpr char digits[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (auto value : bytes) { out.push_back(digits[value >> 4]); out.push_back(digits[value & 15]); }
    return out;
}
ipc::Bytes ParseHex(const std::string& text) {
    if (text.size() % 2 || text.size() > 131072) throw std::invalid_argument("invalid hex size");
    auto nibble=[](char c)->unsigned {
        if(c >= '0' && c <= '9')return static_cast<unsigned>(c-'0');
        if(c >= 'A' && c <= 'F')return static_cast<unsigned>(c-'A'+10);
        throw std::invalid_argument("uppercase hex required");
    };
    ipc::Bytes out;
    out.reserve(text.size()/2);
    for (std::size_t i=0;i<text.size();i+=2) out.push_back(static_cast<std::uint8_t>((nibble(text[i])<<4)|nibble(text[i+1])));
    return out;
}
std::string Uuid() {
    ipc::Bytes data(16);
    if (RAND_bytes(data.data(), static_cast<int>(data.size())) != 1) throw std::runtime_error("random generation failed");
    data[6] = static_cast<std::uint8_t>((data[6]&15)|0x40);
    data[8] = static_cast<std::uint8_t>((data[8]&63)|0x80);
    auto text = UpperHex(data);
    std::transform(text.begin(),text.end(),text.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
    return text.substr(0,8)+"-"+text.substr(8,4)+"-"+text.substr(12,4)+"-"+text.substr(16,4)+"-"+text.substr(20);
}
Peer CurrentCaller() {
    if (!current) throw std::logic_error("no active authenticated invocation");
    return *current;
}
struct SecureStub::Impl {
    explicit Impl(std::shared_ptr<IJsonService> target) : service(std::move(target)), registry(ReadRegistry()) {}
    std::shared_ptr<IJsonService> service;
    Json registry;
    std::mutex mutex;
    std::map<std::string,std::uint64_t> seen;
};
SecureStub::SecureStub(std::shared_ptr<IJsonService> service) : impl_(std::make_unique<Impl>(std::move(service))) {}
SecureStub::~SecureStub() = default;
ipc::rpc::Reply SecureStub::invoke(ipc::OperationId operation, const ipc::Bytes& bytes, const ipc::rpc::Context& context) {
    if(operation != 1) return {ipc::Status::NotFound,{}};
    Json call;
    Credential credential;
    std::string requestMac;
    try {
        call=Decode(bytes);
        if(!call.is_object() || call.size()!=9 || call.at("version")!=1 || !call.at("args").is_object())
            throw std::invalid_argument("invalid authentication envelope");
        credential=Lookup(impl_->registry,call.at("actor").get<std::string>());
        if(Decimal(call.at("caller"))!=context.caller || Decimal(call.at("callee"))!=context.callee ||
           call.at("service")!=impl_->service->ServiceName()) throw std::invalid_argument("invalid binding identity");
        const auto now=static_cast<std::uint64_t>(NowNs());
        const auto expires=Decimal(call.at("expires"));
        const auto nonce=call.at("nonce").get<std::string>();
        if(expires<=now || expires-now>60000000000ULL || nonce.size()!=36) throw std::invalid_argument("expired nonce");
        requestMac=call.at("mac").get<std::string>();
        call.erase("mac");
        if(!EqualMac(requestMac,Mac(credential,"request\n"+call.dump()))) throw std::invalid_argument("invalid authentication proof");
        std::lock_guard<std::mutex> lock(impl_->mutex);
        for(auto it=impl_->seen.begin();it!=impl_->seen.end();) {
            if(it->second<=now)it=impl_->seen.erase(it);else ++it;
        }
        const auto replayKey=credential.actor+":"+nonce;
        if(impl_->seen.count(replayKey) || impl_->seen.size()>=4096) throw std::invalid_argument("replay or authentication capacity");
        impl_->seen.emplace(replayKey,expires);
    } catch(...) { return {ipc::Status::PermissionDenied,{}}; }
    const auto previous=current;
    current=Peer{credential.role,credential.instance,context.caller};
    Json result;
    try { result=impl_->service->Invoke(call.at("args")); }
    catch(...) { current=previous; throw; }
    current=previous;
    Json reply{{"nonce",call.at("nonce")},{"result",result}};
    reply["mac"]=Mac(credential,"response\n"+requestMac+"\n"+result.dump());
    return {ipc::Status::Ok,Encode(reply)};
}
struct Runtime::Impl {
    explicit Impl() : registry(ReadRegistry()) {
        const char* name=std::getenv("TCU_V1_ID");
        if(!name) throw std::invalid_argument("TCU_V1_ID required");
        self=Lookup(registry,name);
        std::size_t workers=16;
        if(const char* value=std::getenv("TCU_V1_WORKERS")) workers=std::stoul(value);
        if(workers<2 || workers>32)throw std::invalid_argument("worker budget must be2..32");
        process=std::make_unique<ipc::rpc::Process>(workers,false);
    }
    Json registry;
    Credential self;
    std::unique_ptr<ipc::rpc::Process> process;
};
Runtime::Runtime(unsigned short port) : impl_(std::make_unique<Impl>()),port_(port),
    binder_(std::make_unique<ipc::rpc::Binder>(*impl_->process)) {}
Runtime::~Runtime() { Stop(); }
Json Runtime::Call(const std::string& service,std::uint32_t id,const Json& args,std::chrono::milliseconds timeout) {
    if(timeout.count()<=0 || timeout.count()>60000)throw std::invalid_argument("RPC timeout outside supported bounds");
    const auto deadline=NowNs()+timeout.count()*1000000LL;
    auto remaining=[&] {
        const auto ns=deadline-NowNs();
        if(ns<=0) throw ipc::rpc::Error(ipc::rpc::ErrorCode::Timeout,"RPC deadline exhausted");
        return std::chrono::milliseconds(std::max<std::int64_t>(1,ns/1000000));
    };
    const auto address=impl_->process->resolve(service,remaining());
    if(address.service!=id)throw std::invalid_argument("resolved service API mismatch");
    Json call{{"version",1},{"actor",impl_->self.actor},{"caller",std::to_string(EndpointId())},
              {"callee",std::to_string(address.endpoint)},{"service",service},{"nonce",Uuid()},
              {"expires",std::to_string(deadline)},{"args",args}};
    const auto requestMac=Mac(impl_->self,"request\n"+call.dump());
    call["mac"]=requestMac;
    auto reply=Decode(impl_->process->remote(address).call(1,Encode(call),remaining()));
    if(!reply.is_object() || reply.size()!=3 || reply.at("nonce")!=call.at("nonce") ||
       !EqualMac(reply.at("mac").get<std::string>(),Mac(impl_->self,"response\n"+requestMac+"\n"+reply.at("result").dump())))
        throw std::invalid_argument("invalid authenticated reply");
    return reply.at("result");
}
void Runtime::RegisterClient(const std::string& name,std::uint32_t id) { impl_->process->start(port_,id,name); }
void Runtime::OnDisconnect(std::function<void(ipc::EndpointId)> callback) { impl_->process->onDisconnect(std::move(callback)); }
const std::string& Runtime::InstanceId() const { return impl_->self.instance; }
const std::string& Runtime::Role() const { return impl_->self.role; }
ipc::EndpointId Runtime::EndpointId() const { return impl_->process->identity(); }
void Runtime::WaitForSignal() { impl_->process->waitForSignal(); }
void Runtime::Stop() { if(impl_ && impl_->process)impl_->process->stop(); }
} // namespace tcu::v1
