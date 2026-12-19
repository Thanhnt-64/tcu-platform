#include "VehicleDataMgr.h"
#include "BinderAuth.h"
#include "HostIdentity.h"
#include "VehicleDataInputMgr.h"
#include "VehicleDataState.h"
#include "services/power/interface/IPowerMgr.h"
#include <atomic>
#include <condition_variable>
#include <map>
#include <mutex>
#include <optional>
namespace tcu::vehicle::service {
namespace {
constexpr support::Deadline ms = 1000000;
Status Reply(const CallContext& ctx, Error error = Error::Ok, const std::string& detail = {}) {
    return {error, detail, ctx.request_id};
}
} // namespace
class VehicleDataFixtureBridge final : public IVehicleDataFixture {
  public:
    explicit VehicleDataFixtureBridge(const std::shared_ptr<VehicleDataMgr>& owner)
        : owner_(owner) {
    }
    Ack SetSource(const SourceUpdate& request) override {
        if (auto owner = owner_.lock())
            return owner->FixtureSetSource(request);
        return {Reply(request.ctx, Error::Stopping, "Owner unavailable")};
    }
    Ack InjectFrame(const FrameRequest& request) override {
        if (auto owner = owner_.lock())
            return owner->FixtureInjectFrame(request);
        return {Reply(request.ctx, Error::Stopping, "Owner unavailable")};
    }

