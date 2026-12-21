#pragma once
#include "IConfigListenMgr.hpp"

namespace tcu::config {
class IConfigMgr {
  public:
    virtual ~IConfigMgr() = default;
    virtual Result<CatalogPtr> GetCatalog(const ReadScope&, const RpcCallOptions&) = 0;
    virtual Result<ConfigView> GetConfig(const ReadScope&, const RpcCallOptions&) = 0;
    virtual Result<ValidationReport> ValidateChange(const ChangeDraft&, const RpcCallOptions&) = 0;
    virtual Result<CommitReceipt> ProposeChange(const ChangeRequest&, const RpcCallOptions&) = 0;
    virtual Result<ChangeResult> GetChangeResult(const OperationRef&, const RpcCallOptions&) = 0;
    virtual Result<SubscriptionReceipt> ObserveConfigChange(const ObserveOptions&,
                                                            std::shared_ptr<IConfigListenMgr>,
                                                            const RpcCallOptions&) = 0;
    virtual Status UnobserveConfigChange(const SubscriptionToken&, const RpcCallOptions&) = 0;
    virtual Result<ReportReceipt> ReportApplied(const ApplyReport&, const RpcCallOptions&) = 0;
};
} // namespace tcu::config
