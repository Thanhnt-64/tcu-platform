#pragma once
#include "IMCUMgr.h"
#include <memory>
namespace tcu::mcu::service {
class MCUMgr final : public IMCUMgr {
  public:
    explicit MCUMgr(ipc::rpc::Binder binder);
    static std::shared_ptr<MCUMgr> create(ipc::rpc::Binder binder);
    ~MCUMgr() override;
    void Stop();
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

  private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
};
} // namespace tcu::mcu::service
