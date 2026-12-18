#pragma once
#include "IConfigMgr.hpp"
#include <cstddef>

namespace tcu::config {
using EncodedPayload = std::vector<std::byte>;
// Logical operations; numeric wire operation IDs/versioning are not assigned here.
enum class ConfigMethod {
    GetCatalog,
    GetConfig,
    ValidateChange,
    ProposeChange,
    GetChangeResult,
    ObserveConfigChange,
    UnobserveConfigChange,
    ReportApplied
};
struct ObserveWireRequest {
    ObserveOptions options;
    std::string listener_binding_id;
};
using DecodedRequest = std::variant<ReadScope,
                                    ChangeDraft,
                                    ChangeRequest,
                                    OperationRef,
                                    ObserveWireRequest,
                                    SubscriptionToken,
                                    ApplyReport>;
using DecodedReply = std::variant<CatalogPtr,
                                  ConfigView,
                                  ValidationReport,
                                  CommitReceipt,
                                  ChangeResult,
                                  SubscriptionReceipt,
                                  Unit,
                                  ReportReceipt,
                                  ConfigError>;

class ConfigCodec {
  public:
    static Result<EncodedPayload> EncodeRequest(ConfigMethod, const DecodedRequest&);
    static Result<DecodedRequest> DecodeRequest(ConfigMethod, const EncodedPayload&);
    static Result<EncodedPayload> EncodeReply(ConfigMethod, const DecodedReply&);
    static Result<DecodedReply> DecodeReply(ConfigMethod, const EncodedPayload&);
    static Result<EncodedPayload> EncodeNotification(const ConfigNotification&);
    static Result<ConfigNotification> DecodeNotification(const EncodedPayload&);
};

class IConfigClientBinding {
  public:
    virtual ~IConfigClientBinding() = default;
    virtual Result<EncodedPayload>
    Call(ConfigMethod, const EncodedPayload&, const RpcCallOptions&) = 0;
    virtual Result<std::string> RegisterLocalListener(std::shared_ptr<IConfigListenMgr>) = 0;
    virtual Status RetireLocalListener(const std::string& binding_id, const RpcCallOptions&) = 0;
};
} // namespace tcu::config
