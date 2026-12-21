#pragma once

#include "ProtocolMessage.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace tcu::mcu {
struct McuCall {
    std::uint32_t api_major = 1;
    std::string rpc_id;
    std::string caller_instance_id;
    std::optional<std::string> expected_mcu_boot_id;
    std::uint64_t call_deadline_mono_ns = 0;
};
template <class T> struct Reply {
    std::string rpc_id;
    std::string mcu_boot_id;
    std::uint32_t code = 0;
    std::string error = "OK";
    std::string detail;
    std::optional<T> result;
};
struct EmptyArgs {};
struct Generation {
    std::optional<std::string> server_generation;
    std::optional<std::uint32_t> profile_generation;
    std::optional<std::uint32_t> network_epoch;
};
struct NetworkMapping {
    std::string network_id;
    std::uint32_t bus_id = 0;
    std::string interface;
};
struct ResponderMapping {
    std::uint32_t responder_id = 0;
    std::string name;
    std::uint32_t bus_id = 0;
    std::uint32_t request_can_id = 0;
    std::uint32_t response_can_id = 0;
};
struct FunctionalGroup {
    std::uint32_t bus_id = 0;
    std::uint32_t group_id = 0;
    std::uint32_t request_can_id = 0;
    std::vector<std::uint32_t> responders;
};
struct TransportCapabilities {
    std::string backend;
    bool kernel_isotp = false;
    std::string tx_confirmation;
    std::string capability_detail;
};
struct Limits {
    std::uint32_t pdu_bytes = 4095;
    std::uint32_t chunk_bytes = 256;
    std::uint32_t main_transfers = 1;
    std::uint32_t retained_pdu_bytes = 65536;
    std::uint32_t retained_pdu_count = 32;
    std::uint32_t lease_tokens = 64;
    std::uint32_t max_read_wait_ms = 1000;
    std::uint32_t max_lifetime_ms = 30000;
};
struct ErrorDefinition {
    std::string name;
    std::uint32_t code = 0;
};
struct CapabilitiesResult {
    std::string profile_id;
    std::uint32_t profile_revision = 1;
    bool ready = false;
    bool kernel_isotp = false;
    TransportCapabilities transport;
    std::vector<NetworkMapping> networks;
    std::vector<ResponderMapping> responders;
    std::vector<FunctionalGroup> functional_groups;
    Limits limits;
    std::vector<ErrorDefinition> errors;
};
struct LeaseResult {
    std::string lease_token;
    std::string network_id;
    std::uint32_t bus_id = 0;
    std::string state;
    std::string server_generation;
    std::string mcu_boot_id;
    std::uint32_t profile_generation = 1;
    std::uint32_t profile_revision = 1;
    std::uint32_t network_epoch = 0;
    std::uint64_t remaining_lease_ms = 0;
    bool replayed = false;
    bool retryable = false;
    bool activation_committed = false;
};
struct AcquisitionState {
    std::string state;
    std::uint32_t code = 0;
    bool retryable = false;
    bool activation_committed = false;
    std::optional<LeaseResult> lease;
};
struct GetNetworkStateArgs {
    std::string network_id;
    std::optional<std::string> acquire_id;
};
struct NetworkStateResult {
    std::string network_id;
    std::string state;
    std::string server_generation;
    std::uint32_t profile_generation = 1;
    std::uint32_t profile_revision = 1;
    std::uint32_t network_epoch = 0;
    std::string reason;
    std::optional<AcquisitionState> acquisition;
};
struct AcquireNetworkArgs {
    std::string network_id;
    std::uint32_t expected_profile_revision = 1;
    std::uint32_t requested_lease_ms = 120000;
    std::string acquire_id;
    std::uint32_t attempt_no = 1;
};
struct RenewNetworkArgs {
    std::string lease_token;
    std::string renew_id;
    Generation generation;
};
struct ReleaseNetworkArgs {
    std::optional<std::string> lease_token;
    std::optional<std::string> acquire_id;
    Generation generation;
};
struct ReleaseNetworkResult {
    bool released = false;
    std::string state;
    std::uint32_t transfer_holds_remaining = 0;
};
struct TransferHandle {
    std::string mcu_boot_id;
    std::uint64_t transfer_id = 0;
};
struct TransferSelector {
    std::optional<TransferHandle> transfer_handle;
    std::optional<std::string> operation_id;
};
struct TransferBranch {
    std::uint32_t bus_id = 0;
    std::string network_id;
    std::string lease_token;
    Generation generation;
    std::optional<std::uint32_t> target_id;
    std::optional<std::uint32_t> group_id;
};
struct BeginTransferArgs {
    std::string operation_id;
    std::uint32_t expected_profile_revision = 1;
    std::string addressing;
    std::vector<TransferBranch> branches;
    ipc::Bytes uds;
    std::uint32_t tx_budget_ms = 0;
    std::uint32_t lifetime_ms = 0;
};
struct TxOutcome {
    std::uint32_t bus_id = 0;
    std::uint32_t code = 0;
    std::string error;
    std::string detail;
    std::string status;
    std::uint64_t tx_monotonic_ns = 0;
};
struct TransferResult {
    TransferHandle transfer_handle;
    std::string operation_id;
    std::string state;
    std::uint32_t profile_revision = 1;
    std::vector<TxOutcome> tx_outcomes;
    std::string terminal_reason;
    std::uint32_t terminal_code = 0;
    std::uint64_t next_sequence = 0;
    std::uint64_t next_unread_cursor = 0;
    std::uint64_t buffered_bytes = 0;
    std::uint64_t pdu_count = 0;
    std::uint64_t data_records = 0;
    std::uint32_t error_events = 0;
    std::uint32_t terminal_records_emitted = 0;
    std::uint64_t terminal_mono_ns = 0;
    std::uint64_t guard_started_mono_ns = 0;
    bool pins_released = false;
    std::uint64_t remaining_lifetime_ms = 0;
    bool replayed = false;
    bool partial_dispatch = false;
    bool control_accepted = false;
};
// The transport record remains the exact ICD 64-byte header followed by payload.
// These fields describe that binary record, including deliberately malformed fixtures.
struct DataRecord {
    std::uint16_t record_version = 1;
    std::uint8_t type = 0;
    std::uint8_t flags = 0;
    ipc::Bytes mcu_boot_id;
    std::uint64_t transfer_id = 0;
    std::uint64_t sequence = 0;
    std::uint32_t response_id = 0;
    std::uint16_t bus_id = 0;
    std::uint16_t responder_id = 0;
    std::uint32_t offset = 0;
    std::uint32_t total_length = 0;
    std::uint16_t payload_length = 0;
    std::uint16_t code = 0;
    std::uint64_t received_mono_ns = 0;
    ipc::Bytes payload;
};
DataRecord DecodeRecord(const ipc::Bytes& bytes);
ipc::Bytes EncodeRecord(const DataRecord& record);
struct ReadChunkArgs {
    TransferSelector transfer;
    std::uint64_t cursor = 0;
    std::uint32_t max_wait_ms = 0;
};
struct ReadChunkResult {
    ipc::Bytes record;
    std::string state;
};
struct AckRecordsArgs {
    TransferSelector transfer;
    std::uint64_t through_sequence = 0;
};
struct AckRecordsResult {
    std::uint64_t acked_through = 0;
    std::uint64_t buffered_bytes = 0;
    std::uint64_t pdu_count = 0;
};
struct SendMaintenanceArgs {
    std::uint32_t bus_id = 0;
    std::uint32_t group_id = 0;
    std::string lease_token;
    ipc::Bytes uds;
};
struct MaintenanceResult {
    std::uint64_t tx_monotonic_ns = 0;
};
struct StatsResult {
    std::uint64_t tx_main_count = 0;
    std::uint64_t tx_maintenance_count = 0;
    std::uint64_t tx_frames = 0;
    std::uint64_t rx_frames = 0;
    std::uint64_t unknown_frames = 0;
    std::uint64_t discarded = 0;
    std::uint64_t active_transfers = 0;
    std::uint64_t leases = 0;
    std::uint64_t live_leases = 0;
    std::uint64_t network_start_attempts = 0;
    std::uint64_t idempotency_entries = 0;
    std::uint64_t transfer_idempotency_entries = 0;
};
struct FaultSettings {
    std::uint32_t network_ready_failures = 0;
    std::uint32_t network_ready_delay_ms = 50;
    std::optional<std::uint32_t> read_delay_after_chunks;
    std::uint32_t read_delay_ms = 0;
    std::string corrupt_record;
};
struct ConfigureFaultsResult {
    bool configured = false;
};
const char* ErrorName(std::uint32_t code);
} // namespace tcu::mcu
