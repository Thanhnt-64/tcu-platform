#pragma once
#include "Contracts.hpp"

namespace tcu::config::service {
class StorageWorker {
  public:
    StorageWorker(IExecutionContext& storage_context,
                  std::unique_ptr<IConfigStorageBackend>,
                  AdmissionGate&);
    ~StorageWorker();
    StorageWorker(const StorageWorker&) = delete;
    StorageWorker& operator=(const StorageWorker&) = delete;
    std::future<Result<RecoveredStore>> OpenAndRecover(const StoreOpenOptions&);
    std::future<Result<RecoveredStore>>
    Provision(const StoreOpenOptions&, const CatalogPtr&, const ProvisioningContext&);
    std::future<StorageCommitOutcome> Submit(const CommitWork&);
    std::future<Result<std::optional<CommitReceipt>>> ReadReceipt(const OperationRef&,
                                                                  const std::string& owner_session);
    std::future<Status> CloseAfterDrain(const DrainBudget&);

  private:
    void ExecuteCommit(const CommitWork&, std::shared_ptr<std::promise<StorageCommitOutcome>>);
    class Impl;
    std::unique_ptr<Impl> impl_;
};

class SqliteConfigStorage final : public IConfigStorageBackend {
  public:
    SqliteConfigStorage();
    ~SqliteConfigStorage() override;
    Status Open(const StoreOpenOptions&) override;
    Result<RecoveredStore> Recover() override;
    Result<RecoveredStore>
    Provision(const StoreOpenOptions&, const Catalog&, const ProvisioningContext&) override;
    StorageCommitOutcome Commit(const CommitWork&, const AdmissionTicket&) override;
    Result<std::optional<CommitReceipt>> ReadReceipt(const OperationRef&,
                                                     const std::string& owner_session) override;
    Status Close() override;

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::config::service
