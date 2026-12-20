#pragma once

#include "Binder.h"
#include "DisconnectHandler.h"
#include "IADAMgr.h"
#include "PeerListener.h"
#include <atomic>
#include <condition_variable>
#include <list>
#include <memory>
#include <mutex>
#include <thread>

namespace tcu::ada::service {
class DiagnosticTransaction;

class ADAMgr final : public IADAMgr {
  public:
    static std::shared_ptr<ADAMgr> create(ipc::rpc::Binder binder);
    explicit ADAMgr(ipc::rpc::Binder binder);
    ~ADAMgr() override;

    Result Execute(const Request& request) override;
    Stats GetStats(const StatsRequest& request) override;
    void Stop();

  private:
    friend class DisconnectHandler;
    void onPeerDisconnected(ipc::EndpointId peer);

    struct Pending {
        ipc::EndpointId peer;
        std::string id;
        bool disconnected = false;
    };

    ipc::rpc::Binder binder_;
    Looper looper_;
    DisconnectHandler disconnectHandler_{looper_, *this};
    std::shared_ptr<PeerListener> listener_ = std::make_shared<PeerListener>(disconnectHandler_);

    std::mutex mutex_;
    std::condition_variable changed_;
    std::list<Pending> queue_;
    std::shared_ptr<DiagnosticTransaction> active_;
    std::atomic<std::uint64_t> dispatched_{0};
    bool stopping_ = false;
    std::thread worker_;
};
} // namespace tcu::ada::service
