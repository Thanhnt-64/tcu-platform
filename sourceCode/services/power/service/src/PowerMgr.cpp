#include "PowerMgr.h"
#include "CallerContext.h"
#include "HostIdentity.h"
#include "PowerInputMgr.h"
#include "PowerState.h"
#include <atomic>
#include <condition_variable>
#include <map>
#include <mutex>
#include <optional>
namespace tcu::power::service {
namespace {
constexpr support::Deadline ms = 1000000;
Status Reply(const CallContext& ctx, Error error = Error::Ok, const std::string& detail = {}) {
    return {error, detail, ctx.request_id};
}
} // namespace
class PowerFixtureBridge final : public IPowerFixture {
  public:
    explicit PowerFixtureBridge(const std::shared_ptr<PowerMgr>& owner) : owner_(owner) {
    }
    Ack ResyncInput(const InputUpdate& request) override {
        if (auto owner = owner_.lock())
            return owner->FixtureResyncInput(request);
        return {Reply(request.ctx, Error::Stopping, "Owner unavailable")};
    }
    Ack PushInput(const InputUpdate& request) override {
        if (auto owner = owner_.lock())
            return owner->FixturePushInput(request);
        return {Reply(request.ctx, Error::Stopping, "Owner unavailable")};
    }
    Ack InputDisconnected(const ReadRequest& request) override {
        if (auto owner = owner_.lock())
            return owner->FixtureInputDisconnected(request);
        return {Reply(request.ctx, Error::Stopping, "Owner unavailable")};
    }
    Ack ResyncGate(const GateUpdate& request) override {
        if (auto owner = owner_.lock())
            return owner->FixtureResyncGate(request);
        return {Reply(request.ctx, Error::Stopping, "Owner unavailable")};
    }
    Ack PushGate(const GateUpdate& request) override {
        if (auto owner = owner_.lock())
            return owner->FixturePushGate(request);
        return {Reply(request.ctx, Error::Stopping, "Owner unavailable")};
    }
    Ack GateDisconnected(const ReadRequest& request) override {
        if (auto owner = owner_.lock())
            return owner->FixtureGateDisconnected(request);
        return {Reply(request.ctx, Error::Stopping, "Owner unavailable")};
    }