  private:
    std::weak_ptr<VehicleDataMgr> owner_;
};
struct VehicleDataMgr::Impl {
    struct Observer {
        std::string id, name, instance;
        ipc::EndpointId peer = 0;
        std::uint64_t initial = 0, delivered = 0;
        support::Deadline created = 0, pendingAt = 0, leaseUntil = 0;
        bool active = false;
        std::optional<VehicleSnapshot> latest;
    };
    ipc::rpc::Binder binder;
    VehicleDataState state;
    std::mutex mutex;
    std::condition_variable changed;
    std::map<std::string, Observer> observers;
    std::atomic<bool> stopping{false};
    std::thread notifier;
    std::thread io_thread;
    bool refreshInFlight = false;
    support::Deadline nextPowerRefresh = 0, lastBoundaryAttempt = 0;
    ipc::EndpointId powerPeer = 0;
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
    void RefreshPower(bool background);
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
                    auto listener = binder.getService<VehicleDataListenerApi>(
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
    Observation Observe(const ObserveRequest& request, const security::Peer& peer) {
        Observation result;
        result.status = CheckCall(request.ctx, peer, support::NowNs());
        if (result.status.error != Error::Ok)
            return result;
        if (request.listener_name !=
            std::string(VehicleDataListenerApi::name) + "." + peer.instance) {
            result.status = Reply(request.ctx,
                                  Error::InvalidRequest,
                                  "Listener name must be bound to caller instance");
            return result;
        }
        try {
            const auto listener = binder.getService<VehicleDataListenerApi>(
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
                               const security::Peer& peer,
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
std::shared_ptr<VehicleDataMgr> VehicleDataMgr::create(ipc::rpc::Binder binder) {
    (void)security::InstanceId();
    auto owner = std::make_shared<VehicleDataMgr>(binder);
    binder.onDisconnect([weak = std::weak_ptr<VehicleDataMgr>(owner)](ipc::EndpointId peer) {
        if (auto owner = weak.lock())
            owner->input_mgr_->OnPeerDisconnected(peer);
    });
    owner->impl_->Start();
    return owner;
}
VehicleDataMgr::VehicleDataMgr(ipc::rpc::Binder binder)
    : impl_(std::make_unique<Impl>(binder)),
      input_mgr_(std::make_unique<VehicleDataInputMgr>(main_looper_, *this)),
      main_thread_([this] { main_looper_.loop(); }) {
}
VehicleDataMgr::~VehicleDataMgr() {
    Stop();
}
void VehicleDataMgr::Stop() {
    impl_->Stop();
    input_mgr_->Deactivate();
    main_looper_.quit();
    if (main_thread_.joinable())
        main_thread_.join();
}
void VehicleDataMgr::PublishFixture(unsigned short port) {
    impl_->binder.publish<VehicleDataFixtureApi>(
        port, std::make_shared<VehicleDataFixtureBridge>(shared_from_this()));
}
SnapshotResult VehicleDataMgr::ReadSnapshot(const ReadRequest& request) {
    impl_->RefreshPower(false);
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result = impl_->state.Read(request, security::CurrentCaller(), support::NowNs());
    impl_->changed.notify_all();
    return result;
}
SignalResult VehicleDataMgr::ReadSignal(const SignalRequest& request) {
    impl_->RefreshPower(false);
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result = impl_->state.Signal(request, security::CurrentCaller(), support::NowNs());
    impl_->changed.notify_all();
    return result;
}
SnapshotResult VehicleDataMgr::GetStatus(const ReadRequest& request) {
    impl_->RefreshPower(false);
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result = impl_->state.Read(request, security::CurrentCaller(), support::NowNs());
    impl_->changed.notify_all();
    return result;
}
Ack VehicleDataMgr::FixtureSetSource(const SourceUpdate& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result = impl_->state.Source(request, security::CurrentCaller(), support::NowNs());
    impl_->changed.notify_all();
    return result;
}
Ack VehicleDataMgr::FixtureInjectFrame(const FrameRequest& request) {
    const auto ingress = support::NowNs();
    const auto peer = security::CurrentCaller();
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto result = impl_->state.Frame(request, peer, ingress, support::NowNs());
    impl_->changed.notify_all();
    return result;
}
Observation VehicleDataMgr::ObserveState(const ObserveRequest& request) {
    impl_->RefreshPower(false);
    return impl_->Observe(request, security::CurrentCaller());
}
Ack VehicleDataMgr::ActivateObservation(const ObservationControl& request) {
    return impl_->ObservationControlCall(request, security::CurrentCaller(), true);
}
Ack VehicleDataMgr::Unobserve(const ObservationControl& request) {
    return impl_->ObservationControlCall(request, security::CurrentCaller(), false);
}
ObservationHealth VehicleDataMgr::CheckObservation(const ObservationControl& request) {
    const auto peer = security::CurrentCaller();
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
void VehicleDataMgr::HandlePeerDisconnected(ipc::EndpointId peer) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    for (auto it = impl_->observers.begin(); it != impl_->observers.end();)
        if (!peer || it->second.peer == peer)
            it = impl_->observers.erase(it);
        else
            ++it;
    impl_->state.PeerDisconnected(peer, support::NowNs());
    if (!peer || peer == impl_->powerPeer)
        impl_->state.PowerUnavailable("DEPENDENCY_DISCONNECTED", support::NowNs());
    impl_->changed.notify_all();
}
void VehicleDataMgr::Impl::RefreshPower(bool background) {
    support::Deadline deadline;
    {
        std::lock_guard<std::mutex> lock(mutex);
        const auto now = support::NowNs();
        if (stopping || refreshInFlight)
            return;
        const auto snapshot = state.Snapshot(now);
        const auto boundary = snapshot.ignition.cache_valid_until.value_or(0);
        const bool boundaryDue = boundary && now >= boundary && boundary != lastBoundaryAttempt;
        if (background && now < nextPowerRefresh && !boundaryDue)
            return;
        if (!background &&
            (!state.NeedsPowerRefresh(now) || (now < nextPowerRefresh && !boundaryDue)))
            return;
        refreshInFlight = true;
        nextPowerRefresh = now + 500 * ms;
        if (boundaryDue)
            lastBoundaryAttempt = boundary;
        deadline = now + 50 * ms;
    }
    std::optional<tcu::power::PowerSnapshot> current;
    ipc::EndpointId endpoint = 0;
    try {
        auto power = binder.getService<tcu::power::PowerMgrApi>(tcu::power::PowerMgrApi::name,
                                                                support::Remaining(deadline));
        endpoint = power.Endpoint();
        tcu::power::ReadRequest request;
        request.ctx = {support::Uuid(), deadline, 1};
        const auto reply = power.GetPowerContext(request);
        if (reply.status.error == tcu::power::Error::Ok)
            current = reply.snapshot;
    } catch (const std::exception&) { /* Local reads remain available without Power. */
    }
    {
        std::lock_guard<std::mutex> lock(mutex);
        refreshInFlight = false;
        if (stopping)
            return;
        if (current) {
            powerPeer = endpoint;
            state.AcceptPower(*current, support::NowNs());
        } else
            state.PowerUnavailable("DEPENDENCY_UNAVAILABLE", support::NowNs());
    }
    changed.notify_all();
}
void VehicleDataMgr::Impl::IOWorker() {
    while (!stopping) {
        RefreshPower(true);
        std::unique_lock<std::mutex> lock(mutex);
        changed.wait_for(lock, std::chrono::milliseconds(20), [&] { return stopping.load(); });
    }
}

} // namespace tcu::vehicle::service
