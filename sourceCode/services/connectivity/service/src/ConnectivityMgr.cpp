#include "ConnectivityMgr.h"
#include "CallerContext.h"
#include "ConnectivityInputMgr.h"
#include "ConnectivityState.h"
#include "HostIdentity.h"
#include "NetworkAdapter.h"
#include <atomic>
#include <condition_variable>
#include <map>
#include <mutex>
#include <optional>
namespace tcu::connectivity::service {
namespace {
constexpr support::Deadline ms = 1000000;
Status Reply(const CallContext& ctx, Error error = Error::Ok, const std::string& detail = {}) {
    return {error, detail, ctx.request_id};
}
} // namespace
class ConnectivityFixtureBridge final : public IConnectivityFixture {
  public:
    explicit ConnectivityFixtureBridge(const std::shared_ptr<ConnectivityMgr>& owner)
        : owner_(owner) {
    }
    Ack SetPath(const FixturePath& request) override {
        if (auto owner = owner_.lock())
            return owner->FixtureSetPath(request);
        return {Reply(request.ctx, Error::Stopping, "Owner unavailable")};
    }
    Ack CompleteRound(const FixtureRound& request) override {
        if (auto owner = owner_.lock())
            return owner->FixtureCompleteRound(request);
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
    std::weak_ptr<ConnectivityMgr> owner_;
};
struct ConnectivityMgr::Impl {
    struct Observer {
        std::string id, name, instance;
        ipc::EndpointId peer = 0;
        std::uint64_t initial = 0, delivered = 0;
        support::Deadline created = 0, pendingAt = 0, leaseUntil = 0;
        bool active = false;
        std::optional<NetworkSnapshot> latest;
    };
    ipc::rpc::Binder binder;
    ConnectivityState state;
    std::mutex mutex;
    std::condition_variable changed;
    std::map<std::string, Observer> observers;
    std::atomic<bool> stopping{false};
    std::thread notifier;
    std::thread io_thread;
    std::unique_ptr<INetworkAdapter> adapter;
    explicit Impl(ipc::rpc::Binder value)
        : binder(value), state(support::HostBootId(), support::Uuid()) {
    }
    void Start() {
        notifier = std::thread([this] { Notify(); });
        io_thread = std::thread([this] { IOWorker(); });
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
        if (io_thread.joinable())
            io_thread.join();
        if (notifier.joinable())
            notifier.join();
    }
    ~Impl() {
        Stop();
    }
    void IOWorker();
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
                    auto listener = binder.getService<ConnectivityListenerApi>(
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
        if (request.listener_name !=
            std::string(ConnectivityListenerApi::name) + "." + peer.instance) {
            result.status = Reply(request.ctx,
                                  Error::InvalidRequest,
                                  "Listener name must be bound to caller instance");
            return result;
        }
        try {
            const auto listener = binder.getService<ConnectivityListenerApi>(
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
std::shared_ptr<ConnectivityMgr> ConnectivityMgr::create(ipc::rpc::Binder binder) {
    auto owner = std::make_shared<ConnectivityMgr>(binder);
    binder.onDisconnect([weak = std::weak_ptr<ConnectivityMgr>(owner)](ipc::EndpointId peer) {
        if (auto owner = weak.lock())
            owner->input_mgr_->OnPeerDisconnected(peer);
    });
    owner->impl_->Start();
    return owner;
}
ConnectivityMgr::ConnectivityMgr(ipc::rpc::Binder binder)
    : impl_(std::make_unique<Impl>(binder)),
      input_mgr_(std::make_unique<ConnectivityInputMgr>(main_looper_, *this)),
      main_thread_([this] { main_looper_.loop(); }) {
}
ConnectivityMgr::~ConnectivityMgr() {
    Stop();
}
void ConnectivityMgr::Stop() {
    impl_->Stop();
    input_mgr_->Deactivate();
    main_looper_.quit();
    if (main_thread_.joinable())
        main_thread_.join();
}
void ConnectivityMgr::PublishFixture(unsigned short port) {
    impl_->binder.publish<ConnectivityFixtureApi>(
        port, std::make_shared<ConnectivityFixtureBridge>(shared_from_this()));
}
StatusResult ConnectivityMgr::GetNetworkStatus(const ReadRequest& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result = impl_->state.Read(request, ipccontext::CurrentCaller(), support::NowNs());
    impl_->changed.notify_all();
    return result;
}
Ack ConnectivityMgr::SetPreference(const PreferenceRequest& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result =
        impl_->state.PreferenceChange(request, ipccontext::CurrentCaller(), support::NowNs());
    impl_->changed.notify_all();
    return result;
}
OverrideResult ConnectivityMgr::SetTestOverride(const OverrideRequest& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result = impl_->state.SetOverride(request, ipccontext::CurrentCaller(), support::NowNs());
    impl_->changed.notify_all();
    return result;
}
OverrideResult ConnectivityMgr::ClearTestOverride(const OverrideRequest& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result =
        impl_->state.ClearOverride(request, ipccontext::CurrentCaller(), support::NowNs());
    impl_->changed.notify_all();
    return result;
}
OverrideResult ConnectivityMgr::GetOverrideResult(const OverrideQuery& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result =
        impl_->state.QueryOverride(request, ipccontext::CurrentCaller(), support::NowNs());
    impl_->changed.notify_all();
    return result;
}
Ack ConnectivityMgr::FixtureSetPath(const FixturePath& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result =
        impl_->state.FixtureSetPath(request, ipccontext::CurrentCaller(), support::NowNs());
    impl_->changed.notify_all();
    return result;
}
Ack ConnectivityMgr::FixtureCompleteRound(const FixtureRound& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result =
        impl_->state.FixtureCompleteRound(request, ipccontext::CurrentCaller(), support::NowNs());
    impl_->changed.notify_all();
    return result;
}
Ack ConnectivityMgr::FixtureResyncGate(const GateUpdate& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result =
        impl_->state.GateInput(request, ipccontext::CurrentCaller(), support::NowNs(), true);
    impl_->changed.notify_all();
    return result;
}
Ack ConnectivityMgr::FixturePushGate(const GateUpdate& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result =
        impl_->state.GateInput(request, ipccontext::CurrentCaller(), support::NowNs(), false);
    impl_->changed.notify_all();
    return result;
}
Ack ConnectivityMgr::FixtureGateDisconnected(const ReadRequest& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result =
        impl_->state.GateDisconnected(request, ipccontext::CurrentCaller(), support::NowNs());
    impl_->changed.notify_all();
    return result;
}
Observation ConnectivityMgr::ObservePathChange(const ObserveRequest& request) {
    return impl_->Observe(request, ipccontext::CurrentCaller());
}
Ack ConnectivityMgr::ActivateObservation(const ObservationControl& request) {
    return impl_->ObservationControlCall(request, ipccontext::CurrentCaller(), true);
}
Ack ConnectivityMgr::Unobserve(const ObservationControl& request) {
    return impl_->ObservationControlCall(request, ipccontext::CurrentCaller(), false);
}
ObservationHealth ConnectivityMgr::CheckObservation(const ObservationControl& request) {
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
void ConnectivityMgr::HandlePeerDisconnected(ipc::EndpointId peer) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    for (auto it = impl_->observers.begin(); it != impl_->observers.end();)
        if (!peer || it->second.peer == peer)
            it = impl_->observers.erase(it);
        else
            ++it;
    impl_->state.PeerDisconnected(peer, support::NowNs());
    impl_->changed.notify_all();
}
void ConnectivityMgr::Impl::IOWorker() {
    std::optional<RouteDecision> pendingDecision;
    support::Deadline nextRound = support::NowNs();
    std::uint64_t round = 0;
    try {
        adapter = MakeNetworkAdapter();
        {
            std::lock_guard<std::mutex> lock(mutex);
            state.BackendMode(adapter->IsLinux());
        }
        while (!stopping) {
            const auto now = support::NowNs();
            if (adapter->HasPending() && pendingDecision) {
                const auto outcome = adapter->Reconcile(now + 200 * ms, stopping);
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    state.RouteCompleted(*pendingDecision, outcome, support::NowNs());
                }
                if (!adapter->HasPending())
                    pendingDecision.reset();
            } else if (now >= nextRound) {
                const auto scheduled = nextRound;
                if (now - scheduled >= 500 * ms)
                    nextRound = now + 1000 * ms;
                else {
                    const auto inspection = adapter->Inspect(scheduled + 250 * ms, stopping);
                    NetworkSnapshot current;
                    {
                        std::lock_guard<std::mutex> lock(mutex);
                        state.Inspection(inspection, support::NowNs());
                        if (adapter->IsLinux()) {
                            state.ObservePath(inspection.wifi, support::NowNs());
                            state.ObservePath(inspection.cellular, support::NowNs());
                        }
                        current = state.Snapshot(support::NowNs());
                    }
                    if (adapter->IsLinux() && inspection.ready) {
                        const auto evidence = adapter->Probe(
                            scheduled, ++round, current.wifi, current.cellular, stopping);
                        std::lock_guard<std::mutex> lock(mutex);
                        for (const auto& result : evidence)
                            state.CompleteRound(result, support::NowNs());
                    }
                    nextRound = scheduled + 1000 * ms;
                }
            }
            std::optional<RouteDecision> decision;
            {
                std::lock_guard<std::mutex> lock(mutex);
                decision = state.NextRoute(support::NowNs());
            }
            if (decision && !stopping) {
                const auto outcome = adapter->Apply(*decision, stopping, [&] {
                    std::lock_guard<std::mutex> lock(mutex);
                    return state.DecisionCurrent(*decision, support::NowNs());
                });
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    state.RouteCompleted(*decision, outcome, support::NowNs());
                }
                if (adapter->HasPending())
                    pendingDecision = decision;
            }
            changed.notify_all();
            std::unique_lock<std::mutex> lock(mutex);
            changed.wait_for(lock, std::chrono::milliseconds(20), [&] { return stopping.load(); });
        }
    } catch (const std::exception&) {
        std::lock_guard<std::mutex> lock(mutex);
        NetworkInspection failed;
        failed.reason = "BACKEND_INITIALIZATION_FAILED";
        state.Inspection(failed, support::NowNs());
    }
}

} // namespace tcu::connectivity::service
