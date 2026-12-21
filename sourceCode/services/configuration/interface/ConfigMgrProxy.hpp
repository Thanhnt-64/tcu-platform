#pragma once
#include "IConfigMgr.hpp"

namespace tcu::config {
class IConfigClientBinding;

class ConfigMgrProxy final : public IConfigMgr {
  public:
    explicit ConfigMgrProxy(std::shared_ptr<IConfigClientBinding>);
    ~ConfigMgrProxy() override;
    ConfigMgrProxy(const ConfigMgrProxy&) = delete;
    ConfigMgrProxy& operator=(const ConfigMgrProxy&) = delete;

    Result<CatalogPtr> GetCatalog(const ReadScope&, const RpcCallOptions&) override;
    Result<ConfigView> GetConfig(const ReadScope&, const RpcCallOptions&) override;
    Result<ValidationReport> ValidateChange(const ChangeDraft&, const RpcCallOptions&) override;
    Result<CommitReceipt> ProposeChange(const ChangeRequest&, const RpcCallOptions&) override;
    Result<ChangeResult> GetChangeResult(const OperationRef&, const RpcCallOptions&) override;
    Result<SubscriptionReceipt> ObserveConfigChange(const ObserveOptions&,
                                                    std::shared_ptr<IConfigListenMgr>,
                                                    const RpcCallOptions&) override;
    Status UnobserveConfigChange(const SubscriptionToken&, const RpcCallOptions&) override;
    Result<ReportReceipt> ReportApplied(const ApplyReport&, const RpcCallOptions&) override;

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::config
