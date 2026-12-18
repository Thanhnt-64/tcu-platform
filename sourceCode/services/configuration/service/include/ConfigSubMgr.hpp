#pragma once
#include "Contracts.hpp"

namespace tcu::config::service {
class ConfigSubMgr {
  public:
    ConfigSubMgr(INotificationTransport&,
                 const ResourceLimits&,
                 std::function<Result<ConfigView>(const ReadScope&)> view_source);
    ~ConfigSubMgr();
    Result<SubscriptionReceipt> Reserve(const TrustedCallContext&,
                                        const ObserveBindingRequest&,
                                        const std::optional<OwnerSession>&);
    Status InstallInitial(const SubscriptionReceipt&, const ConfigView&);
    void CancelReservation(const SubscriptionToken&);
    void OnCommitted(const SnapshotPtr&);
    void OnOwnerFactsChanged(const std::string& owner);
    Status Unobserve(const TrustedCallContext&, const SubscriptionToken&);
    void OnPeerDisconnected(const PeerDisconnected&);
    Status BeginDrain(const StopContext&);
    Status DrainCallbacks(const DrainBudget&);

  private:
    void DispatchLatest(const SubscriptionToken&);
    class Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::config::service
