#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace tcu::config {

// Semantic declarations only; wire encoding and validation are not implemented.
using Revision = std::uint64_t;
using Value = std::variant<std::monostate, std::int64_t, bool, std::string>;
struct Unit {};

struct OperationRef {
    std::string store_id;
    std::string request_id;
};
struct ClockStamp {
    std::string boot_id;
    std::string clock_id;
    std::int64_t monotonic_ms{};
};
struct TargetRef {
    std::string store_id;
    Revision owner_revision{};
    std::string snapshot_digest;
};
struct OwnerTarget {
    std::string owner;
    TargetRef target;
};
struct ReadScope {
    std::vector<std::string> owners;
    std::vector<std::string> keys;
};
struct RpcCallOptions {
    std::chrono::milliseconds timeout{};
};

enum class ErrorCode {
    InvalidRequest,
    UnknownKey,
    TypeRangeError,
    CrossFieldError,
    AuthDenied,
    OwnerIdentityMismatch,
    CatalogUnsupported,
    OwnerValidationRequired,
    ConfigConflict,
    RequestConflict,
    StoreMismatch,
    AdmissionExpired,
    ClockDomainMismatch,
    ConfigBusy,
    ResultCapacity,
    StorageCapacity,
    StorageFailed,
    StoreNotReady,
    OutcomeUnknown,
    HistoryExpired,
    ResultNotKnown,
    ReconcileRequired,
    StaleReport,
    SecretReferenceUnavailable,
    Stopping,
    LifecycleAuthorityUnknown,
    Unsupported,
    RpcTimeout,
    Disconnected,
    ProtocolFailure
};
struct ConfigError {
    ErrorCode code;
    std::string safe_reason;
    std::optional<OperationRef> operation;
    std::optional<std::string> owner;
    std::optional<std::string> key;
};
template <typename T> using Result = std::variant<T, ConfigError>;
using Status = Result<Unit>;

enum class ParameterType { Integer, Boolean, String, EnumString, Uri, SecretReference };
enum class ApplyPolicy { Hot, RestartRequired };
enum class Sensitivity { Ordinary, SecretReference };
enum class TrackingMode { NotTracked, OwnerConfirmation };
struct ParameterDefinition {
    std::string key;
    std::string owner;
    ParameterType type;
    Value default_value;
    std::optional<std::int64_t> minimum;
    std::optional<std::int64_t> maximum;
    std::optional<std::size_t> maximum_characters;
    std::vector<std::string> allowed_values;
    bool nullable{};
    ApplyPolicy apply_policy;
    Sensitivity sensitivity;
    std::vector<std::string> validator_ids;
};
struct OwnerDefinition {
    std::string owner;
    TrackingMode tracking;
};
struct CrossFieldRule {
    std::string rule_id;
    std::vector<std::string> keys;
};
struct Catalog {
    std::string catalog_version;
    std::string schema_version;
    std::vector<ParameterDefinition> parameters;
    std::vector<OwnerDefinition> owners;
    std::vector<CrossFieldRule> cross_field_rules;
};
using CatalogPtr = std::shared_ptr<const Catalog>;

struct OwnerSnapshot {
    std::string owner;
    TargetRef target;
    std::string catalog_version;
    std::string schema_version;
    std::string source;
    std::map<std::string, Value> values;
};
using OwnerSnapshotPtr = std::shared_ptr<const OwnerSnapshot>;
struct CommittedSnapshot {
    std::string store_id;
    Revision global_revision{};
    std::string catalog_version;
    std::string schema_version;
    std::map<std::string, OwnerSnapshotPtr> owners;
};
using SnapshotPtr = std::shared_ptr<const CommittedSnapshot>;

enum class ActualConfidence { Unknown, Live };
enum class RuntimePhase { NotInitialized, Running, Stopping, Stopped };
enum class ApplyPhase { PendingReconcile, WaitRestart, Applying, Applied, ApplyFailed };
enum class ChangeSummary { Applied, Partial, Unknown, ApplyFailed, Superseded, Pending };
struct OwnerSession {
    std::string owner;
    std::string owner_instance;
    std::string manager_instance;
    std::string reconcile_epoch;
};
struct ActivationAttempt {
    TargetRef target;
    ApplyPhase phase;
    std::string safe_reason;
};
struct OwnerObservation {
    OwnerSession session;
    std::uint64_t report_sequence{};
    ActualConfidence confidence;
    RuntimePhase runtime_phase;
    std::optional<TargetRef> actual_ref;
    OwnerSnapshotPtr actual_snapshot;
    std::optional<ActivationAttempt> attempt;
    ClockStamp observed_at;
    bool historical{};
};
struct OwnerView {
    std::string owner;
    TrackingMode tracking;
    std::optional<OwnerObservation> observation;
};
struct ConfigView {
    SnapshotPtr desired;
    std::string manager_instance;
    std::vector<OwnerView> owners;
    ClockStamp as_of;
};

// Preserve duplicate entries so validation can reject them; do not use a map here.
struct PatchEntry {
    std::string key;
    Value value;
};
using Patch = std::vector<PatchEntry>;
struct ChangeDraft {
    std::string store_id;
    Revision expected_revision{};
    std::string catalog_version;
    Patch patch;
};
struct ChangeRequest {
    OperationRef operation;
    ChangeDraft draft;
    ClockStamp not_after;
};
enum class ValidationDisposition { Valid, Invalid, PendingOwner };
struct ValidationReport {
    ValidationDisposition disposition;
    Revision evaluated_revision{};
    std::vector<ConfigError> issues;
};
struct CommitReceipt {
    OperationRef operation;
    std::string content_fingerprint;
    Revision committed_revision{};
    std::vector<OwnerTarget> pinned_targets;
    ClockStamp committed_at;
};
enum class OperationPhase { Queued, InFlight, Committed, Rejected, OutcomeUnknown };
struct ChangeResult {
    OperationRef operation;
    OperationPhase phase;
    std::optional<CommitReceipt> receipt;
    std::vector<OwnerView> affected_owners;
    std::optional<ChangeSummary> summary;
    ClockStamp as_of;
};

struct OwnerHello {
    std::string owner;
    std::string owner_instance;
    std::string catalog_version;
    std::string schema_version;
};
struct ObserveOptions {
    ReadScope scope;
    std::optional<OwnerHello> owner_hello;
};
struct SubscriptionToken {
    std::string id;
    std::string manager_instance;
};
struct SubscriptionReceipt {
    SubscriptionToken token;
    std::optional<OwnerSession> report_session;
};
struct ConfigNotification {
    SubscriptionToken subscription;
    std::uint64_t stream_sequence{};
    ConfigView current;
};
struct ApplyReport {
    OwnerSession session;
    std::uint64_t report_sequence{};
    RuntimePhase runtime_phase;
    std::optional<TargetRef> actual_ref;
    OwnerSnapshotPtr actual_snapshot;
    std::optional<ActivationAttempt> attempt;
    ClockStamp evaluated_at;
};
struct ReportReceipt {
    OwnerSession session;
    std::uint64_t report_sequence{};
};

} // namespace tcu::config
