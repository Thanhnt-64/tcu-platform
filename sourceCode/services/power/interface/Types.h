#pragma once
#include "ProtocolMessage.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
namespace tcu::power {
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
enum class Supply : std::uint8_t { Unknown, Available, Lost };
enum class Ignition : std::uint8_t { Unavailable, Off, Acc, On, Start };
enum class ValueStatus : std::uint8_t { Unavailable, Fresh, Stale };
enum class InputStatus : std::uint8_t { None, Valid, Invalid };
enum class Gate : std::uint8_t { Unknown, Running, Stopping };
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
struct PowerSnapshot {
    std::string boot_id{};
    std::string clock_id{};
    std::string generation{};
    std::uint64_t revision{};
    std::int64_t evaluated_at{};
    std::string input_generation{};
    std::uint64_t input_revision{};
    bool input_connected{};
    Supply supply{};
    Supply last_known_supply{};
    Ignition ignition{};
    ValueStatus value_status{};
    InputStatus last_input_status{};
    std::uint64_t ignition_revision{};
    std::optional<std::int64_t> last_valid_received_at{};
    std::optional<std::uint64_t> receive_age_ms{};
    std::string epoch_id{};
    std::optional<std::int64_t> epoch_started_at{};
    std::optional<std::int64_t> epoch_ends_at{};
    bool epoch_open{};
    std::string gate_generation{};
    std::uint64_t gate_revision{};
    Gate gate{};
    bool gate_connected{};
    std::uint32_t effective_holds{};
    bool idle_eligible{};
    std::vector<std::string> blockers{};
    std::optional<std::int64_t> reevaluate_at{};
    std::uint64_t obsolete_inputs{};
    std::uint64_t rejected_calls{};
    bool counters_saturated{};
};
struct ContextResult {
    Status status{};
    PowerSnapshot snapshot{};
};
struct HoldView {
    std::string hold_id{};
    std::string owner_instance{};
    std::string work_key{};
    std::string epoch_id{};
    std::int64_t expires_at{};
    std::uint32_t remaining_ms{};
    bool effective{};
};
struct HoldsResult {
    Status status{};
    std::vector<HoldView> holds{};
};
struct HoldRequest {
    CallContext ctx{};
    std::string operation_id{};
    std::string power_generation{};
    std::string boot_id{};
    std::string clock_id{};
    std::string epoch_id{};
    std::string work_key{};
    std::string token{};
    std::uint32_t ttl_ms{};
    std::int64_t not_after{};
};
struct HoldResult {
    Status status{};
    bool replayed{};
    bool token_effective{};
    std::string token{};
    std::string hold_id{};
    std::string epoch_id{};
    std::optional<std::int64_t> granted_until{};
    std::string power_generation{};
    std::uint64_t revision{};
};
struct InputUpdate {
    CallContext ctx{};
    std::string power_generation{};
    std::string expected_input_generation{};
    std::string generation{};
    std::uint64_t revision{};
    std::string boot_id{};
    std::string clock_id{};
    bool connected{};
    bool source_present{};
    Supply source{};
    bool ignition_present{};
    bool ignition_valid{};
    Ignition ignition{};
    std::optional<std::int64_t> received_at{};
};
struct GateUpdate {
    CallContext ctx{};
    std::string power_generation{};
    std::string expected_gate_generation{};
    std::string generation{};
    std::uint64_t revision{};
    std::string boot_id{};
    std::string clock_id{};
    Gate gate{};
};
struct Observation {
    Status status{};
    std::string subscription_id{};
    std::int64_t valid_until{};
    PowerSnapshot snapshot{};
};
struct Change {
    CallContext ctx{};
    std::string subscription_id{};
    std::int64_t valid_until{};
    PowerSnapshot snapshot{};
    bool gap{};
    std::string reason{};
};
} // namespace tcu::power
