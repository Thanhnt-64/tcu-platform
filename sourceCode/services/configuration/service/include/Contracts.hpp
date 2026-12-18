#pragma once
#include "IConfigMgr.hpp"
#include <functional>
#include <future>

namespace tcu::config::service {

struct ResourceLimits {
    std::size_t maximum_catalog_keys{};
    std::size_t maximum_owners{};
    std::size_t maximum_patch_keys{};
    std::size_t maximum_request_bytes{};
    std::size_t maximum_queued_operations{};
    std::size_t maximum_queued_bytes{};
    std::size_t maximum_receipts{};
    std::size_t maximum_receipt_bytes{};
    std::chrono::milliseconds minimum_receipt_retention{};
    std::size_t maximum_store_bytes{};
    std::size_t maximum_observers{};
    std::size_t maximum_notification_bytes{};
    std::size_t maximum_observer_metadata_bytes{};
};
struct StartOptions {
    std::string catalog_path;
    std::string store_path;
    std::string manager_instance;
    ResourceLimits limits;
};
struct StopContext {
    std::string control_epoch;
    std::string stop_id;
    ClockStamp accepted_at;
    ClockStamp deadline;
};
struct DrainBudget {
    ClockStamp deadline;
};
enum class GatePhase { Unknown, Running, Stopping };
struct LifecycleGate {
    GatePhase phase;
    std::string control_epoch;
    std::string authority_generation;
    ClockStamp observed_at;
    std::optional<StopContext> stop;
};
struct PeerDisconnected {
    std::string peer_session;
    std::string safe_reason;
};
struct TimerExpired {
    std::string timer_id;
    std::string manager_instance;
};
struct StorageStateChanged {
    std::string manager_instance;
    bool ready{};
    std::string safe_reason;
};
using MainEvent = std::variant<LifecycleGate, PeerDisconnected, TimerExpired, StorageStateChanged>;

// Server-internal context supplied by a verified IPC binding, never decoded as caller claims.
struct TrustedCallContext {
    std::string principal;
    std::string peer_session;
    std::string endpoint_generation;
    ClockStamp received_at;
    ClockStamp rpc_deadline;
};
enum class AccessAction { Read, Validate, Write, Observe, Unobserve, Report };
class IAuthorizationPolicy {
  public:
    virtual ~IAuthorizationPolicy() = default;
    virtual Status Authorize(const TrustedCallContext&, AccessAction, const ReadScope&) const = 0;
};

struct ListenerRoute {
    std::string peer_session;
    std::string binding_id;
};
struct ObserveBindingRequest {
    ObserveOptions options;
    ListenerRoute listener;
};
struct ProvisioningContext {
    std::string verified_authority;
    std::string fresh_install_marker;
};
struct AdmissionTicket {
    std::string operation_key;
    std::string control_epoch;
};
struct CandidateChange {
    ChangeRequest request;
    std::string authenticated_principal;
    std::string content_fingerprint;
    SnapshotPtr candidate;
};
struct CommitWork {
    CandidateChange candidate;
    TrustedCallContext caller;
};
struct DefinitiveNoCommit {
    ConfigError error;
};
struct UncertainCommit {
    OperationRef operation;
    std::string safe_reason;
};
using StorageCommitOutcome = std::variant<CommitReceipt, DefinitiveNoCommit, UncertainCommit>;
struct RecoveredStore {
    SnapshotPtr snapshot;
    std::vector<CommitReceipt> retained_receipts;
};
struct StoreOpenOptions {
    std::string path;
    std::string catalog_version;
    std::string schema_version;
    ResourceLimits limits;
};

class IConfigStorageBackend {
  public:
    virtual ~IConfigStorageBackend() = default;
    virtual Status Open(const StoreOpenOptions&) = 0;
    virtual Result<RecoveredStore> Recover() = 0;
    virtual Result<RecoveredStore>
    Provision(const StoreOpenOptions&, const Catalog&, const ProvisioningContext&) = 0;
    virtual StorageCommitOutcome Commit(const CommitWork&, const AdmissionTicket&) = 0;
    virtual Result<std::optional<CommitReceipt>> ReadReceipt(const OperationRef&,
                                                             const std::string& principal) = 0;
    virtual Status Close() = 0;
};

// Ports adapt existing SocketDesignService runtime/transport; no new queue or IPC engine.
class IExecutionContext {
  public:
    virtual ~IExecutionContext() = default;
    virtual Status Post(std::function<void()>, std::size_t accounted_bytes) = 0;
};
class IMainEventSink {
  public:
    virtual ~IMainEventSink() = default;
    virtual void OnMainEvent(const MainEvent&) = 0;
};
class IPlatformEventSource {
  public:
    virtual ~IPlatformEventSource() = default;
    virtual Status Subscribe(std::weak_ptr<IMainEventSink>) = 0;
    virtual Status UnsubscribeAndDrain(const DrainBudget&) = 0;
};
class INotificationTransport {
  public:
    virtual ~INotificationTransport() = default;
    virtual Status Send(const ListenerRoute&, const ConfigNotification&) = 0;
    virtual Status Drain(const DrainBudget&) = 0;
};

class AdmissionGate {
  public:
    AdmissionGate();
    ~AdmissionGate();
    AdmissionGate(const AdmissionGate&) = delete;
    AdmissionGate& operator=(const AdmissionGate&) = delete;
    void Update(const LifecycleGate&);
    Result<AdmissionTicket> Admit(const CommitWork&);
    void CloseForNewMutations();

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

// Typed provider shape: unlike the client API, every entry receives trusted context.
class IConfigProvider {
  public:
    virtual ~IConfigProvider() = default;
    virtual Result<CatalogPtr> GetCatalog(const TrustedCallContext&, const ReadScope&) = 0;
    virtual Result<ConfigView> GetConfig(const TrustedCallContext&, const ReadScope&) = 0;
    virtual Result<ValidationReport> ValidateChange(const TrustedCallContext&,
                                                    const ChangeDraft&) = 0;
    virtual Result<CommitReceipt> ProposeChange(const TrustedCallContext&,
                                                const ChangeRequest&) = 0;
    virtual Result<ChangeResult> GetChangeResult(const TrustedCallContext&,
                                                 const OperationRef&) = 0;
    virtual Result<SubscriptionReceipt> ObserveConfigChange(const TrustedCallContext&,
                                                            const ObserveBindingRequest&) = 0;
    virtual Status UnobserveConfigChange(const TrustedCallContext&, const SubscriptionToken&) = 0;
    virtual Result<ReportReceipt> ReportApplied(const TrustedCallContext&, const ApplyReport&) = 0;
};

} // namespace tcu::config::service
