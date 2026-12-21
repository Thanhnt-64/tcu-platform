#include "ADASlddModule.h"
#include "services/Deadline.h"
#include "services/Hex.h"
#include "services/ada/interface/IADAMgr.h"
#include <algorithm>
namespace tcu::sldd {
namespace a = tcu::ada;
void ADASlddModule::RegisterCommands(CommandRegistry& registry) {
    registry.Add({"ada.request", "ada request TARGET UDS_HEX [PHYSICAL|FUNCTIONAL]"},
                 [this](const Request& r) { return Execute(r); });
    registry.Add({"ada.get-stats", "ada get-stats"},
                 [this](const Request& r) { return GetStats(r); });
}
Result ADASlddModule::Execute(const Request& r) {
    if (r.arguments.size() < 2 || r.arguments.size() > 3 || r.arguments[0].empty() ||
        r.arguments[0].size() > a::maxIdentityBytes)
        throw std::invalid_argument("Expected ada request TARGET UDS_HEX [PHYSICAL|FUNCTIONAL]");
    auto hex = r.arguments[1];
    if (hex.empty() || hex.size() > 2 * a::maxUdsBytes)
        throw std::invalid_argument("UDS length outside1..4095bytes");
    std::transform(hex.begin(), hex.end(), hex.begin(), [](unsigned char c) {
        return c >= 'a' && c <= 'f' ? c - 'a' + 'A' : c;
    });
    const auto bytes = hex::ParseHex(hex);
    const auto addressing = r.arguments.size() == 3 ? r.arguments[2] : "PHYSICAL";
    if (addressing != "PHYSICAL" && addressing != "FUNCTIONAL")
        throw std::invalid_argument("Invalid addressing mode");
    const auto end = DownstreamDeadline(r, false);
    auto proxy = context_.binder.getService<a::ADAApi>(a::ADAApi::name, timing::Remaining(end));
    a::Request request{r.request_id,
                       addressing == "PHYSICAL" ? a::Addressing::Physical
                                                : a::Addressing::Functional,
                       r.arguments[0],
                       bytes,
                       end};
    const auto reply = proxy.Execute(request);
    Output output;
    output.Add("ada_request_id=" + reply.request_id + "\nerror=" + a::ToString(reply.error) + "\n");
    output.Add(std::string("suppressed=") + (reply.suppressed ? "true\n" : "false\n"));
    if (!reply.detail.empty())
        output.Add("detail=" + reply.detail + "\n");
    for (const auto& response : reply.responses) {
        output.Add("response=" + response.source_ecu + ":" + hex::UpperHex(response.uds) + "\n");
        if (!response.validation_error.empty())
            output.Add("validation_error=" + response.validation_error + "\n");
    }
    for (const auto& partial : reply.partial_data)
        output.Add("partial=" + std::to_string(partial.received_length) + "/" +
                   std::to_string(partial.expected_length) + ":" + hex::UpperHex(partial.prefix) +
                   " cause=" + partial.cause + "\n");
    if (!reply.cleanup_error.empty())
        output.Add("cleanup_error=" + reply.cleanup_error + "\n");
    return output.Finish(r, a::ToString(reply.error));
}
Result ADASlddModule::GetStats(const Request& r) {
    if (!r.arguments.empty())
        throw std::invalid_argument("ada get-stats takes no arguments");
    const auto end = DownstreamDeadline(r, false);
    auto proxy = context_.binder.getService<a::ADAApi>(a::ADAApi::name, timing::Remaining(end));
    const auto reply = proxy.GetStats({end});
    Output output;
    output.Add(std::string("active=") + (reply.active ? "true\n" : "false\n"));
    output.Add("queued=" + std::to_string(reply.queued) +
               "\ndispatch_count=" + std::to_string(reply.dispatch_count) + "\n");
    return output.Finish(r, a::ToString(reply.error));
}
} // namespace tcu::sldd