  private:
    std::weak_ptr<PowerMgr> owner_;
};
struct PowerMgr::Impl {
    struct Observer {
        std::string id, name, instance;
        ipc::EndpointId peer = 0;
        std::uint64_t initial = 0, delivered = 0;
        support::Deadline created = 0, pendingAt = 0, leaseUntil = 0;
        bool active = false;
        std::optional<PowerSnapshot> latest;
    };
    ipc::rpc::Binder binder;
    PowerState state;
    std::mutex mutex;
    std::condition_variable changed;
    std::map<std::string, Observer> observers;
    std::atomic<bool> stopping{false};
    std::thread notifier;
    explicit Impl(ipc::rpc::Binder value)
        : binder(value), state(support::HostBootId(), support::Uuid()) {
    }
    void Start() {
        notifier = std::thread([this] { Notify(); });
    }
    void Stop() {
        if (stopping.exchange(true))
            return;
        {
            std::lock_guard<std::mutex> lock(mutex);
            state.Stop(support::NowNs());
            observers.clear();
        }
        changed.notify_all();
        if (notifier.joinable())
            notifier.join();
    }
    ~Impl() {
        Stop();
    }
    void Notify() {
        std::uint64_t published = 0;
        while (!stopping) {
            std::unique_lock<std::mutex> lock(mutex);
            changed.wait_for(lock, std::chrono::milliseconds(10));
            if (stopping)
                break;
            const auto now = support::NowNs();
            auto current = state.Snapshot(now);
            const auto event = state.EventRevision();
            if (event != published) {
                for (auto& entry : observers) {
                    auto& observer = entry.second;
                    if (current.revision > observer.delivered) {
                        if (!observer.latest)
                            observer.pendingAt = now;
                        observer.latest = current;
                    }
                }
                published = event;
            }
            std::vector<Observer> work;
            for (auto it = observers.begin(); it != observers.end();) {
                auto& observer = it->second;
                if (now >= observer.leaseUntil ||
                    (!observer.active && now - observer.created >= 1000 * ms) ||
                    (observer.latest && now - observer.pendingAt >= 1000 * ms)) {
                    it = observers.erase(it);
                    continue;
                }
                if (observer.active && observer.latest) {
                    work.push_back(observer);
                    observer.latest.reset();
                }
                ++it;
            }
            lock.unlock();
            for (const auto& observer : work) {
                bool delivered = false;
                try {
                    Change event;
                    event.ctx = {support::Uuid(), support::NowNs() + 50 * ms, 1};
                    event.subscription_id = observer.id;
                    event.valid_until = support::NowNs() + 1000 * ms;
                    event.snapshot = *observer.latest;
                    auto listener = binder.getService<PowerListenerApi>(
                        observer.name, support::Remaining(event.ctx.call_deadline));
                    if (listener.Endpoint() == observer.peer) {
                        const auto reply = listener.OnChanged(event);
                        delivered = reply.status.error == Error::Ok;
                    }
                } catch (const std::exception&) { /* Slow/broken observers never block ingress. */
                }
                std::lock_guard<std::mutex> update(mutex);
                const auto found = observers.find(observer.id);
                if (found == observers.end())
                    continue;
                if (delivered) {
                    found->second.delivered = observer.latest->revision;
                    found->second.leaseUntil = support::NowNs() + 1000 * ms;
                } else
                    observers.erase(found);
            }
        }
    }
    Observation Observe(const ObserveRequest& request, const ipccontext::Peer& peer) {
        Observation result;
        result.status = CheckCall(request.ctx, peer, support::NowNs());
        if (result.status.error != Error::Ok)
            return result;
        if (request.listener_name != std::string(PowerListenerApi::name) + "." + peer.instance) {
            result.status = Reply(request.ctx,
                                  Error::InvalidRequest,
                                  "Listener name must be bound to caller instance");
            return result;
        }
        try {
            const auto listener = binder.getService<PowerListenerApi>(
                request.listener_name, support::Remaining(request.ctx.call_deadline));
            if (listener.Endpoint() != peer.endpoint) {
                result.status = Reply(request.ctx,
                                      Error::AuthDenied,
                                      "Listener must belong to the calling native endpoint");
                return result;
            }
        } catch (const std::exception&) {
            result.status =
                Reply(request.ctx, Error::DependencyUnavailable, "Listener endpoint unavailable");
            return result;
        }
        std::lock_guard<std::mutex> lock(mutex);
        if (stopping) {
            result.status = Reply(request.ctx, Error::Stopping, "Service stopping");
            return result;
        }
        if (observers.size() >= 8) {
            result.status = Reply(
                request.ctx, Error::ResourceExhausted, "Eight observer slots already allocated");
            return result;
        }
        if (support::NowNs() >= request.ctx.call_deadline) {
            result.status =
                Reply(request.ctx, Error::AdmissionExpired, "Initial handshake deadline elapsed");
            return result;
        }
        result.snapshot = state.Snapshot(support::NowNs());
        result.subscription_id = support::Uuid();
        Observer slot;
        slot.id = result.subscription_id;
        slot.name = request.listener_name;
        slot.instance = peer.instance;
        slot.peer = peer.endpoint;
        slot.initial = slot.delivered = result.snapshot.revision;
        slot.created = support::NowNs();
        slot.leaseUntil = slot.created + 1000 * ms;
        result.valid_until = slot.leaseUntil;
        // The initial snapshot and successor slot share this publication lock.
        observers.emplace(slot.id, std::move(slot));
        return result;
    }
    Ack ObservationControlCall(const ObservationControl& request,
                               const ipccontext::Peer& peer,
                               bool activate) {
        auto status = CheckCall(request.ctx, peer, support::NowNs());
        if (status.error != Error::Ok)
            return {status};
        std::lock_guard<std::mutex> lock(mutex);
        const auto found = observers.find(request.subscription_id);
        if (found == observers.end())
            return {Reply(request.ctx, Error::ResyncRequired, "Subscription closed; resync")};
        auto& observer = found->second;
        if (observer.peer != peer.endpoint || observer.instance != peer.instance)
            return {Reply(request.ctx, Error::AuthDenied, "Foreign subscription")};
        if (!activate) {
            observers.erase(found);
            return {status};
        }
        if (request.initial_revision != observer.initial ||
            (!observer.active && support::NowNs() - observer.created >= 1000 * ms)) {
            observers.erase(found);
            return {Reply(request.ctx, Error::ResyncRequired, "Initial fence expired/mismatched")};
        }
        // Activate is sent only after the caller received the initial RPC reply.
        observer.active = true;
        observer.leaseUntil = support::NowNs() + 1000 * ms;
        changed.notify_all();
        return {status};
    }
};
std::shared_ptr<PowerMgr> PowerMgr::create(ipc::rpc::Binder binder) {
    auto owner = std::make_shared<PowerMgr>(binder);
    binder.onDisconnect([weak = std::weak_ptr<PowerMgr>(owner)](ipc::EndpointId peer) {
        if (auto owner = weak.lock())
            owner->input_mgr_->OnPeerDisconnected(peer);
    });
    owner->impl_->Start();
    return owner;
}
PowerMgr::PowerMgr(ipc::rpc::Binder binder)
    : impl_(std::make_unique<Impl>(binder)),
      input_mgr_(std::make_unique<PowerInputMgr>(main_looper_, *this)),
      main_thread_([this] { main_looper_.loop(); }) {
}
PowerMgr::~PowerMgr() {
    Stop();
}
void PowerMgr::Stop() {
    impl_->Stop();
    input_mgr_->Deactivate();
    main_looper_.quit();
    if (main_thread_.joinable())
        main_thread_.join();
}
void PowerMgr::PublishFixture(unsigned short port) {
    impl_->binder.publish<PowerFixtureApi>(
        port, std::make_shared<PowerFixtureBridge>(shared_from_this()));
}
ContextResult PowerMgr::GetPowerContext(const ReadRequest& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result = impl_->state.Read(request, ipccontext::CurrentCaller(), support::NowNs());
    impl_->changed.notify_all();
    return result;
}
HoldsResult PowerMgr::ListHolds(const ReadRequest& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result = impl_->state.List(request, ipccontext::CurrentCaller(), support::NowNs());
    impl_->changed.notify_all();
    return result;
}
HoldResult PowerMgr::AcquireHold(const HoldRequest& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result = impl_->state.Acquire(request, ipccontext::CurrentCaller(), support::NowNs());
    impl_->changed.notify_all();
    return result;
}
HoldResult PowerMgr::RenewHold(const HoldRequest& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result = impl_->state.Renew(request, ipccontext::CurrentCaller(), support::NowNs());
    impl_->changed.notify_all();
    return result;
}
HoldResult PowerMgr::ReleaseHold(const HoldRequest& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result = impl_->state.Release(request, ipccontext::CurrentCaller(), support::NowNs());
    impl_->changed.notify_all();
    return result;
}
Ack PowerMgr::FixtureResyncInput(const InputUpdate& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result = impl_->state.Input(request, ipccontext::CurrentCaller(), support::NowNs(), true);
    impl_->changed.notify_all();
    return result;
}
Ack PowerMgr::FixturePushInput(const InputUpdate& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result = impl_->state.Input(request, ipccontext::CurrentCaller(), support::NowNs(), false);
    impl_->changed.notify_all();
    return result;
}
Ack PowerMgr::FixtureInputDisconnected(const ReadRequest& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result =
        impl_->state.DisconnectInput(request, ipccontext::CurrentCaller(), support::NowNs(), false);
    impl_->changed.notify_all();
    return result;
}
Ack PowerMgr::FixtureResyncGate(const GateUpdate& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result =
        impl_->state.GateInput(request, ipccontext::CurrentCaller(), support::NowNs(), true);
    impl_->changed.notify_all();
    return result;
}
Ack PowerMgr::FixturePushGate(const GateUpdate& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result =
        impl_->state.GateInput(request, ipccontext::CurrentCaller(), support::NowNs(), false);
    impl_->changed.notify_all();
    return result;
}
Ack PowerMgr::FixtureGateDisconnected(const ReadRequest& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result =
        impl_->state.DisconnectInput(request, ipccontext::CurrentCaller(), support::NowNs(), true);
    impl_->changed.notify_all();
    return result;
}
Observation PowerMgr::ObservePowerContext(const ObserveRequest& request) {
    return impl_->Observe(request, ipccontext::CurrentCaller());
}
Ack PowerMgr::ActivateObservation(const ObservationControl& request) {
    return impl_->ObservationControlCall(request, ipccontext::CurrentCaller(), true);
}
Ack PowerMgr::Unobserve(const ObservationControl& request) {
    return impl_->ObservationControlCall(request, ipccontext::CurrentCaller(), false);
}
ObservationHealth PowerMgr::CheckObservation(const ObservationControl& request) {
    const auto peer = ipccontext::CurrentCaller();
    auto status = CheckCall(request.ctx, peer, support::NowNs());
    if (status.error != Error::Ok)
        return {status, 0, 0};
    std::lock_guard<std::mutex> lock(impl_->mutex);
    const auto found = impl_->observers.find(request.subscription_id);
    if (found == impl_->observers.end())
        return {Reply(request.ctx, Error::ResyncRequired, "Subscription closed; resync"), 0, 0};
    auto& observer = found->second;
    if (observer.peer != peer.endpoint || observer.instance != peer.instance)
        return {Reply(request.ctx, Error::AuthDenied, "Foreign subscription"), 0, 0};
    const auto now = support::NowNs();
    if (!observer.active || now >= observer.leaseUntil ||
        (observer.latest && now - observer.pendingAt >= 1000 * ms)) {
        impl_->observers.erase(found);
        return {Reply(request.ctx, Error::ResyncRequired, "Subscription continuity lost"), 0, 0};
    }
    observer.leaseUntil = now + 1000 * ms;
    return {status, observer.leaseUntil, observer.delivered};
}
void PowerMgr::HandlePeerDisconnected(ipc::EndpointId peer) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    for (auto it = impl_->observers.begin(); it != impl_->observers.end();)
        if (!peer || it->second.peer == peer)
            it = impl_->observers.erase(it);
        else
            ++it;
    impl_->state.PeerDisconnected(peer, support::NowNs());
    impl_->changed.notify_all();
}
} // namespace tcu::power::service
