#pragma once

#include "ProtocolMessage.h"
#include "services/Deadline.h"
#include <cstdint>
#include <string>
#include <vector>

namespace tcu::ada {
inline constexpr std::size_t maxIdentityBytes = 64;
inline constexpr std::size_t maxUdsBytes = 4095;
enum class Addressing : std::uint8_t { Unspecified, Physical, Functional };
enum class Error : std::uint8_t {
    Ok,
    InvalidRequest,
    UnknownTarget,
    UnsupportedOperation,
    AccessDenied,
    ResponseTimeout,
    InvalidResponse,
    Cancelled,
    ConfigurationError,
    NetworkPreparationFailed,
    SessionPreparationFailed,
    BackendUnavailable,
    ResourceExhausted,
    RemoteError,
    EcuNegativeResponse,
    PartialResponse,
    CleanupFailed,
    RequestIdConflict,
    QueueFull,
    QueueTimeout,
    Interrupted
};
const char* ToString(Error error);
enum class ResponseKind : std::uint8_t { Positive, Negative, Pending, Invalid };
struct Request {
    std::string request_id;
    Addressing addressing = Addressing::Unspecified;
    std::string target;
    ipc::Bytes uds_request;
    timing::Deadline call_deadline = 0;
};
struct Response {
    std::string source_ecu;
    std::uint16_t bus_id = 0;
    std::uint16_t responder_id = 0;
    ipc::Bytes uds;
    ResponseKind response_kind = ResponseKind::Invalid;
    std::string validation_error;
};
struct PartialData {
    std::uint16_t bus_id = 0;
    std::uint16_t responder_id = 0;
    std::uint32_t response_id = 0;
    std::uint32_t expected_length = 0;
    std::uint32_t received_length = 0;
    ipc::Bytes prefix;
    std::string cause;
};
struct Result {
    std::string request_id;
    Error error = Error::Ok;
    std::string detail;
    std::vector<Response> responses;
    std::vector<PartialData> partial_data;
    bool suppressed = false;
    std::string cleanup_error;
};
struct StatsRequest {
    timing::Deadline call_deadline = 0;
};
struct Stats {
    Error error = Error::Ok;
    bool active = false;
    std::uint32_t queued = 0;
    std::uint64_t dispatch_count = 0;
};
} // namespace tcu::ada
