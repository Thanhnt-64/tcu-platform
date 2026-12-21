#pragma once
#include "IConnectivityMgr.h"
#include "services/Deadline.h"
#include <atomic>
#include <functional>
#include <memory>
namespace tcu::connectivity::service {
struct PathObservation {
    Path path = Path::Unknown;
    bool link_up = false, address_ready = false, route_ready = false;
    std::string reason;
};
struct NetworkInspection {
    bool ready = false, owner_conflict = false;
    std::string reason, fingerprint;
    PathObservation wifi{Path::Wifi, false, false, false, {}},
        cellular{Path::Cellular, false, false, false, {}};
};
struct RouteDecision {
    std::string id, expected_fingerprint;
    Path candidate = Path::Unknown;
    timing::Deadline decided_at = 0, not_after = 0;
    std::uint64_t candidate_revision = 0, override_revision = 0, gate_revision = 0;
    std::string gate_generation;
};
struct RouteOutcome {
    bool verified = false, simulated = false, uncertain = false, owner_conflict = false;
    Path actual = Path::Unknown;
    std::string reason, fingerprint, interface_name, source_address;
    timing::Deadline effect_not_before = 0, observed_at = 0, verified_at = 0;
};
class INetworkAdapter {
  public:
    virtual ~INetworkAdapter() = default;
    virtual bool IsLinux() const = 0;
    virtual NetworkInspection Inspect(timing::Deadline, const std::atomic<bool>&) = 0;
    virtual std::vector<FixtureRound> Probe(timing::Deadline scheduled,
                                            std::uint64_t round,
                                            const PathStatus& wifi,
                                            const PathStatus& cellular,
                                            const std::atomic<bool>&) = 0;
    virtual RouteOutcome
    Apply(const RouteDecision&, const std::atomic<bool>&, const std::function<bool()>& permit) = 0;
    virtual bool HasPending() const = 0;
    virtual RouteOutcome Reconcile(timing::Deadline, const std::atomic<bool>&) = 0;
};
std::unique_ptr<INetworkAdapter> MakeNetworkAdapter();
void RestrictNetworkCapabilities();
} // namespace tcu::connectivity::service
