#pragma once
#include "Contracts.hpp"

namespace tcu::config::service {
class ConfigValidateMgr;
class StorageWorker;
class ConfigSubMgr;

class ConfigStoreMgr {
  public:
    ConfigStoreMgr(ConfigValidateMgr&, StorageWorker&, AdmissionGate&, ConfigSubMgr&);
    ~ConfigStoreMgr();
    Status InstallRecoveredState(const RecoveredStore&);
    Result<SnapshotPtr> ReadCommitted(const ReadScope&) const;
    Result<CommitReceipt> ProposeChange(const TrustedCallContext&, const ChangeRequest&);
    Result<ChangeResult> GetOperation(const TrustedCallContext&, const OperationRef&) const;
    Result<SnapshotPtr> AttachObserverAndCapture(const TrustedCallContext&,
                                                 const ObserveBindingRequest&,
                                                 const SubscriptionReceipt&);
    Status BeginDrain(const StopContext&);

  private:
    Result<ChangeResult> LookupRetainedOrInFlight(const TrustedCallContext&,
                                                  const ChangeRequest&) const;
    void PublishCommitted(const CommitReceipt&, const SnapshotPtr&);
    class Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::config::service
