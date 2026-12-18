#pragma once

#include "ProtocolMessage.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace tcu::diagnostic {
enum class Error : std::uint8_t {
    Ok = 0,
    InvalidArgument,
    AccessDenied,
    ApiDeadlineExceeded,
    BackendUnavailable,
    Unavailable,
    RevisionConflict,
    StorageError,
    ResourceExhausted,
    OutcomeUncertain
};
enum class Addressing : std::uint8_t { Physical = 1, Functional = 2 };
enum class Quality : std::uint8_t { Good = 1, NotReady = 2 };
struct RequestContext {
    std::uint16_t api_major = 1;
    std::string request_id;
    std::int64_t call_deadline_mono_ns = 0;
};
struct ExecutionRequest : RequestContext {
    std::string target = "CURRENT_TCU";
    Addressing addressing = Addressing::Physical;
    ipc::Bytes uds_request;
};
struct Capture {
    std::uint8_t number = 0;
    std::uint16_t catalog_version = 1;
    std::uint64_t fixture_revision = 1;
    std::array<std::uint8_t, 2> supply_voltage{};
    std::array<std::uint8_t, 4> boot_counter{};
};
struct Dtc {
    std::uint32_t code = 0;
    std::uint8_t status = 0;
    std::vector<Capture> captures;
};
struct Dataset {
    std::uint16_t schema_version = 1;
    std::uint16_t catalog_version = 1;
    // Zero in a fixture request means use the next committed revision.
    std::uint64_t revision = 0;
    std::vector<Dtc> dtcs;
};
struct DidLength {
    std::uint16_t did = 0;
    std::uint16_t length = 0;
};
struct Result {
    std::uint16_t api_major = 1;
    std::string request_id;
    Error error = Error::Ok;
    std::string detail;
    std::string source = "CURRENT_TCU";
    std::uint64_t fixture_revision = 0;
    std::uint64_t live_revision = 1;
    std::vector<DidLength> did_lengths;
};
struct ExecutionResult : Result {
    ipc::Bytes uds_response;
    bool suppressed = false;
};
struct Limits {
    std::uint32_t request_bytes = 64, response_bytes = 128, did_occurrences = 4;
    std::uint32_t dynamic_slots = 4, dynamic_bytes = 32, dynamic_ranges = 8;
    std::uint32_t captures_per_dtc = 4, store_payload_bytes = 16384;
    std::uint32_t store_file_bytes = 16384, recovery_files = 16;
};
struct LiveFixture {
    std::uint64_t revision = 1;
    std::uint16_t supply_voltage_mv = 12000;
    std::uint32_t boot_counter = 42;
    Quality quality = Quality::Good;
};
struct CapabilitiesResult : Result {
    bool ready = false;
    std::string reason;
    std::string recovery_backup;
    std::string profile_id = "LOCAL-DIAG-1";
    Limits limits;
    LiveFixture live;
};
struct StateResult : CapabilitiesResult {
    Dataset dataset;
};
struct SetLiveFixtureRequest : RequestContext {
    std::uint64_t expected_live_revision = 0;
    std::uint16_t supply_voltage_mv = 12000;
    std::uint32_t boot_counter = 42;
    Quality quality = Quality::Good;
};
struct ReplaceDtcDatasetRequest : RequestContext {
    std::uint64_t expected_revision = 0;
    Dataset dataset;
};
struct ResetFixtureRequest : ReplaceDtcDatasetRequest {
    bool confirm_reinitialize = false;
};
struct ConfigureFaultsRequest : RequestContext {
    bool fail_next_commit = false;
};
// Service-specific bounded payload codecs; these do not own transport/dispatch.
namespace codec {
ipc::Bytes EncodeDataset(const Dataset&);
Dataset DecodeDataset(const ipc::Bytes&);
} // namespace codec
} // namespace tcu::diagnostic
