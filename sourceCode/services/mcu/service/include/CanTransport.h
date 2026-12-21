#pragma once
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace tcu::mcu::service {
using Payload = std::vector<std::uint8_t>;
struct CanSource {
    std::uint16_t bus;
    std::uint16_t responder;
    std::uint16_t tx;
    std::uint16_t rx;
    std::uint64_t generation = 0;
};
struct TransportResult {
    unsigned code = 0;
    std::uint64_t completed_ns = 0;
    std::string detail;
};
class ICanTransport {
  public:
    using Receive = std::function<void(CanSource, Payload, unsigned, std::uint64_t)>;
    virtual ~ICanTransport() = default;
    virtual bool Ready() = 0;
    virtual std::string CapabilityDetail() const = 0;
    virtual TransportResult Arm(std::vector<CanSource>) = 0;
    virtual void Disarm() = 0;
    virtual TransportResult Transmit(std::uint16_t,
                                     std::uint16_t,
                                     std::uint16_t,
                                     const Payload&,
                                     std::uint64_t,
                                     const std::atomic<bool>&) = 0;
    virtual bool Quiescent() const = 0;
    virtual std::uint64_t LastActivityNs() const = 0;
    virtual std::uint64_t TxFrames() const = 0;
    virtual std::uint64_t RxFrames() const = 0;
    virtual std::uint64_t UnknownFrames() const = 0;
};
class CanTransport final : public ICanTransport {
  public:
    using Receive = std::function<void(CanSource, Payload, unsigned, std::uint64_t)>;
    CanTransport(unsigned ecu_port, Receive receive);
    ~CanTransport() override;
    bool Ready() override;
    std::string CapabilityDetail() const override {
        return "Userspace simulated CAN frame bus";
    }
    bool Quiescent() const override {
        return transmitting_.load() == 0;
    }
    TransportResult Arm(std::vector<CanSource> sources) override;
    void Disarm() override;
    TransportResult Transmit(std::uint16_t bus,
                             std::uint16_t tx,
                             std::uint16_t rx,
                             const Payload&,
                             std::uint64_t deadline_ns,
                             const std::atomic<bool>& cancel) override;
    std::uint64_t LastActivityNs() const override {
        return last_activity_.load();
    }
    std::uint64_t TxFrames() const override {
        return tx_frames_.load();
    }
    std::uint64_t RxFrames() const override {
        return rx_frames_.load();
    }
    std::uint64_t UnknownFrames() const override {
        return unknown_.load();
    }

  private:
    struct Rx {
        Payload bytes;
        std::size_t total = 0;
        unsigned next = 1, block = 0;
        std::uint64_t due = 0, absolute = 0;
    };
    struct Fc {
        bool present = false;
        unsigned status = 0, bs = 0, stmin = 0;
    };
    TransportResult Frame(std::uint16_t bus,
                          std::uint16_t id,
                          const std::array<std::uint8_t, 8>&,
                          std::uint64_t deadline,
                          const std::atomic<bool>& cancel,
                          unsigned kind = 1);
    bool WaitFc(std::pair<unsigned, unsigned> key,
                std::uint64_t deadline,
                const std::atomic<bool>& cancel,
                Fc&);
    void Run();
    void Process(std::uint16_t bus, std::uint16_t id, const std::array<std::uint8_t, 8>&);
    int socket_ = -1;
    unsigned ecu_port_;
    Receive receive_;
    std::atomic<bool> stop_{false};
    std::atomic<unsigned> transmitting_{0};
    std::atomic<std::uint64_t> last_activity_{0}, tx_frames_{0}, rx_frames_{0}, unknown_{0};
    std::thread reader_;
    std::mutex mutex_, tx_mutex_;
    std::condition_variable changed_;
    std::map<std::pair<unsigned, unsigned>, CanSource> sources_;
    std::map<std::pair<unsigned, unsigned>, Rx> receivers_;
    std::map<std::pair<unsigned, unsigned>, Fc> flow_;
    std::map<std::uint32_t, bool> acks_;
    std::uint32_t next_frame_ = 1;
};
std::uint64_t MonoNs();
} // namespace tcu::mcu::service
