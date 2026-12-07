#pragma once
#include "tcu/config/Binding.hpp"
#include "tcu/config/service/Contracts.hpp"

namespace tcu::config::service {
// Opaque binding evidence is verified before it becomes TrustedCallContext.
struct RpcIngressEvidence { std::string binding_context_handle; };
class IServerContextVerifier {
  public:
    virtual ~IServerContextVerifier() = default;
    virtual Result<TrustedCallContext> Verify(const RpcIngressEvidence&) const = 0;
};

class ConfigMgrStub {
  public:
    ConfigMgrStub(IConfigProvider&, IServerContextVerifier&);
    Result<EncodedPayload> Invoke(ConfigMethod, const EncodedPayload&, const RpcIngressEvidence&);
  private:
    Result<DecodedReply> Dispatch(ConfigMethod, const DecodedRequest&, const TrustedCallContext&);
    IConfigProvider& provider_;
    IServerContextVerifier& context_verifier_;
};
} // namespace tcu::config::service
