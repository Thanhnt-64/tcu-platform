#pragma once
#include "Contracts.hpp"

namespace tcu::config::service {
class ConfigApplyStatusMgr {
  public:
    explicit ConfigApplyStatusMgr(const std::string& manager_instance);
    ~ConfigApplyStatusMgr();
    Result<OwnerSession> OpenSession(const TrustedCallContext&,
                                     const OwnerHello&,
                                     const CatalogPtr&,
                                     const SnapshotPtr&);
    Result<ReportReceipt> AcceptReport(const TrustedCallContext&, const ApplyReport&);
    void RetireSession(const OwnerSession&);
    Result<std::vector<OwnerView>> ReadOwnerViews(const ReadScope&) const;
    Result<ChangeResult> ProjectChange(const ChangeResult&) const;
    void OnPeerDisconnected(const PeerDisconnected&);
    void InvalidateAllSessions(const std::string& next_manager_instance);

  private:
    Status ValidateSessionAndSequence(const TrustedCallContext&, const ApplyReport&) const;
    class Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::config::service
