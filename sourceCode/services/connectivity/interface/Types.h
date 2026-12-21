#pragma once
#include "ProtocolMessage.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
namespace tcu::connectivity {
enum class Error : std::uint8_t {
    Ok,
    AuthDenied,
    InvalidRequest,
    UnsupportedVersion,
    NotReady,
    Stopping,
    ResourceExhausted,
    ClockDomainMismatch,
    StaleContext,
    AdmissionExpired,
    InputNotAuthoritative,
    HoldBudgetUnavailable,
    GateUnavailable,
    TokenOwnerMismatch,
    TokenExpired,
    TokenUnknown,
    UnknownSignal,
    ResyncRequired,
    NoChange,
    DependencyUnavailable,
    Conflict,
    NotUsable,
    RouteOwnerConflict,
    RouteApplyFailed,
    RouteVerifyFailed,
    RouteStateUnknown,
    OutcomeUncertain
};
enum class Path : std::uint8_t { Unknown, None, Wifi, Cellular };
enum class Health : std::uint8_t { Unknown, Healthy, Unhealthy };
enum class Gate : std::uint8_t { Unknown, Running, Stopping };
enum class RouteState : std::uint8_t {
    Unknown,
    Verified,
    Simulated,
    Conflict,
    ApplyFailed,
    VerifyFailed
};
enum class Preference : std::uint8_t { WifiFirst, CellularFirst };
const char* ToString(Error error);
struct CallContext {
    std::string request_id{};
    std::int64_t call_deadline{};
    std::uint16_t schema = 1;
};
struct Status {
    Error error{};
    std::string detail{};
    std::string request_id{};
};
struct ReadRequest {
    CallContext ctx{};
};
struct Ack {
    Status status{};
};
struct ObserveRequest {
    CallContext ctx{};
    std::string listener_name{};
};
struct ObservationControl {
    CallContext ctx{};
    std::string subscription_id{};
    std::uint64_t initial_revision{};
};
struct ObservationHealth {
    Status status{};
    std::int64_t valid_until{};
    std::uint64_t latest_revision{};
};
struct PathStatus {
    Path path{};
    std::uint64_t candidate_revision{};
    bool link_up{};
    bool address_ready{};
    bool route_ready{};
    Health health{};
    std::uint32_t failure_streak{};
    std::optional<std::int64_t> stable_since{};
    std::optional<std::int64_t> evidence_valid_until{};
    std::uint64_t round_id{};
    std::optional<std::int64_t> scheduled_at{};
    std::optional<std::int64_t> completed_at{};
    bool target_a_success{};
    bool target_b_success{};
    std::uint64_t missing_rounds{};
    std::uint64_t late_rounds{};
    std::string reason{};
};
struct NetworkSnapshot {
    std::string boot_id{};
    std::string clock_id{};
    std::string generation{};
    std::uint64_t revision{};
    std::int64_t evaluated_at{};
    std::string profile_ref{};
    Preference preference{};
    Path selected{};
    Path verified_effective{};
    Path simulated_effective{};
    Path last_known_effective{};
    RouteState route_state{};
    bool network_available{};
    bool ready{};
    bool stopping{};
    bool linux_backend{};
    std::string reason{};
    std::uint64_t network_generation{};
    PathStatus wifi{};
    PathStatus cellular{};
    std::string decision_id{};
    std::optional<std::int64_t> decision_at{};
    std::optional<std::int64_t> effect_not_before_at{};
    std::optional<std::int64_t> effect_observed_at{};
    std::optional<std::int64_t> verification_completed_at{};
    std::optional<std::int64_t> published_at{};
    bool timing_profile_missed{};
    bool parent_timing_proven{};
    std::string route_fingerprint{};
    std::string interface_name{};
    std::string source_address{};
    std::string gate_generation{};
    std::uint64_t gate_revision{};
    Gate gate{};
    std::uint64_t override_revision{};
    Path override_target{};
    std::optional<std::int64_t> override_expires_at{};
    std::uint64_t rejected_calls{};
    std::uint64_t route_attempts{};
    bool counters_saturated{};
};
struct StatusResult {
    Status status{};
    NetworkSnapshot snapshot{};
};
struct PreferenceRequest {
    CallContext ctx{};
    Preference preference{};
    std::uint64_t expected_config_revision{};
};
struct OverrideRequest {
    CallContext ctx{};
    std::string operation_id{};
    std::string owner_generation{};
    std::string boot_id{};
    std::string clock_id{};
    std::uint64_t expected_revision{};
    Path target{};
    std::int64_t expires_at{};
    std::int64_t not_after{};
};
struct OverrideResult {
    Status status{};
    std::string operation_id{};
    bool replayed{};
    bool currently_active{};
    std::uint64_t override_revision{};
    std::optional<std::int64_t> expires_at{};
};
struct OverrideQuery {
    CallContext ctx{};
    std::string operation_id{};
    std::string owner_generation{};
};
struct GateUpdate {
    CallContext ctx{};
    std::string owner_generation{};
    std::string expected_gate_generation{};
    std::string generation{};
    std::uint64_t revision{};
    std::string boot_id{};
    std::string clock_id{};
    Gate gate{};
};
struct FixturePath {
    CallContext ctx{};
    Path path{};
    bool link_up{};
    bool address_ready{};
    bool route_ready{};
};
struct FixtureRound {
    CallContext ctx{};
    std::string owner_generation{};
    Path path{};
    std::uint64_t round_id{};
    std::uint64_t candidate_revision{};
    std::int64_t scheduled_at{};
    std::int64_t completed_at{};
    bool target_a_success{};
    bool target_b_success{};
};
struct Observation {
    Status status{};
    std::string subscription_id{};
    std::int64_t valid_until{};
    NetworkSnapshot snapshot{};
};
struct Change {
    CallContext ctx{};
    std::string subscription_id{};
    std::int64_t valid_until{};
    NetworkSnapshot snapshot{};
    bool gap{};
    std::string reason{};
};
} // namespace tcu::connectivity
