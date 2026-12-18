#pragma once
#include "CanTransport.h"
#include <memory>
#include <sys/types.h>

namespace tcu::mcu::service {
// Private injectable platform boundary. The default implementation calls Linux
// sockets; focused tests emulate only this boundary and never claim kernel proof.
class KernelSocketIo {
  public:
    virtual ~KernelSocketIo() = default;
    virtual int Socket(int domain, int type, int protocol) = 0;
    virtual int SetOption(int fd, int level, int option, const void*, unsigned size) = 0;
    virtual int GetOption(int fd, int level, int option, void*, unsigned& size) = 0;
    virtual int Bind(int fd, const void* address, unsigned size) = 0;
    virtual ssize_t Send(int fd, const void*, std::size_t, int flags) = 0;
    virtual ssize_t Receive(int fd, void*, std::size_t, int& message_flags) = 0;
    virtual void Close(int fd) = 0;
    virtual unsigned InterfaceIndex(const std::string& name) = 0;
    virtual unsigned MaximumPduAllocation() = 0;
};

class KernelCanTransport final : public ICanTransport {
  public:
    explicit KernelCanTransport(Receive receive, std::shared_ptr<KernelSocketIo> io = {});
    ~KernelCanTransport() override;
    bool Ready() override;
    std::string CapabilityDetail() const override;
    TransportResult Arm(std::vector<CanSource>) override;
    void Disarm() override;
    TransportResult Transmit(std::uint16_t bus,
                             std::uint16_t tx,
                             std::uint16_t rx,
                             const Payload&,
                             std::uint64_t deadline_ns,
                             const std::atomic<bool>& cancel) override;
    bool Quiescent() const override;
    std::uint64_t LastActivityNs() const override;
    std::uint64_t TxFrames() const override;
    std::uint64_t RxFrames() const override;
    std::uint64_t UnknownFrames() const override;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::mcu::service
