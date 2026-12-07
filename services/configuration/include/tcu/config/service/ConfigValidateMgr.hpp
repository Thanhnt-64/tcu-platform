#pragma once
#include "tcu/config/service/Contracts.hpp"

namespace tcu::config::service {
class ConfigValidateMgr {
  public:
    ConfigValidateMgr();
    ~ConfigValidateMgr();
    Status LoadCatalog(const std::string& trusted_path);
    Result<CatalogPtr> GetCatalog(const ReadScope&) const;
    Result<ValidationReport> ValidateChange(const ChangeDraft&, const SnapshotPtr&) const;
    Result<CandidateChange> BuildCandidate(const TrustedCallContext&, const ChangeRequest&, const SnapshotPtr&) const;
  private:
    Status ValidateTypesAndRanges(const Patch&) const;
    Status ValidateCrossFields(const SnapshotPtr&) const;
    Status ValidateOwnerRules(const SnapshotPtr&) const;
    class Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::config::service
