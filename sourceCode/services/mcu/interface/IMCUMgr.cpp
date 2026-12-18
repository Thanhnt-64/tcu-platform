#include "IMCUMgr.h"
#include "BinaryCodec.h"
#include "BinderAuth.h"
#include "Utilities.h"
#include <stdexcept>
#include <type_traits>

namespace tcu::mcu {
namespace {
using support::Reader;
using support::Writer;
template <class T> struct Codec;
template <class T> struct IsOptional : std::false_type {};
template <class T> struct IsOptional<std::optional<T>> : std::true_type {
    using Type = T;
};
template <class T> void Put(Writer& w, const T& value) {
    if constexpr (std::is_same_v<T, std::string>)
        w.Text(value, 64);
    else if constexpr (std::is_same_v<T, ipc::Bytes>)
        w.Blob(value, 4095);
    else if constexpr (std::is_same_v<T, bool>)
        w.Bool(value);
    else if constexpr (std::is_same_v<T, std::uint8_t>)
        w.U8(value);
    else if constexpr (std::is_same_v<T, std::uint16_t>)
        w.U16(value);
    else if constexpr (std::is_same_v<T, std::uint32_t>)
        w.U32(value);
    else if constexpr (std::is_same_v<T, std::uint64_t>)
        w.U64(value);
    else if constexpr (IsOptional<T>::value) {
        w.Bool(value.has_value());
        if (value)
            Put(w, *value);
    } else
        Codec<T>::Write(w, value);
}
template <class T> T Get(Reader& r) {
    if constexpr (std::is_same_v<T, std::string>)
        return r.Text(64);
    else if constexpr (std::is_same_v<T, ipc::Bytes>)
        return r.Blob(4095);
    else if constexpr (std::is_same_v<T, bool>)
        return r.Bool();
    else if constexpr (std::is_same_v<T, std::uint8_t>)
        return r.U8();
    else if constexpr (std::is_same_v<T, std::uint16_t>)
        return r.U16();
    else if constexpr (std::is_same_v<T, std::uint32_t>)
        return r.U32();
    else if constexpr (std::is_same_v<T, std::uint64_t>)
        return r.U64();
    else if constexpr (IsOptional<T>::value) {
        if (r.Bool())
            return Get<typename IsOptional<T>::Type>(r);
        return std::nullopt;
    } else
        return Codec<T>::Read(r);
}
template <> struct Codec<McuCall> {
    static void Write(Writer& w, const McuCall& v) {
        Put(w, v.api_major);
        Put(w, v.rpc_id);
        Put(w, v.caller_instance_id);
        Put(w, v.expected_mcu_boot_id);
        Put(w, v.call_deadline_mono_ns);
    }
    static McuCall Read(Reader& r) {
        McuCall v;
        v.api_major = Get<std::uint32_t>(r);
        v.rpc_id = Get<std::string>(r);
        v.caller_instance_id = Get<std::string>(r);
        v.expected_mcu_boot_id = Get<std::optional<std::string>>(r);
        v.call_deadline_mono_ns = Get<std::uint64_t>(r);
        return v;
    }
};
template <> struct Codec<EmptyArgs> {
    static void Write(Writer& w, const EmptyArgs& v) {
        (void)w;
        (void)v;
    }
    static EmptyArgs Read(Reader& r) {
        EmptyArgs v;
        (void)r;
        return v;
    }
};
template <> struct Codec<Generation> {
    static void Write(Writer& w, const Generation& v) {
        Put(w, v.server_generation);
        Put(w, v.profile_generation);
        Put(w, v.network_epoch);
    }
    static Generation Read(Reader& r) {
        Generation v;
        v.server_generation = Get<std::optional<std::string>>(r);
        v.profile_generation = Get<std::optional<std::uint32_t>>(r);
        v.network_epoch = Get<std::optional<std::uint32_t>>(r);
        return v;
    }
};
template <> struct Codec<NetworkMapping> {
    static void Write(Writer& w, const NetworkMapping& v) {
        Put(w, v.network_id);
        Put(w, v.bus_id);
        Put(w, v.interface);
    }
    static NetworkMapping Read(Reader& r) {
        NetworkMapping v;
        v.network_id = Get<std::string>(r);
        v.bus_id = Get<std::uint32_t>(r);
        v.interface = Get<std::string>(r);
        return v;
    }
};
template <> struct Codec<ResponderMapping> {
    static void Write(Writer& w, const ResponderMapping& v) {
        Put(w, v.responder_id);
        Put(w, v.name);
        Put(w, v.bus_id);
        Put(w, v.request_can_id);
        Put(w, v.response_can_id);
    }
    static ResponderMapping Read(Reader& r) {
        ResponderMapping v;
        v.responder_id = Get<std::uint32_t>(r);
        v.name = Get<std::string>(r);
        v.bus_id = Get<std::uint32_t>(r);
        v.request_can_id = Get<std::uint32_t>(r);
        v.response_can_id = Get<std::uint32_t>(r);
        return v;
    }
};
template <> struct Codec<FunctionalGroup> {
    static void Write(Writer& w, const FunctionalGroup& v) {
        Put(w, v.bus_id);
        Put(w, v.group_id);
        Put(w, v.request_can_id);
        w.Count(v.responders.size(), 8);
        for (const auto& item : v.responders)
            Put(w, item);
    }
    static FunctionalGroup Read(Reader& r) {
        FunctionalGroup v;
        v.bus_id = Get<std::uint32_t>(r);
        v.group_id = Get<std::uint32_t>(r);
        v.request_can_id = Get<std::uint32_t>(r);
        const auto respondersCount = r.Count(8);
        for (std::size_t i = 0; i < respondersCount; ++i)
            v.responders.push_back(Get<std::uint32_t>(r));
        return v;
    }
};
template <> struct Codec<TransportCapabilities> {
    static void Write(Writer& w, const TransportCapabilities& v) {
        Put(w, v.backend);
        Put(w, v.kernel_isotp);
        Put(w, v.tx_confirmation);
        w.Text(v.capability_detail, 1024);
    }
    static TransportCapabilities Read(Reader& r) {
        TransportCapabilities v;
        v.backend = Get<std::string>(r);
        v.kernel_isotp = Get<bool>(r);
        v.tx_confirmation = Get<std::string>(r);
        v.capability_detail = r.Text(1024);
        return v;
    }
};
template <> struct Codec<Limits> {
    static void Write(Writer& w, const Limits& v) {
        Put(w, v.pdu_bytes);
        Put(w, v.chunk_bytes);
        Put(w, v.main_transfers);
        Put(w, v.retained_pdu_bytes);
        Put(w, v.retained_pdu_count);
        Put(w, v.lease_tokens);
        Put(w, v.max_read_wait_ms);
        Put(w, v.max_lifetime_ms);
    }
    static Limits Read(Reader& r) {
        Limits v;
        v.pdu_bytes = Get<std::uint32_t>(r);
        v.chunk_bytes = Get<std::uint32_t>(r);
        v.main_transfers = Get<std::uint32_t>(r);
        v.retained_pdu_bytes = Get<std::uint32_t>(r);
        v.retained_pdu_count = Get<std::uint32_t>(r);
        v.lease_tokens = Get<std::uint32_t>(r);
        v.max_read_wait_ms = Get<std::uint32_t>(r);
        v.max_lifetime_ms = Get<std::uint32_t>(r);
        return v;
    }
};
template <> struct Codec<ErrorDefinition> {
    static void Write(Writer& w, const ErrorDefinition& v) {
        Put(w, v.name);
        Put(w, v.code);
    }
    static ErrorDefinition Read(Reader& r) {
        ErrorDefinition v;
        v.name = Get<std::string>(r);
        v.code = Get<std::uint32_t>(r);
        return v;
    }
};
template <> struct Codec<CapabilitiesResult> {
    static void Write(Writer& w, const CapabilitiesResult& v) {
        Put(w, v.profile_id);
        Put(w, v.profile_revision);
        Put(w, v.ready);
        Put(w, v.kernel_isotp);
        Put(w, v.transport);
        w.Count(v.networks.size(), 2);
        for (const auto& item : v.networks)
            Put(w, item);
        w.Count(v.responders.size(), 8);
        for (const auto& item : v.responders)
            Put(w, item);
        w.Count(v.functional_groups.size(), 2);
        for (const auto& item : v.functional_groups)
            Put(w, item);
        Put(w, v.limits);
        w.Count(v.errors.size(), 36);
        for (const auto& item : v.errors)
            Put(w, item);
    }
    static CapabilitiesResult Read(Reader& r) {
        CapabilitiesResult v;
        v.profile_id = Get<std::string>(r);
        v.profile_revision = Get<std::uint32_t>(r);
        v.ready = Get<bool>(r);
        v.kernel_isotp = Get<bool>(r);
        v.transport = Get<TransportCapabilities>(r);
        const auto networksCount = r.Count(2);
        for (std::size_t i = 0; i < networksCount; ++i)
            v.networks.push_back(Get<NetworkMapping>(r));
        const auto respondersCount = r.Count(8);
        for (std::size_t i = 0; i < respondersCount; ++i)
            v.responders.push_back(Get<ResponderMapping>(r));
        const auto functional_groupsCount = r.Count(2);
        for (std::size_t i = 0; i < functional_groupsCount; ++i)
            v.functional_groups.push_back(Get<FunctionalGroup>(r));
        v.limits = Get<Limits>(r);
        const auto errorsCount = r.Count(36);
        for (std::size_t i = 0; i < errorsCount; ++i)
            v.errors.push_back(Get<ErrorDefinition>(r));
        return v;
    }
};
template <> struct Codec<LeaseResult> {
    static void Write(Writer& w, const LeaseResult& v) {
        w.Text(v.lease_token, 128);
        Put(w, v.network_id);
        Put(w, v.bus_id);
        Put(w, v.state);
        Put(w, v.server_generation);
        Put(w, v.mcu_boot_id);
        Put(w, v.profile_generation);
        Put(w, v.profile_revision);
        Put(w, v.network_epoch);
        Put(w, v.remaining_lease_ms);
        Put(w, v.replayed);
        Put(w, v.retryable);
        Put(w, v.activation_committed);
    }
    static LeaseResult Read(Reader& r) {
        LeaseResult v;
        v.lease_token = r.Text(128);
        v.network_id = Get<std::string>(r);
        v.bus_id = Get<std::uint32_t>(r);
        v.state = Get<std::string>(r);
        v.server_generation = Get<std::string>(r);
        v.mcu_boot_id = Get<std::string>(r);
        v.profile_generation = Get<std::uint32_t>(r);
        v.profile_revision = Get<std::uint32_t>(r);
        v.network_epoch = Get<std::uint32_t>(r);
        v.remaining_lease_ms = Get<std::uint64_t>(r);
        v.replayed = Get<bool>(r);
        v.retryable = Get<bool>(r);
        v.activation_committed = Get<bool>(r);
        return v;
    }
};
template <> struct Codec<AcquisitionState> {
    static void Write(Writer& w, const AcquisitionState& v) {
        Put(w, v.state);
        Put(w, v.code);
        Put(w, v.retryable);
        Put(w, v.activation_committed);
        Put(w, v.lease);
    }
    static AcquisitionState Read(Reader& r) {
        AcquisitionState v;
        v.state = Get<std::string>(r);
        v.code = Get<std::uint32_t>(r);
        v.retryable = Get<bool>(r);
        v.activation_committed = Get<bool>(r);
        v.lease = Get<std::optional<LeaseResult>>(r);
        return v;
    }
};
template <> struct Codec<GetNetworkStateArgs> {
    static void Write(Writer& w, const GetNetworkStateArgs& v) {
        Put(w, v.network_id);
        Put(w, v.acquire_id);
    }
    static GetNetworkStateArgs Read(Reader& r) {
        GetNetworkStateArgs v;
        v.network_id = Get<std::string>(r);
        v.acquire_id = Get<std::optional<std::string>>(r);
        return v;
    }
};
template <> struct Codec<NetworkStateResult> {
    static void Write(Writer& w, const NetworkStateResult& v) {
        Put(w, v.network_id);
        Put(w, v.state);
        Put(w, v.server_generation);
        Put(w, v.profile_generation);
        Put(w, v.profile_revision);
        Put(w, v.network_epoch);
        Put(w, v.reason);
        Put(w, v.acquisition);
    }
    static NetworkStateResult Read(Reader& r) {
        NetworkStateResult v;
        v.network_id = Get<std::string>(r);
        v.state = Get<std::string>(r);
        v.server_generation = Get<std::string>(r);
        v.profile_generation = Get<std::uint32_t>(r);
        v.profile_revision = Get<std::uint32_t>(r);
        v.network_epoch = Get<std::uint32_t>(r);
        v.reason = Get<std::string>(r);
        v.acquisition = Get<std::optional<AcquisitionState>>(r);
        return v;
    }
};
template <> struct Codec<AcquireNetworkArgs> {
    static void Write(Writer& w, const AcquireNetworkArgs& v) {
        Put(w, v.network_id);
        Put(w, v.expected_profile_revision);
        Put(w, v.requested_lease_ms);
        Put(w, v.acquire_id);
        Put(w, v.attempt_no);
    }
    static AcquireNetworkArgs Read(Reader& r) {
        AcquireNetworkArgs v;
        v.network_id = Get<std::string>(r);
        v.expected_profile_revision = Get<std::uint32_t>(r);
        v.requested_lease_ms = Get<std::uint32_t>(r);
        v.acquire_id = Get<std::string>(r);
        v.attempt_no = Get<std::uint32_t>(r);
        return v;
    }
};
template <> struct Codec<RenewNetworkArgs> {
    static void Write(Writer& w, const RenewNetworkArgs& v) {
        w.Text(v.lease_token, 128);
        Put(w, v.renew_id);
        Put(w, v.generation);
    }
    static RenewNetworkArgs Read(Reader& r) {
        RenewNetworkArgs v;
        v.lease_token = r.Text(128);
        v.renew_id = Get<std::string>(r);
        v.generation = Get<Generation>(r);
        return v;
    }
};
template <> struct Codec<ReleaseNetworkArgs> {
    static void Write(Writer& w, const ReleaseNetworkArgs& v) {
        w.Bool(v.lease_token.has_value());
        if (v.lease_token)
            w.Text(*v.lease_token, 128);
        Put(w, v.acquire_id);
        Put(w, v.generation);
    }
    static ReleaseNetworkArgs Read(Reader& r) {
        ReleaseNetworkArgs v;
        if (r.Bool())
            v.lease_token = r.Text(128);
        v.acquire_id = Get<std::optional<std::string>>(r);
        v.generation = Get<Generation>(r);
        return v;
    }
};
template <> struct Codec<ReleaseNetworkResult> {
    static void Write(Writer& w, const ReleaseNetworkResult& v) {
        Put(w, v.released);
        Put(w, v.state);
        Put(w, v.transfer_holds_remaining);
    }
    static ReleaseNetworkResult Read(Reader& r) {
        ReleaseNetworkResult v;
        v.released = Get<bool>(r);
        v.state = Get<std::string>(r);
        v.transfer_holds_remaining = Get<std::uint32_t>(r);
        return v;
    }
};
template <> struct Codec<TransferHandle> {
    static void Write(Writer& w, const TransferHandle& v) {
        Put(w, v.mcu_boot_id);
        Put(w, v.transfer_id);
    }
    static TransferHandle Read(Reader& r) {
        TransferHandle v;
        v.mcu_boot_id = Get<std::string>(r);
        v.transfer_id = Get<std::uint64_t>(r);
        return v;
    }
};
template <> struct Codec<TransferSelector> {
    static void Write(Writer& w, const TransferSelector& v) {
        Put(w, v.transfer_handle);
        Put(w, v.operation_id);
    }
    static TransferSelector Read(Reader& r) {
        TransferSelector v;
        v.transfer_handle = Get<std::optional<TransferHandle>>(r);
        v.operation_id = Get<std::optional<std::string>>(r);
        return v;
    }
};
template <> struct Codec<TransferBranch> {
    static void Write(Writer& w, const TransferBranch& v) {
        Put(w, v.bus_id);
        Put(w, v.network_id);
        w.Text(v.lease_token, 128);
        Put(w, v.generation);
        Put(w, v.target_id);
        Put(w, v.group_id);
    }
    static TransferBranch Read(Reader& r) {
        TransferBranch v;
        v.bus_id = Get<std::uint32_t>(r);
        v.network_id = Get<std::string>(r);
        v.lease_token = r.Text(128);
        v.generation = Get<Generation>(r);
        v.target_id = Get<std::optional<std::uint32_t>>(r);
        v.group_id = Get<std::optional<std::uint32_t>>(r);
        return v;
    }
};
template <> struct Codec<BeginTransferArgs> {
    static void Write(Writer& w, const BeginTransferArgs& v) {
        Put(w, v.operation_id);
        Put(w, v.expected_profile_revision);
        Put(w, v.addressing);
        w.Count(v.branches.size(), 2);
        for (const auto& item : v.branches)
            Put(w, item);
        Put(w, v.uds);
        Put(w, v.tx_budget_ms);
        Put(w, v.lifetime_ms);
    }
    static BeginTransferArgs Read(Reader& r) {
        BeginTransferArgs v;
        v.operation_id = Get<std::string>(r);
        v.expected_profile_revision = Get<std::uint32_t>(r);
        v.addressing = Get<std::string>(r);
        const auto branchesCount = r.Count(2);
        for (std::size_t i = 0; i < branchesCount; ++i)
            v.branches.push_back(Get<TransferBranch>(r));
        v.uds = Get<ipc::Bytes>(r);
        v.tx_budget_ms = Get<std::uint32_t>(r);
        v.lifetime_ms = Get<std::uint32_t>(r);
        return v;
    }
};
template <> struct Codec<TxOutcome> {
    static void Write(Writer& w, const TxOutcome& v) {
        Put(w, v.bus_id);
        Put(w, v.code);
        Put(w, v.error);
        w.Text(v.detail, 256);
        Put(w, v.status);
        Put(w, v.tx_monotonic_ns);
    }
    static TxOutcome Read(Reader& r) {
        TxOutcome v;
        v.bus_id = Get<std::uint32_t>(r);
        v.code = Get<std::uint32_t>(r);
        v.error = Get<std::string>(r);
        v.detail = r.Text(256);
        v.status = Get<std::string>(r);
        v.tx_monotonic_ns = Get<std::uint64_t>(r);
        return v;
    }
};
template <> struct Codec<TransferResult> {
    static void Write(Writer& w, const TransferResult& v) {
        Put(w, v.transfer_handle);
        Put(w, v.operation_id);
        Put(w, v.state);
        Put(w, v.profile_revision);
        w.Count(v.tx_outcomes.size(), 2);
        for (const auto& item : v.tx_outcomes)
            Put(w, item);
        Put(w, v.terminal_reason);
        Put(w, v.terminal_code);
        Put(w, v.next_sequence);
        Put(w, v.next_unread_cursor);
        Put(w, v.buffered_bytes);
        Put(w, v.pdu_count);
        Put(w, v.data_records);
        Put(w, v.error_events);
        Put(w, v.terminal_records_emitted);
        Put(w, v.terminal_mono_ns);
        Put(w, v.guard_started_mono_ns);
        Put(w, v.pins_released);
        Put(w, v.remaining_lifetime_ms);
        Put(w, v.replayed);
        Put(w, v.partial_dispatch);
        Put(w, v.control_accepted);
    }
    static TransferResult Read(Reader& r) {
        TransferResult v;
        v.transfer_handle = Get<TransferHandle>(r);
        v.operation_id = Get<std::string>(r);
        v.state = Get<std::string>(r);
        v.profile_revision = Get<std::uint32_t>(r);
        const auto tx_outcomesCount = r.Count(2);
        for (std::size_t i = 0; i < tx_outcomesCount; ++i)
            v.tx_outcomes.push_back(Get<TxOutcome>(r));
        v.terminal_reason = Get<std::string>(r);
        v.terminal_code = Get<std::uint32_t>(r);
        v.next_sequence = Get<std::uint64_t>(r);
        v.next_unread_cursor = Get<std::uint64_t>(r);
        v.buffered_bytes = Get<std::uint64_t>(r);
        v.pdu_count = Get<std::uint64_t>(r);
        v.data_records = Get<std::uint64_t>(r);
        v.error_events = Get<std::uint32_t>(r);
        v.terminal_records_emitted = Get<std::uint32_t>(r);
        v.terminal_mono_ns = Get<std::uint64_t>(r);
        v.guard_started_mono_ns = Get<std::uint64_t>(r);
        v.pins_released = Get<bool>(r);
        v.remaining_lifetime_ms = Get<std::uint64_t>(r);
        v.replayed = Get<bool>(r);
        v.partial_dispatch = Get<bool>(r);
        v.control_accepted = Get<bool>(r);
        return v;
    }
};
template <> struct Codec<ReadChunkArgs> {
    static void Write(Writer& w, const ReadChunkArgs& v) {
        Put(w, v.transfer);
        Put(w, v.cursor);
        Put(w, v.max_wait_ms);
    }
    static ReadChunkArgs Read(Reader& r) {
        ReadChunkArgs v;
        v.transfer = Get<TransferSelector>(r);
        v.cursor = Get<std::uint64_t>(r);
        v.max_wait_ms = Get<std::uint32_t>(r);
        return v;
    }
};
template <> struct Codec<ReadChunkResult> {
    static void Write(Writer& w, const ReadChunkResult& v) {
        w.Blob(v.record, 320);
        Put(w, v.state);
    }
    static ReadChunkResult Read(Reader& r) {
        ReadChunkResult v;
        v.record = r.Blob(320);
        v.state = Get<std::string>(r);
        return v;
    }
};
template <> struct Codec<AckRecordsArgs> {
    static void Write(Writer& w, const AckRecordsArgs& v) {
        Put(w, v.transfer);
        Put(w, v.through_sequence);
    }
    static AckRecordsArgs Read(Reader& r) {
        AckRecordsArgs v;
        v.transfer = Get<TransferSelector>(r);
        v.through_sequence = Get<std::uint64_t>(r);
        return v;
    }
};
template <> struct Codec<AckRecordsResult> {
    static void Write(Writer& w, const AckRecordsResult& v) {
        Put(w, v.acked_through);
        Put(w, v.buffered_bytes);
        Put(w, v.pdu_count);
    }
    static AckRecordsResult Read(Reader& r) {
        AckRecordsResult v;
        v.acked_through = Get<std::uint64_t>(r);
        v.buffered_bytes = Get<std::uint64_t>(r);
        v.pdu_count = Get<std::uint64_t>(r);
        return v;
    }
};
template <> struct Codec<SendMaintenanceArgs> {
    static void Write(Writer& w, const SendMaintenanceArgs& v) {
        Put(w, v.bus_id);
        Put(w, v.group_id);
        w.Text(v.lease_token, 128);
        Put(w, v.uds);
    }
    static SendMaintenanceArgs Read(Reader& r) {
        SendMaintenanceArgs v;
        v.bus_id = Get<std::uint32_t>(r);
        v.group_id = Get<std::uint32_t>(r);
        v.lease_token = r.Text(128);
        v.uds = Get<ipc::Bytes>(r);
        return v;
    }
};
template <> struct Codec<MaintenanceResult> {
    static void Write(Writer& w, const MaintenanceResult& v) {
        Put(w, v.tx_monotonic_ns);
    }
    static MaintenanceResult Read(Reader& r) {
        MaintenanceResult v;
        v.tx_monotonic_ns = Get<std::uint64_t>(r);
        return v;
    }
};
template <> struct Codec<StatsResult> {
    static void Write(Writer& w, const StatsResult& v) {
        Put(w, v.tx_main_count);
        Put(w, v.tx_maintenance_count);
        Put(w, v.tx_frames);
        Put(w, v.rx_frames);
        Put(w, v.unknown_frames);
        Put(w, v.discarded);
        Put(w, v.active_transfers);
        Put(w, v.leases);
        Put(w, v.live_leases);
        Put(w, v.network_start_attempts);
        Put(w, v.idempotency_entries);
        Put(w, v.transfer_idempotency_entries);
    }
    static StatsResult Read(Reader& r) {
        StatsResult v;
        v.tx_main_count = Get<std::uint64_t>(r);
        v.tx_maintenance_count = Get<std::uint64_t>(r);
        v.tx_frames = Get<std::uint64_t>(r);
        v.rx_frames = Get<std::uint64_t>(r);
        v.unknown_frames = Get<std::uint64_t>(r);
        v.discarded = Get<std::uint64_t>(r);
        v.active_transfers = Get<std::uint64_t>(r);
        v.leases = Get<std::uint64_t>(r);
        v.live_leases = Get<std::uint64_t>(r);
        v.network_start_attempts = Get<std::uint64_t>(r);
        v.idempotency_entries = Get<std::uint64_t>(r);
        v.transfer_idempotency_entries = Get<std::uint64_t>(r);
        return v;
    }
};
template <> struct Codec<FaultSettings> {
    static void Write(Writer& w, const FaultSettings& v) {
        Put(w, v.network_ready_failures);
        Put(w, v.network_ready_delay_ms);
        Put(w, v.read_delay_after_chunks);
        Put(w, v.read_delay_ms);
        Put(w, v.corrupt_record);
    }
    static FaultSettings Read(Reader& r) {
        FaultSettings v;
        v.network_ready_failures = Get<std::uint32_t>(r);
        v.network_ready_delay_ms = Get<std::uint32_t>(r);
        v.read_delay_after_chunks = Get<std::optional<std::uint32_t>>(r);
        v.read_delay_ms = Get<std::uint32_t>(r);
        v.corrupt_record = Get<std::string>(r);
        return v;
    }
};
template <> struct Codec<ConfigureFaultsResult> {
    static void Write(Writer& w, const ConfigureFaultsResult& v) {
        Put(w, v.configured);
    }
    static ConfigureFaultsResult Read(Reader& r) {
        ConfigureFaultsResult v;
        v.configured = Get<bool>(r);
        return v;
    }
};
template <class T> void WriteReply(Writer& w, const Reply<T>& reply) {
    Put(w, reply.rpc_id);
    Put(w, reply.mcu_boot_id);
    Put(w, reply.code);
    Put(w, reply.error);
    w.Text(reply.detail, 256);
    Put(w, reply.result);
}
template <class T> Reply<T> ReadReply(const ipc::Bytes& body) {
    Reader r(body);
    Reply<T> reply;
    reply.rpc_id = Get<std::string>(r);
    reply.mcu_boot_id = Get<std::string>(r);
    reply.code = Get<std::uint32_t>(r);
    reply.error = Get<std::string>(r);
    reply.detail = r.Text(256);
    reply.result = Get<std::optional<T>>(r);
    r.Finish();
    return reply;
}
} // namespace
Reply<CapabilitiesResult> MCUProxy::GetCapabilities(const McuCall& call, const EmptyArgs& args) {
    Writer body;
    Put(body, call);
    Put(body, args);
    const auto op = Operation::GetCapabilities;
    auto outbound = security::EncodeRequest(remote().localIdentity(),
                                            remote().address().endpoint,
                                            MCUApi::id,
                                            MCUApi::name,
                                            static_cast<ipc::OperationId>(op),
                                            call.call_deadline_mono_ns,
                                            body.bytes);
    return ReadReply<CapabilitiesResult>(security::DecodeReply(
        outbound,
        transact(op, std::move(outbound.wire), support::Remaining(call.call_deadline_mono_ns))));
}
Reply<NetworkStateResult> MCUProxy::GetNetworkState(const McuCall& call,
                                                    const GetNetworkStateArgs& args) {
    Writer body;
    Put(body, call);
    Put(body, args);
    const auto op = Operation::GetNetworkState;
    auto outbound = security::EncodeRequest(remote().localIdentity(),
                                            remote().address().endpoint,
                                            MCUApi::id,
                                            MCUApi::name,
                                            static_cast<ipc::OperationId>(op),
                                            call.call_deadline_mono_ns,
                                            body.bytes);
    return ReadReply<NetworkStateResult>(security::DecodeReply(
        outbound,
        transact(op, std::move(outbound.wire), support::Remaining(call.call_deadline_mono_ns))));
}
Reply<LeaseResult> MCUProxy::AcquireNetwork(const McuCall& call, const AcquireNetworkArgs& args) {
    Writer body;
    Put(body, call);
    Put(body, args);
    const auto op = Operation::AcquireNetwork;
    auto outbound = security::EncodeRequest(remote().localIdentity(),
                                            remote().address().endpoint,
                                            MCUApi::id,
                                            MCUApi::name,
                                            static_cast<ipc::OperationId>(op),
                                            call.call_deadline_mono_ns,
                                            body.bytes);
    return ReadReply<LeaseResult>(security::DecodeReply(
        outbound,
        transact(op, std::move(outbound.wire), support::Remaining(call.call_deadline_mono_ns))));
}
Reply<LeaseResult> MCUProxy::RenewNetwork(const McuCall& call, const RenewNetworkArgs& args) {
    Writer body;
    Put(body, call);
    Put(body, args);
    const auto op = Operation::RenewNetwork;
    auto outbound = security::EncodeRequest(remote().localIdentity(),
                                            remote().address().endpoint,
                                            MCUApi::id,
                                            MCUApi::name,
                                            static_cast<ipc::OperationId>(op),
                                            call.call_deadline_mono_ns,
                                            body.bytes);
    return ReadReply<LeaseResult>(security::DecodeReply(
        outbound,
        transact(op, std::move(outbound.wire), support::Remaining(call.call_deadline_mono_ns))));
}
Reply<ReleaseNetworkResult> MCUProxy::ReleaseNetwork(const McuCall& call,
                                                     const ReleaseNetworkArgs& args) {
    Writer body;
    Put(body, call);
    Put(body, args);
    const auto op = Operation::ReleaseNetwork;
    auto outbound = security::EncodeRequest(remote().localIdentity(),
                                            remote().address().endpoint,
                                            MCUApi::id,
                                            MCUApi::name,
                                            static_cast<ipc::OperationId>(op),
                                            call.call_deadline_mono_ns,
                                            body.bytes);
    return ReadReply<ReleaseNetworkResult>(security::DecodeReply(
        outbound,
        transact(op, std::move(outbound.wire), support::Remaining(call.call_deadline_mono_ns))));
}
Reply<TransferResult> MCUProxy::BeginTransfer(const McuCall& call, const BeginTransferArgs& args) {
    Writer body;
    Put(body, call);
    Put(body, args);
    const auto op = Operation::BeginTransfer;
    auto outbound = security::EncodeRequest(remote().localIdentity(),
                                            remote().address().endpoint,
                                            MCUApi::id,
                                            MCUApi::name,
                                            static_cast<ipc::OperationId>(op),
                                            call.call_deadline_mono_ns,
                                            body.bytes);
    return ReadReply<TransferResult>(security::DecodeReply(
        outbound,
        transact(op, std::move(outbound.wire), support::Remaining(call.call_deadline_mono_ns))));
}
Reply<ReadChunkResult> MCUProxy::ReadChunk(const McuCall& call, const ReadChunkArgs& args) {
    Writer body;
    Put(body, call);
    Put(body, args);
    const auto op = Operation::ReadChunk;
    auto outbound = security::EncodeRequest(remote().localIdentity(),
                                            remote().address().endpoint,
                                            MCUApi::id,
                                            MCUApi::name,
                                            static_cast<ipc::OperationId>(op),
                                            call.call_deadline_mono_ns,
                                            body.bytes);
    return ReadReply<ReadChunkResult>(security::DecodeReply(
        outbound,
        transact(op, std::move(outbound.wire), support::Remaining(call.call_deadline_mono_ns))));
}
Reply<AckRecordsResult> MCUProxy::AckRecords(const McuCall& call, const AckRecordsArgs& args) {
    Writer body;
    Put(body, call);
    Put(body, args);
    const auto op = Operation::AckRecords;
    auto outbound = security::EncodeRequest(remote().localIdentity(),
                                            remote().address().endpoint,
                                            MCUApi::id,
                                            MCUApi::name,
                                            static_cast<ipc::OperationId>(op),
                                            call.call_deadline_mono_ns,
                                            body.bytes);
    return ReadReply<AckRecordsResult>(security::DecodeReply(
        outbound,
        transact(op, std::move(outbound.wire), support::Remaining(call.call_deadline_mono_ns))));
}
Reply<TransferResult> MCUProxy::GetTransfer(const McuCall& call, const TransferSelector& args) {
    Writer body;
    Put(body, call);
    Put(body, args);
    const auto op = Operation::GetTransfer;
    auto outbound = security::EncodeRequest(remote().localIdentity(),
                                            remote().address().endpoint,
                                            MCUApi::id,
                                            MCUApi::name,
                                            static_cast<ipc::OperationId>(op),
                                            call.call_deadline_mono_ns,
                                            body.bytes);
    return ReadReply<TransferResult>(security::DecodeReply(
        outbound,
        transact(op, std::move(outbound.wire), support::Remaining(call.call_deadline_mono_ns))));
}
Reply<TransferResult> MCUProxy::CloseTransfer(const McuCall& call, const TransferSelector& args) {
    Writer body;
    Put(body, call);
    Put(body, args);
    const auto op = Operation::CloseTransfer;
    auto outbound = security::EncodeRequest(remote().localIdentity(),
                                            remote().address().endpoint,
                                            MCUApi::id,
                                            MCUApi::name,
                                            static_cast<ipc::OperationId>(op),
                                            call.call_deadline_mono_ns,
                                            body.bytes);
    return ReadReply<TransferResult>(security::DecodeReply(
        outbound,
        transact(op, std::move(outbound.wire), support::Remaining(call.call_deadline_mono_ns))));
}
Reply<TransferResult> MCUProxy::CancelTransfer(const McuCall& call, const TransferSelector& args) {
    Writer body;
    Put(body, call);
    Put(body, args);
    const auto op = Operation::CancelTransfer;
    auto outbound = security::EncodeRequest(remote().localIdentity(),
                                            remote().address().endpoint,
                                            MCUApi::id,
                                            MCUApi::name,
                                            static_cast<ipc::OperationId>(op),
                                            call.call_deadline_mono_ns,
                                            body.bytes);
    return ReadReply<TransferResult>(security::DecodeReply(
        outbound,
        transact(op, std::move(outbound.wire), support::Remaining(call.call_deadline_mono_ns))));
}
Reply<MaintenanceResult> MCUProxy::SendMaintenance(const McuCall& call,
                                                   const SendMaintenanceArgs& args) {
    Writer body;
    Put(body, call);
    Put(body, args);
    const auto op = Operation::SendMaintenance;
    auto outbound = security::EncodeRequest(remote().localIdentity(),
                                            remote().address().endpoint,
                                            MCUApi::id,
                                            MCUApi::name,
                                            static_cast<ipc::OperationId>(op),
                                            call.call_deadline_mono_ns,
                                            body.bytes);
    return ReadReply<MaintenanceResult>(security::DecodeReply(
        outbound,
        transact(op, std::move(outbound.wire), support::Remaining(call.call_deadline_mono_ns))));
}
Reply<StatsResult> MCUProxy::GetStats(const McuCall& call, const EmptyArgs& args) {
    Writer body;
    Put(body, call);
    Put(body, args);
    const auto op = Operation::GetStats;
    auto outbound = security::EncodeRequest(remote().localIdentity(),
                                            remote().address().endpoint,
                                            MCUApi::id,
                                            MCUApi::name,
                                            static_cast<ipc::OperationId>(op),
                                            call.call_deadline_mono_ns,
                                            body.bytes);
    return ReadReply<StatsResult>(security::DecodeReply(
        outbound,
        transact(op, std::move(outbound.wire), support::Remaining(call.call_deadline_mono_ns))));
}
Reply<ConfigureFaultsResult> MCUProxy::ConfigureFaults(const McuCall& call,
                                                       const FaultSettings& args) {
    Writer body;
    Put(body, call);
    Put(body, args);
    const auto op = Operation::ConfigureFaults;
    auto outbound = security::EncodeRequest(remote().localIdentity(),
                                            remote().address().endpoint,
                                            MCUApi::id,
                                            MCUApi::name,
                                            static_cast<ipc::OperationId>(op),
                                            call.call_deadline_mono_ns,
                                            body.bytes);
    return ReadReply<ConfigureFaultsResult>(security::DecodeReply(
        outbound,
        transact(op, std::move(outbound.wire), support::Remaining(call.call_deadline_mono_ns))));
}
ipc::rpc::Reply MCUStub::onTransact(ipc::OperationId operation, const ipc::Bytes& wire) {
    try {
        auto verified = security::DecodeRequest(context(), MCUApi::name, operation, wire);
        security::CallingPeerScope scope(verified.caller);
        Reader reader(verified.payload);
        auto call = Get<McuCall>(reader);
        Writer body;
        switch (static_cast<Operation>(operation)) {
        case Operation::GetCapabilities: {
            auto args = Get<EmptyArgs>(reader);
            reader.Finish();
            WriteReply(body, service_->GetCapabilities(call, args));
            break;
        }
        case Operation::GetNetworkState: {
            auto args = Get<GetNetworkStateArgs>(reader);
            reader.Finish();
            WriteReply(body, service_->GetNetworkState(call, args));
            break;
        }
        case Operation::AcquireNetwork: {
            auto args = Get<AcquireNetworkArgs>(reader);
            reader.Finish();
            WriteReply(body, service_->AcquireNetwork(call, args));
            break;
        }
        case Operation::RenewNetwork: {
            auto args = Get<RenewNetworkArgs>(reader);
            reader.Finish();
            WriteReply(body, service_->RenewNetwork(call, args));
            break;
        }
        case Operation::ReleaseNetwork: {
            auto args = Get<ReleaseNetworkArgs>(reader);
            reader.Finish();
            WriteReply(body, service_->ReleaseNetwork(call, args));
            break;
        }
        case Operation::BeginTransfer: {
            auto args = Get<BeginTransferArgs>(reader);
            reader.Finish();
            WriteReply(body, service_->BeginTransfer(call, args));
            break;
        }
        case Operation::ReadChunk: {
            auto args = Get<ReadChunkArgs>(reader);
            reader.Finish();
            WriteReply(body, service_->ReadChunk(call, args));
            break;
        }
        case Operation::AckRecords: {
            auto args = Get<AckRecordsArgs>(reader);
            reader.Finish();
            WriteReply(body, service_->AckRecords(call, args));
            break;
        }
        case Operation::GetTransfer: {
            auto args = Get<TransferSelector>(reader);
            reader.Finish();
            WriteReply(body, service_->GetTransfer(call, args));
            break;
        }
        case Operation::CloseTransfer: {
            auto args = Get<TransferSelector>(reader);
            reader.Finish();
            WriteReply(body, service_->CloseTransfer(call, args));
            break;
        }
        case Operation::CancelTransfer: {
            auto args = Get<TransferSelector>(reader);
            reader.Finish();
            WriteReply(body, service_->CancelTransfer(call, args));
            break;
        }
        case Operation::SendMaintenance: {
            auto args = Get<SendMaintenanceArgs>(reader);
            reader.Finish();
            WriteReply(body, service_->SendMaintenance(call, args));
            break;
        }
        case Operation::GetStats: {
            auto args = Get<EmptyArgs>(reader);
            reader.Finish();
            WriteReply(body, service_->GetStats(call, args));
            break;
        }
        case Operation::ConfigureFaults: {
            auto args = Get<FaultSettings>(reader);
            reader.Finish();
            WriteReply(body, service_->ConfigureFaults(call, args));
            break;
        }
        default:
            return {ipc::Status::NotFound, {}};
        }
        return {ipc::Status::Ok, security::EncodeReply(verified, body.bytes)};

    } catch (const security::AuthenticationError&) {
        return {ipc::Status::PermissionDenied, {}};
    }
}
const char* ErrorName(std::uint32_t code) {
    static const char* names[] = {"OK",
                                  "INVALID_ARGUMENT",
                                  "ACCESS_DENIED",
                                  "UNSUPPORTED_VERSION",
                                  "NOT_READY",
                                  "BUSY",
                                  "RESOURCE_EXHAUSTED",
                                  "API_DEADLINE_EXCEEDED",
                                  "UNKNOWN_NETWORK",
                                  "NETWORK_START_FAILED",
                                  "NETWORK_NOT_READY",
                                  "ACQUIRE_ID_CONFLICT",
                                  "ACQUISITION_CANCELLED",
                                  "TOKEN_EXPIRED",
                                  "TOKEN_REVOKED",
                                  "STALE_GENERATION",
                                  "PROFILE_MISMATCH",
                                  "PROFILE_BUSY",
                                  "ID_CONFLICT",
                                  "UNKNOWN_OPERATION",
                                  "CAN_UNAVAILABLE",
                                  "TX_TIMEOUT",
                                  "ISOTP_TIMEOUT",
                                  "ISOTP_SEQUENCE_ERROR",
                                  "ISOTP_FLOW_CONTROL_ERROR",
                                  "RX_OVERSIZE",
                                  "RX_BUFFER_FULL",
                                  "NO_DATA",
                                  "CURSOR_EXPIRED",
                                  "CURSOR_AHEAD",
                                  "TRANSFER_EXPIRED",
                                  "CANCELLED",
                                  "HANDLE_CLOSED",
                                  "CHANNEL_QUARANTINED",
                                  "INTERNAL_ERROR",
                                  "END_OF_STREAM"};
    return code < 36 ? names[code] : "INTERNAL_ERROR";
}
DataRecord DecodeRecord(const ipc::Bytes& bytes) {
    if (bytes.size() < 64 || bytes.size() > 320)
        throw std::invalid_argument("invalid MCU record length");
    std::size_t cursor = 0;
    const auto number = [&](unsigned count) {
        std::uint64_t value = 0;
        while (count--)
            value = (value << 8) | bytes.at(cursor++);
        return value;
    };
    DataRecord r;
    r.record_version = number(2);
    r.type = number(1);
    r.flags = number(1);
    r.mcu_boot_id = ipc::Bytes(bytes.begin() + 4, bytes.begin() + 20);
    cursor = 20;
    r.transfer_id = number(8);
    r.sequence = number(8);
    r.response_id = number(4);
    r.bus_id = number(2);
    r.responder_id = number(2);
    r.offset = number(4);
    r.total_length = number(4);
    r.payload_length = number(2);
    r.code = number(2);
    r.received_mono_ns = number(8);
    r.payload = ipc::Bytes(bytes.begin() + 64, bytes.end());
    return r;
}
ipc::Bytes EncodeRecord(const DataRecord& r) {
    if (r.mcu_boot_id.size() != 16 || r.payload.size() > 256)
        throw std::invalid_argument("invalid MCU record bounds");
    Writer w;
    w.U16(r.record_version);
    w.U8(r.type);
    w.U8(r.flags);
    w.bytes.insert(w.bytes.end(), r.mcu_boot_id.begin(), r.mcu_boot_id.end());
    w.U64(r.transfer_id);
    w.U64(r.sequence);
    w.U32(r.response_id);
    w.U16(r.bus_id);
    w.U16(r.responder_id);
    w.U32(r.offset);
    w.U32(r.total_length);
    w.U16(r.payload_length);
    w.U16(r.code);
    w.U64(r.received_mono_ns);
    w.bytes.insert(w.bytes.end(), r.payload.begin(), r.payload.end());
    return w.bytes;
}
} // namespace tcu::mcu
