#pragma once

#include "ProtocolMessage.h"
#include "services/Deadline.h"
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace tcu::remotediag {
inline constexpr std::size_t maxIdentityBytes = 64;
inline constexpr std::size_t maxUdsBytes = 4095;
inline constexpr std::size_t maxResultBytes = 24576;
inline constexpr std::size_t maxPdus = 6;
enum class Route : std::uint8_t { Unspecified, Local, External };
enum class Addressing : std::uint8_t { Unspecified, Physical, Functional };
enum class TimerStart : std::uint8_t { ConfirmedTx, LocalDispatch };
enum class Error : std::uint8_t {
    Ok,
    InvalidArgument,
    AccessDenied,
    Unavailable,
    Busy,
    ResourceExhausted,
    UnknownContext,
    ContextClosed,
    ApiDeadlineExceeded,
    DispatchUncertain,
    McuError,
    IntegrityError,
    ResponseTimeout,
    NoData,
    EndOfStream,
    Interrupted,
    TransportError,
    Cancelled,
    BackendUnavailable,
    RemoteError,
    DiagnosticError
};
const char* ToString(Error error);
struct Branch {
    std::uint16_t bus_id = 0;
    std::string network_id;
    std::string lease_token;
    std::uint16_t target_id = 0;
    std::uint16_t group_id = 0;
};
struct Source {
    std::uint16_t bus_id = 0;
    std::uint16_t responder_id = 0;
};
struct ExecutionRequest {
    std::string request_id;
    Route route = Route::Unspecified;
    Addressing addressing = Addressing::Unspecified;
    ipc::Bytes uds_request;
    timing::Deadline caller_deadline = 0;
    timing::Deadline receive_deadline = 0;
    TimerStart timer_start = TimerStart::ConfirmedTx;
    std::uint32_t receive_window_ms = 1000;
    std::uint32_t tx_budget_ms = 1000;
    std::uint32_t lifetime_ms = 15000;
    std::uint32_t max_result_bytes = maxResultBytes;
    std::uint32_t max_pdus = maxPdus;
    std::string expected_mcu_boot_id;
    std::uint32_t expected_profile_revision = 1;
    std::vector<Branch> branches;
    std::vector<Source> allowed_sources;
};
struct ReceiveRequest {
    std::string request_id;
    std::string context_id;
    timing::Deadline caller_deadline = 0;
    timing::Deadline receive_deadline = 0;
};
struct ControlRequest {
    std::string request_id;
    std::string context_id; // Cancel may use request identity before Execute returns.
    timing::Deadline caller_deadline = 0;
};
using CancelRequest = ControlRequest;
using CloseRequest = ControlRequest;
struct RawResponse {
    std::uint16_t bus_id = 0;
    std::uint16_t responder_id = 0;
    std::uint32_t response_id = 0;
    ipc::Bytes uds;
    std::uint64_t rx_monotonic_ns = 0;
};
struct PartialData {
    std::uint16_t bus_id = 0;
    std::uint16_t responder_id = 0;
    std::uint32_t response_id = 0;
    std::uint32_t expected_length = 0;
    std::uint32_t received_length = 0;
    ipc::Bytes prefix;
    Error cause = Error::ResponseTimeout;
};
struct TransportError {
    std::uint16_t bus_id = 0;
    std::uint16_t responder_id = 0;
    std::uint16_t code = 0;
    std::uint64_t rx_monotonic_ns = 0;
};
struct DispatchOutcome {
    std::uint16_t bus_id = 0;
    std::uint16_t code = 0;
    std::uint64_t tx_monotonic_ns = 0;
    bool uncertain = false;
    std::string error;
    std::string detail;
    std::string status;
};
struct ExecutionResult {
    std::string request_id;
    Error error = Error::Ok;
    std::string detail;
    std::vector<RawResponse> responses;
    std::vector<PartialData> partial_data;
    std::string context_id;
    bool terminal = true;
    timing::Deadline receive_deadline = 0;
    std::vector<DispatchOutcome> dispatch_outcomes;
    std::vector<TransportError> transport_errors;
    std::string cleanup_error;
    std::uint16_t mcu_code = 0;
    std::string mcu_error;
    bool suppressed = false;
    std::map<std::uint16_t, std::uint16_t> did_lengths;
};
using CancelResult = ExecutionResult;
} // namespace tcu::remotediag
