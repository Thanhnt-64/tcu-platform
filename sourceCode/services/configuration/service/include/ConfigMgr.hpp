#pragma once
#include "Contracts.hpp"

namespace tcu::config::service {
class ConfigInputMgr;
class ConfigStoreMgr;
class ConfigValidateMgr;
class ConfigSubMgr;
class ConfigApplyStatusMgr;
class StorageWorker;

struct ConfigDependencies {
    IExecutionContext& main_context;
    IExecutionContext& storage_context;
    IPlatformEventSource& platform_events;
    INotificationTransport& notifications;
    IAuthorizationPolicy& authorization;
    std::unique_ptr<IConfigStorageBackend> storage_backend;
};

class ConfigMgr final : public IConfigProvider {
  public:
    explicit ConfigMgr(ConfigDependencies);
    ~ConfigMgr() override;
    ConfigMgr(const ConfigMgr&) = delete;
    ConfigMgr& operator=(const ConfigMgr&) = delete;

    Status Start(const StartOptions&);
    Status ProvisionFreshStore(const ProvisioningContext&);
    void HandleMainEvent(const MainEvent&);
    void BeginStop(const StopContext&);
    Status FinishStop(const StopContext&);

    Result<CatalogPtr> GetCatalog(const TrustedCallContext&, const ReadScope&) override;
    Result<ConfigView> GetConfig(const TrustedCallContext&, const ReadScope&) override;
    Result<ValidationReport> ValidateChange(const TrustedCallContext&, const ChangeDraft&) override;
    Result<CommitReceipt> ProposeChange(const TrustedCallContext&, const ChangeRequest&) override;
    Result<ChangeResult> GetChangeResult(const TrustedCallContext&, const OperationRef&) override;
    Result<SubscriptionReceipt> ObserveConfigChange(const TrustedCallContext&,
                                                    const ObserveBindingRequest&) override;
    Status UnobserveConfigChange(const TrustedCallContext&, const SubscriptionToken&) override;
    Result<ReportReceipt> ReportApplied(const TrustedCallContext&, const ApplyReport&) override;

  private:
    Result<ConfigView> ComposeView(const ReadScope&) const;
    Result<ConfigView> ComposeViewForSnapshot(const ReadScope&, const SnapshotPtr&) const;
    void HandleLifecycleGate(const LifecycleGate&);
    void HandleTimer(const TimerExpired&);
    void HandlePeerDisconnected(const PeerDisconnected&);
    void HandleStorageStateChanged(const StorageStateChanged&);
    class Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::config::service
