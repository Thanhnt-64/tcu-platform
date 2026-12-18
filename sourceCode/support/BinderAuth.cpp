#include "BinderAuth.h"
#include "BinaryCodec.h"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <mutex>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <optional>
#include <set>
#include <sstream>

namespace tcu::security {
namespace {
using Proof = std::array<std::uint8_t, 32>;
struct Credential {
    std::string role, instance;
    ipc::Bytes key;
};
struct Configuration {
    std::map<std::string, Credential> peers;
    std::string actor;
};
thread_local std::optional<Peer> current;
Configuration Load() {
    const auto* registry = std::getenv("TCU_AUTH_CONFIG");
    const auto* actor = std::getenv("TCU_ID");
    if (!registry || !actor || std::string(registry).size() > 16384)
        throw AuthenticationError("trusted actor configuration required");
    Configuration result;
    result.actor = actor;
    std::istringstream lines(registry);
    std::string line;
    const auto identifier = [](const std::string& text) {
        return !text.empty() && text.size() <= 64 &&
            std::all_of(
                text.begin(), text.end(), [](unsigned char c) { return c >= 0x21 && c <= 0x7e; });
    };
    while (std::getline(lines, line)) {
        if (line.empty())
            continue;
        std::istringstream fields(line);
        std::string name, role, instance, key, extra;
        if (!(fields >> name >> role >> instance >> key) || (fields >> extra) ||
            !identifier(name) || !identifier(role) || !identifier(instance))
            throw AuthenticationError("invalid trusted actor configuration");
        std::transform(key.begin(), key.end(), key.begin(), [](char c) {
            return c >= 'a' && c <= 'f' ? static_cast<char>(c - 'a' + 'A') : c;
        });
        auto bytes = support::ParseHex(key);
        if (bytes.size() != 32 || result.peers.size() >= 32 ||
            !result.peers.emplace(name, Credential{role, instance, std::move(bytes)}).second)
            throw AuthenticationError("invalid trusted actor configuration");
    }
    if (result.peers.empty() || !result.peers.count(result.actor))
        throw AuthenticationError("self actor missing from trusted configuration");
    return result;
}
const Configuration& Config() {
    static const Configuration value = Load();
    return value;
}
const Credential& Find(const std::string& actor) {
    const auto& peers = Config().peers;
    const auto found = peers.find(actor);
    if (found == peers.end())
        throw AuthenticationError("unknown authenticated actor");
    return found->second;
}
Proof Mac(const Credential& credential, const ipc::Bytes& data) {
    Proof result{};
    unsigned length = 0;
    if (!HMAC(EVP_sha256(),
              credential.key.data(),
              static_cast<int>(credential.key.size()),
              data.data(),
              data.size(),
              result.data(),
              &length) ||
        length != result.size())
        throw AuthenticationError("authentication proof failed");
    return result;
}
void Verify(const Proof& actual, const ipc::Bytes& expected) {
    if (expected.size() != actual.size() ||
        CRYPTO_memcmp(actual.data(), expected.data(), actual.size()))
        throw AuthenticationError("invalid authentication proof");
}
ipc::Bytes AsBytes(const Proof& proof) {
    return {proof.begin(), proof.end()};
}
ipc::Bytes RequestBytes(const std::string& actor,
                        ipc::EndpointId caller,
                        ipc::EndpointId callee,
                        ipc::ServiceId service,
                        const std::string& name,
                        ipc::OperationId op,
                        support::Deadline expires,
                        const std::string& nonce,
                        const ipc::Bytes& body) {
    support::Writer out;
    out.U16(1);
    out.Text(actor);
    out.U64(caller);
    out.U64(callee);
    out.U32(service);
    out.Text(name);
    out.U32(op);
    out.I64(expires);
    out.Text(nonce, 36);
    out.Blob(body, 64000);
    return std::move(out.bytes);
}
ipc::Bytes ResponseBytes(const Proof& proof, const ipc::Bytes& body) {
    support::Writer out;
    out.Text("binder-response");
    out.Blob(AsBytes(proof), 32);
    out.Blob(body, 64000);
    return std::move(out.bytes);
}
} // namespace
CallingPeerScope::CallingPeerScope(const Peer& peer) {
    hadPrevious_ = current.has_value();
    if (current)
        previous_ = *current;
    current = peer;
}
CallingPeerScope::~CallingPeerScope() {
    if (hadPrevious_)
        current = std::move(previous_);
    else
        current.reset();
}
Peer CurrentCaller() {
    if (!current)
        throw std::logic_error("no authenticated Binder invocation");
    return *current;
}
const std::string& InstanceId() {
    return Find(Config().actor).instance;
}
OutboundCall EncodeRequest(ipc::EndpointId caller,
                           ipc::EndpointId callee,
                           ipc::ServiceId service,
                           const std::string& name,
                           ipc::OperationId operation,
                           support::Deadline deadline,
                           const ipc::Bytes& body) {
    const auto now = support::NowNs();
    if (deadline <= now || deadline - now > 60000000000LL)
        throw AuthenticationError("authentication expiry outside supported bound");
    OutboundCall result;
    result.actor = Config().actor;
    result.nonce = support::Uuid();
    result.wire = RequestBytes(
        result.actor, caller, callee, service, name, operation, deadline, result.nonce, body);
    result.proof = Mac(Find(result.actor), result.wire);
    support::Writer suffix;
    suffix.Blob(AsBytes(result.proof), 32);
    result.wire.insert(result.wire.end(), suffix.bytes.begin(), suffix.bytes.end());
    return result;
}
VerifiedCall DecodeRequest(const ipc::rpc::Context& context,
                           const std::string& name,
                           ipc::OperationId operation,
                           const ipc::Bytes& wire) {
    try {
        support::Reader in(wire);
        if (in.U16() != 1)
            throw AuthenticationError("unsupported authentication schema");
        VerifiedCall result;
        result.actor = in.Text();
        const auto caller = in.U64(), callee = in.U64();
        const auto service = in.U32();
        const auto named = in.Text();
        const auto method = in.U32();
        const auto expiry = in.I64();
        result.nonce = in.Text(36);
        result.payload = in.Blob(64000);
        const auto proof = in.Blob(32);
        in.Finish();
        const auto now = support::NowNs();
        if (caller != context.caller || callee != context.callee || service != context.service ||
            name != named || method != operation || expiry <= now || expiry - now > 60000000000LL ||
            result.nonce.size() != 36)
            throw AuthenticationError("authentication identity or expiry mismatch");
        const auto& credential = Find(result.actor);
        result.proof = Mac(credential,
                           RequestBytes(result.actor,
                                        caller,
                                        callee,
                                        service,
                                        named,
                                        method,
                                        expiry,
                                        result.nonce,
                                        result.payload));
        Verify(result.proof, proof);
        static std::mutex mutex;
        static std::map<std::string, support::Deadline> seen;
        {
            std::lock_guard<std::mutex> lock(mutex);
            for (auto it = seen.begin(); it != seen.end();)
                if (it->second <= now)
                    it = seen.erase(it);
                else
                    ++it;
            if (seen.size() >= 4096 ||
                !seen.emplace(result.actor + ":" + result.nonce, expiry).second)
                throw AuthenticationError("authentication replay or cache capacity");
        }
        result.caller = {credential.role, credential.instance, context.caller};
        return result;
    } catch (const AuthenticationError&) {
        throw;
    } catch (const std::exception&) {
        throw AuthenticationError("malformed authenticated Binder payload");
    }
}
ipc::Bytes EncodeReply(const VerifiedCall& call, const ipc::Bytes& body) {
    const auto proof = Mac(Find(call.actor), ResponseBytes(call.proof, body));
    support::Writer out;
    out.Text(call.nonce, 36);
    out.Blob(body, 64000);
    out.Blob(AsBytes(proof), 32);
    return std::move(out.bytes);
}
ipc::Bytes DecodeReply(const OutboundCall& call, const ipc::Bytes& wire) {
    try {
        support::Reader in(wire);
        const auto nonce = in.Text(36);
        const auto body = in.Blob(64000);
        const auto proof = in.Blob(32);
        in.Finish();
        if (nonce != call.nonce)
            throw AuthenticationError("reply nonce mismatch");
        Verify(Mac(Find(call.actor), ResponseBytes(call.proof, body)), proof);
        return body;
    } catch (const AuthenticationError&) {
        throw;
    } catch (const std::exception&) {
        throw AuthenticationError("malformed authenticated Binder reply");
    }
}
} // namespace tcu::security
