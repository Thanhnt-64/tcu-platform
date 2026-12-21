#pragma once

#include "Binder.h"
#include "Types.h"

namespace tcu::mcu {
enum class Operation : ipc::OperationId {
    GetCapabilities = 1,
    GetNetworkState = 2,
    AcquireNetwork = 3,
    RenewNetwork = 4,
    ReleaseNetwork = 5,
    BeginTransfer = 6,
    ReadChunk = 7,
    AckRecords = 8,
    GetTransfer = 9,
    CloseTransfer = 10,
    CancelTransfer = 11,
    SendMaintenance = 12,
    GetStats = 13,
    ConfigureFaults = 14,
};
class IMCUMgr {
  public:
    virtual ~IMCUMgr() = default;
    virtual Reply<CapabilitiesResult> GetCapabilities(const McuCall&, const EmptyArgs&) = 0;
    virtual Reply<NetworkStateResult> GetNetworkState(const McuCall&,
                                                      const GetNetworkStateArgs&) = 0;
    virtual Reply<LeaseResult> AcquireNetwork(const McuCall&, const AcquireNetworkArgs&) = 0;
    virtual Reply<LeaseResult> RenewNetwork(const McuCall&, const RenewNetworkArgs&) = 0;
    virtual Reply<ReleaseNetworkResult> ReleaseNetwork(const McuCall&,
                                                       const ReleaseNetworkArgs&) = 0;
    virtual Reply<TransferResult> BeginTransfer(const McuCall&, const BeginTransferArgs&) = 0;
    virtual Reply<ReadChunkResult> ReadChunk(const McuCall&, const ReadChunkArgs&) = 0;
    virtual Reply<AckRecordsResult> AckRecords(const McuCall&, const AckRecordsArgs&) = 0;
    virtual Reply<TransferResult> GetTransfer(const McuCall&, const TransferSelector&) = 0;
    virtual Reply<TransferResult> CloseTransfer(const McuCall&, const TransferSelector&) = 0;
    virtual Reply<TransferResult> CancelTransfer(const McuCall&, const TransferSelector&) = 0;
    virtual Reply<MaintenanceResult> SendMaintenance(const McuCall&,
                                                     const SendMaintenanceArgs&) = 0;
    virtual Reply<StatsResult> GetStats(const McuCall&, const EmptyArgs&) = 0;
    virtual Reply<ConfigureFaultsResult> ConfigureFaults(const McuCall&, const FaultSettings&) = 0;
};
class MCUProxy final : public ipc::rpc::ServiceProxy<IMCUMgr> {
  public:
    using ServiceProxy::ServiceProxy;
    Reply<CapabilitiesResult> GetCapabilities(const McuCall&, const EmptyArgs&) override;
    Reply<NetworkStateResult> GetNetworkState(const McuCall&, const GetNetworkStateArgs&) override;
    Reply<LeaseResult> AcquireNetwork(const McuCall&, const AcquireNetworkArgs&) override;
    Reply<LeaseResult> RenewNetwork(const McuCall&, const RenewNetworkArgs&) override;
    Reply<ReleaseNetworkResult> ReleaseNetwork(const McuCall&, const ReleaseNetworkArgs&) override;
    Reply<TransferResult> BeginTransfer(const McuCall&, const BeginTransferArgs&) override;
    Reply<ReadChunkResult> ReadChunk(const McuCall&, const ReadChunkArgs&) override;
    Reply<AckRecordsResult> AckRecords(const McuCall&, const AckRecordsArgs&) override;
    Reply<TransferResult> GetTransfer(const McuCall&, const TransferSelector&) override;
    Reply<TransferResult> CloseTransfer(const McuCall&, const TransferSelector&) override;
    Reply<TransferResult> CancelTransfer(const McuCall&, const TransferSelector&) override;
    Reply<MaintenanceResult> SendMaintenance(const McuCall&, const SendMaintenanceArgs&) override;
    Reply<StatsResult> GetStats(const McuCall&, const EmptyArgs&) override;
    Reply<ConfigureFaultsResult> ConfigureFaults(const McuCall&, const FaultSettings&) override;
};
class MCUStub final : public ipc::rpc::ServiceStub<IMCUMgr> {
  public:
    using ServiceStub::ServiceStub;

  private:
    ipc::rpc::Reply onTransact(ipc::OperationId, const ipc::Bytes&) override;
};
struct MCUApi {
    static constexpr ipc::ServiceId id = 0x1201;
    static constexpr const char* name = "tcu.mcu";
    using Interface = IMCUMgr;
    using Proxy = MCUProxy;
    using Stub = MCUStub;
};
} // namespace tcu::mcu
