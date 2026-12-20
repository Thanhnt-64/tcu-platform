#define IPC_LOG_CLASS "ADAMgr"
#include "ADAMgr.h"
#include "DiagnosticTransaction.h"
#include "Log.h"
#include "RequestPlan.h"
#include <algorithm>
#include <chrono>

namespace tcu::ada::service {
namespace {
constexpr std::size_t maxWaiting = 8;
constexpr timing::Deadline maxLifetime = 15000000000;
} // namespace

std::shared_ptr<ADAMgr> ADAMgr::create(ipc::rpc::Binder binder) {
    auto service = std::make_shared<ADAMgr>(binder);
    binder.onDisconnect(
        [weak = std::weak_ptr<PeerListener>(service->listener_)](ipc::EndpointId peer) {
            if (auto listener = weak.lock())
                listener->onDisconnected(peer);
        });
    return service;
}

ADAMgr::ADAMgr(ipc::rpc::Binder binder) : binder_(binder), worker_([this] { looper_.loop(); }) {
}

ADAMgr::~ADAMgr() {
    Stop();
}

Result ADAMgr::Execute(const Request& request) {
    const auto peer = ipc::rpc::Binder::callingPeer();
    RequestPlan plan;
    try {
        plan = resolveRequest(request);
    } catch (const Failure& error) {
        return resultFor(request.request_id, error.code, error.what());
    }

    const auto& id = request.request_id;
    const auto now = timing::NowNs();
    if (request.call_deadline <= now)
        return resultFor(
            id, Error::ResponseTimeout, "Tester deadline already expired; no dispatch");
    if (request.call_deadline - now > maxLifetime)
        return resultFor(id, Error::InvalidRequest, "Request lifetime is limited to 15 seconds");
    const auto workEnd = request.call_deadline - DiagnosticTransaction::cleanupReserve;
    if (workEnd <= now)
        return resultFor(
            id, Error::ResponseTimeout, "Insufficient budget for execution and cleanup");

    std::unique_lock<std::mutex> lock(mutex_);
    if (stopping_)
        return resultFor(id, Error::Cancelled, "ADA is stopping");
    const bool duplicate = (active_ && active_->owner == peer && active_->requestId == id) ||
        std::any_of(queue_.begin(), queue_.end(), [&](const Pending& pending) {
                               return pending.peer == peer && pending.id == id;
                           });
    if (duplicate)
        return resultFor(id, Error::RequestIdConflict, "Request identity already queued or active");
    if (queue_.size() + (active_ ? 1 : 0) >= maxWaiting + 1)
        return resultFor(id, Error::QueueFull, "ADA waiting queue is full");

    auto transaction = std::make_shared<DiagnosticTransaction>(binder_, peer, id);
    // Each waiting Binder worker owns its list entry until admitted or cancelled.
    const auto pending = queue_.insert(queue_.end(), Pending{peer, id});
    const auto until = std::chrono::steady_clock::time_point(std::chrono::nanoseconds(workEnd));
    const bool ready = changed_.wait_until(lock, until, [&] {
        return stopping_ || pending->disconnected || (!active_ && queue_.begin() == pending);
    });
    const bool cancelled = stopping_ || pending->disconnected;
    queue_.erase(pending);
    if (!ready || cancelled) {
        lock.unlock();
        changed_.notify_all();
        return resultFor(
            id, cancelled ? Error::Cancelled : Error::QueueTimeout, "No dispatch while queued");
    }
    active_ = transaction;
    lock.unlock();

    IPC_LOG_INFO("Started request_id=" << id << " target=" << request.target);
    Result result;
    try {
        result = transaction->run(plan, request.call_deadline, dispatched_);
    } catch (...) {
        result = resultFor(id, Error::RemoteError, "Unhandled diagnostic execution failure");
    }
    lock.lock();
    active_.reset();
    lock.unlock();
    changed_.notify_all();
    IPC_LOG_INFO("Completed request_id=" << id << " error=" << ToString(result.error)
                                         << " responses=" << result.responses.size());
    return result;
}

Stats ADAMgr::GetStats(const StatsRequest&) {
    std::lock_guard<std::mutex> lock(mutex_);
    return {Error::Ok, bool(active_), static_cast<std::uint32_t>(queue_.size()), dispatched_};
}

void ADAMgr::onPeerDisconnected(ipc::EndpointId peer) {
    std::shared_ptr<DiagnosticTransaction> lost;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& pending : queue_)
            if (!peer || pending.peer == peer)
                pending.disconnected = true;
        if (active_ && (!peer || active_->owner == peer))
            lost = active_;
    }
    changed_.notify_all();
    if (lost)
        lost->cancel();
}

void ADAMgr::Stop() {
    const auto stopEnd = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    std::unique_lock<std::mutex> lock(mutex_);
    if (stopping_)
        return;
    stopping_ = true;
    auto current = active_;
    lock.unlock();

    listener_->deactivate();
    changed_.notify_all();
    if (current)
        current->cancel();
    looper_.quit();
    worker_.join();

    lock.lock();
    changed_.wait_until(lock, stopEnd, [this] { return !active_; });
}
} // namespace tcu::ada::service
