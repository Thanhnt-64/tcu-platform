#include "RequestPlan.h"
#include <algorithm>

namespace tcu::ada::service {
namespace {
bool identifier(const std::string& value) {
    return !value.empty() && value.size() <= 64 &&
        std::all_of(
            value.begin(), value.end(), [](unsigned char c) { return c >= 32 && c <= 126; });
}
} // namespace

Result resultFor(const std::string& id, Error error, std::string detail) {
    Result result;
    result.request_id = id;
    result.error = error;
    result.detail = std::move(detail);
    return result;
}

RequestPlan resolveRequest(const Request& request) {
    if (!identifier(request.request_id) || !identifier(request.target) ||
        (request.addressing != Addressing::Physical &&
         request.addressing != Addressing::Functional) ||
        request.uds_request.empty() || request.uds_request.size() > maxUdsBytes)
        throw Failure(Error::InvalidRequest,
                      "Missing or invalid tester identity/target/addressing/UDS");
    RequestPlan plan;
    plan.uds = request.uds_request;
    plan.functional = request.addressing == Addressing::Functional;
    auto branch = [&](std::uint16_t bus, std::uint16_t target, std::uint16_t group) {
        plan.branches.push_back({bus, bus == 1 ? "PN_CAN_1" : "PN_CAN_2", {}, target, group});
    };
    auto source = [&](std::uint16_t bus, std::uint16_t id) { plan.sources.push_back({bus, id}); };
    if (request.target == "CURRENT_TCU")
        plan.local = true;
    else if (request.target == "ECU_A" && !plan.functional) {
        branch(1, 1, 0);
        source(1, 1);
    } else if (request.target == "ECU_B" && !plan.functional) {
        branch(1, 2, 0);
        source(1, 2);
    } else if (request.target == "ECU_C" && !plan.functional) {
        branch(2, 257, 0);
        source(2, 257);
    } else if (request.target == "GROUP_CAN_1" && plan.functional) {
        branch(1, 0, 1);
        source(1, 1);
        source(1, 2);
    } else if (request.target == "GROUP_ALL" && plan.functional) {
        branch(1, 0, 1);
        branch(2, 0, 1);
        source(1, 1);
        source(1, 2);
        source(2, 257);
    } else
        throw Failure(Error::UnknownTarget,
                      "Target/addressing combination has no selected configuration");
    const auto sid = plan.uds[0];
    switch (sid) {
    case 0x22: {
        if (plan.uds.size() < 3 || plan.uds.size() % 2 == 0)
            throw Failure(Error::InvalidRequest, "RDBI requires complete two-byte DIDs");
        if (plan.local) {
            if (plan.uds.size() > 9)
                throw Failure(Error::InvalidRequest,
                              "Local RDBI supports at most four DID occurrences");
            break;
        }
        if (plan.uds.size() != 3)
            throw Failure(Error::UnsupportedOperation,
                          "External operation policy supports one DID per request");
        const auto did = static_cast<unsigned>((plan.uds[1] << 8) | plan.uds[2]);
        if (plan.functional && did != 0xf190)
            throw Failure(Error::UnsupportedOperation, "No functional policy for selected DID");
        plan.firstPositive = plan.functional;
        plan.extended = did == 0xf1a0 || did == 0xf1a1 || did == 0xf1a2 || did == 0xf200;
        if (did == 0xf1a0 || did == 0xf1a2 || did == 0xf200)
            plan.receiveMs = 5000;
        break;
    }
    case 0x19:
        if (plan.uds.size() < 2)
            throw Failure(Error::InvalidRequest, "ReadDTCInformation subfunction missing");
        if ((plan.uds[1] & (plan.local ? 0x7f : 0xff)) < 1 ||
            (plan.uds[1] & (plan.local ? 0x7f : 0xff)) > 3)
            throw Failure(Error::UnsupportedOperation, "No selected DTC subfunction policy");
        if (plan.uds.size() != ((plan.uds[1] & 0x7f) == 3 ? 2U : 3U))
            throw Failure(Error::InvalidRequest, "Invalid DTC request length");
        break;
    case 0x10:
        if (plan.functional || plan.uds.size() != 2 || (plan.uds[1] != 1 && plan.uds[1] != 3))
            throw Failure(Error::UnsupportedOperation,
                          "Only physical default/extended session requests are selected");
        break;
    case 0x11:
        if (plan.functional || plan.uds.size() != 2 || plan.uds[1] != 1)
            throw Failure(Error::UnsupportedOperation,
                          "Only physical ECUReset response simulation is selected");
        break;
    case 0x3e:
        if (plan.functional || plan.uds.size() != 2 || plan.uds[1] != 0)
            throw Failure(Error::UnsupportedOperation,
                          "Only physical unsuppressed TesterPresent request is selected");
        break;
    case 0x2c:
        if ((!plan.local && plan.functional) || plan.uds.size() < 2 ||
            (plan.uds[1] & (plan.local ? 0x7f : 0xff)) < 1 ||
            (plan.uds[1] & (plan.local ? 0x7f : 0xff)) > 3)
            throw Failure(Error::UnsupportedOperation,
                          "Dynamic DID operation profile is unsupported");
        break;
    default:
        throw Failure(Error::UnsupportedOperation, "SID has no selected operation policy");
    }
    return plan;
}
} // namespace tcu::ada::service
