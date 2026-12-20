#include "PowerSlddModule.h"
#include "services/Deadline.h"
#include "services/power/interface/IPowerMgr.h"
namespace tcu::sldd {
namespace p = tcu::power;
void PowerSlddModule::RegisterCommands(CommandRegistry& registry) {
    registry.Add({"power.get-context", "power get-context"},
                 [this](const Request& r) { return GetContext(r); });
    registry.Add({"power.list-holds", "power list-holds"},
                 [this](const Request& r) { return ListHolds(r); });
}
Result PowerSlddModule::GetContext(const Request& r) {
    if (!r.arguments.empty())
        throw std::invalid_argument("power get-context takes no arguments");
    const auto end = DownstreamDeadline(r, true);
    auto proxy =
        context_.binder.getService<p::PowerMgrApi>(p::PowerMgrApi::name, timing::Remaining(end));
    const auto reply = proxy.GetPowerContext({{r.request_id, end, 1}});
    Output output;
    if (reply.status.error != p::Error::Ok)
        return output.Finish(r, p::ToString(reply.status.error));
    const auto& s = reply.snapshot;
    output.Add("generation=" + s.generation + "\nboot_id=" + s.boot_id + "\n");
    const char* ignition[] = {"UNAVAILABLE", "OFF", "ACC", "ON", "START"};
    const char* source[] = {"UNKNOWN", "AVAILABLE", "LOST"};
    const char* quality[] = {"UNAVAILABLE", "FRESH", "STALE"};
    output.Add(std::string("supply=") + source[static_cast<unsigned>(s.supply)] +
               "\nignition=" + ignition[static_cast<unsigned>(s.ignition)] + "\n");
    output.Add(std::string("quality=") + quality[static_cast<unsigned>(s.value_status)] + "\n");
    output.Add("revision=" + std::to_string(s.revision) +
               "\nholds=" + std::to_string(s.effective_holds) + "\n");
    output.Add(std::string("idle_eligible=") + (s.idle_eligible ? "true\n" : "false\n"));
    for (const auto& blocker : s.blockers)
        output.Add("blocker=" + blocker + "\n");
    return output.Finish(r);
}
Result PowerSlddModule::ListHolds(const Request& r) {
    if (!r.arguments.empty())
        throw std::invalid_argument("power list-holds takes no arguments");
    const auto end = DownstreamDeadline(r, true);
    auto proxy =
        context_.binder.getService<p::PowerMgrApi>(p::PowerMgrApi::name, timing::Remaining(end));
    const auto reply = proxy.ListHolds({{r.request_id, end, 1}});
    Output output;
    output.Add("holds=" + std::to_string(reply.holds.size()) + "\n");
    for (const auto& hold : reply.holds)
        output.Add("hold_id=" + hold.hold_id + " owner=" + hold.owner_instance + " work=" +
                   hold.work_key + " remaining_ms=" + std::to_string(hold.remaining_ms) + "\n");
    return output.Finish(r, p::ToString(reply.status.error));
}
} // namespace tcu::sldd
