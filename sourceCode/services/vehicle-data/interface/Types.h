#pragma once
#include "ProtocolMessage.h"
#include "services/power/interface/IPowerMgr.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
namespace tcu::vehicle {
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
enum class ValueStatus : std::uint8_t { Unavailable, Fresh, Stale };
enum class InputStatus : std::uint8_t { None, Valid, Invalid };
enum class SignalId : std::uint8_t { Unknown, Speed, Fuel, Ignition };
enum class Authority : std::uint8_t { Unconfirmed, Confirmed };
enum class EndpointState : std::uint8_t { Unknown, Connected, Disconnected };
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
struct SignalView {
    SignalId id{};
    std::optional<double> value{};
    std::string unit{};
    ValueStatus value_status{};
    InputStatus last_input_status{};
    std::optional<std::int64_t> last_valid_received_at{};
    std::optional<std::string> last_valid_source_generation{};
    std::optional<std::uint64_t> receive_age_ms{};
    std::string reason{};
};
struct PowerProjection {
    std::optional<tcu::power::PowerSnapshot> last_known{};
    std::optional<tcu::power::PowerSnapshot> current{};
    Authority authority{};
    std::string reason{};
    std::optional<std::int64_t> owner_observed_at{};
    std::optional<std::uint64_t> source_observation_age_ms{};
    std::optional<std::int64_t> cache_valid_until{};
    std::optional<std::uint64_t> current_receive_age_ms{};
};
struct VehicleSnapshot {
    std::string boot_id{};
    std::string clock_id{};
    std::string generation{};
    std::uint64_t revision{};
    std::int64_t evaluated_at{};
    std::string profile_ref{};
    SignalView speed{};
    SignalView fuel{};
    PowerProjection ignition{};
    std::string source_generation{};
    EndpointState endpoint{};
    bool ready{};
    bool stopping{};
    std::uint64_t accepted_frames{};
    std::uint64_t rejected_frames{};
    std::uint64_t unmapped_frames{};
    std::uint64_t dropped_frames{};
    bool counters_saturated{};
    std::string last_reject_reason{};
};
struct SnapshotResult {
    Status status{};
    VehicleSnapshot snapshot{};
};
struct SignalRequest {
    CallContext ctx{};
    SignalId signal{};
};
struct SignalResult {
    Status status{};
    VehicleSnapshot snapshot{};
};
struct SourceUpdate {
    CallContext ctx{};
    std::string expected_generation{};
    std::string generation{};
    bool connected{};
};
struct FrameRequest {
    CallContext ctx{};
    std::string generation{};
    std::uint64_t sequence{};
    std::uint32_t can_id{};
    std::uint8_t flags{};
    std::uint8_t dlc{};
    ipc::Bytes data{};
};
struct Observation {
    Status status{};
    std::string subscription_id{};
    std::int64_t valid_until{};
    VehicleSnapshot snapshot{};
};
struct Change {
    CallContext ctx{};
    std::string subscription_id{};
    std::int64_t valid_until{};
    VehicleSnapshot snapshot{};
    bool gap{};
    std::string reason{};
};
} // namespace tcu::vehicle
