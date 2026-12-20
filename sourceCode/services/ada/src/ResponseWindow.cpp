#include "ResponseWindow.h"
#include "UdsValidation.h"
#include <algorithm>
#include <map>

namespace tcu::ada::service {
namespace remote = tcu::remotediag;
namespace {
constexpr timing::Deadline ms = 1000000;
constexpr std::size_t maxResultBytes = 24576, maxPdus = 6;

std::map<std::uint16_t, std::size_t>
localDidLengths(const std::map<std::uint16_t, std::uint16_t>& metadata) {
    std::map<std::uint16_t, std::size_t> lengths{
        {0xf190, 17}, {0xf189, 8}, {0x0100, 2}, {0x0101, 4}};
    if (metadata.size() > 8)
        throw Failure(Error::InvalidResponse, "Invalid local DID catalog metadata");
    for (const auto& item : metadata) {
        const auto known = lengths.find(item.first);
        if (known != lengths.end()) {
            if (item.second != known->second)
                throw Failure(Error::InvalidResponse,
                              "Local static DID length differs from configured catalog");
        } else {
            if (item.first < 0xf300 || item.first > 0xf303 || item.second < 1 || item.second > 32)
                throw Failure(Error::InvalidResponse,
                              "Local dynamic DID metadata outside selected profile");
            lengths.emplace(item.first, item.second);
        }
    }
    return lengths;
}
std::string sourceName(unsigned bus, unsigned responder) {
    if (bus == 1 && responder == 1)
        return "ECU_A";
    if (bus == 1 && responder == 2)
        return "ECU_B";
    if (bus == 2 && responder == 257)
        return "ECU_C";
    return "UNKNOWN";
}
} // namespace

bool ResponseWindow::accept(const RequestPlan& plan,
                            const ipc::Bytes& uds,
                            const remote::ExecutionResult& reply,
                            bool hasContext,
                            timing::Deadline workEnd,
                            Result& output) {
    if (plan.local && reply.error == remote::Error::Ok && reply.suppressed) {
        const bool maySuppress = plan.functional ||
            ((uds[0] == 0x19 || uds[0] == 0x2c) && uds.size() >= 2 && (uds[1] & 0x80));
        if (!maySuppress || !reply.responses.empty()) {
            output.error = Error::InvalidResponse;
            output.detail = "Invalid suppressed local result";
        } else {
            output.error = Error::Ok;
            output.detail = "Local operation completed with UDS response suppressed";
            output.suppressed = true;
        }
        return true;
    }
    const auto lengths = plan.local
        ? localDidLengths(reply.did_lengths)
        : std::map<std::uint16_t, std::size_t>{
              {0xf190, 17}, {0xf1a0, 4092}, {0xf1a1, 17}, {0xf1a2, 4092}, {0xf200, 4092}};
    bool physicalFinal = false;
    for (const auto& raw : reply.responses) {
        const auto bus = raw.bus_id, source = raw.responder_id;
        const auto name = sourceName(bus, source);
        const bool selected = plan.local
            ? (!bus && !source)
            : std::any_of(
                  plan.sources.begin(), plan.sources.end(), [&](const remote::Source& item) {
                      return item.bus_id == bus && item.responder_id == source;
                  });
        if (raw.uds.empty() || raw.uds.size() > 4095) {
            output.error = Error::InvalidResponse;
            output.detail = "Missing or oversized raw ECU response";
            return true;
        }
        if (output.responses.size() >= maxPdus || raw.uds.size() > maxResultBytes - byteCount_) {
            output.error = Error::ResourceExhausted;
            output.detail = "Final response collection exceeds configured capacity";
            return true;
        }
        byteCount_ += raw.uds.size();
        auto validation = ValidateResponse(uds, raw.uds, lengths);
        if (!selected || (!plan.local && name == "UNKNOWN"))
            validation = {ResponseKind::Invalid,
                          "Response ECU/source is outside the resolved plan"};
        output.responses.push_back({plan.local ? "CURRENT_TCU" : name,
                                    bus,
                                    source,
                                    raw.uds,
                                    validation.kind,
                                    validation.error});
        if (validation.kind == ResponseKind::Invalid) {
            output.error = Error::InvalidResponse;
            output.detail = validation.error;
            return true;
        }
        if (validation.kind == ResponseKind::Pending) {
            receiveEnd = std::min(workEnd, timing::NowNs() + 2000 * ms);
            continue;
        }
        completed_.emplace(bus, source);
        negative_ = negative_ || validation.kind == ResponseKind::Negative;
        if (!plan.functional || plan.local)
            physicalFinal = true;
        if (plan.functional && plan.firstPositive && validation.kind == ResponseKind::Positive) {
            output.error = Error::Ok;
            output.detail = "First valid positive functional response";
            return true;
        }
    }
    for (const auto& partial : reply.partial_data) {
        if (partial.received_length != partial.prefix.size() ||
            partial.received_length > partial.expected_length || partial.expected_length > 4095 ||
            output.partial_data.size() >= maxPdus ||
            partial.received_length > maxResultBytes - byteCount_) {
            output.error = Error::ResourceExhausted;
            output.detail = "Partial response collection exceeds capacity";
            return true;
        }
        byteCount_ += partial.received_length;
        output.partial_data.push_back({partial.bus_id,
                                       partial.responder_id,
                                       partial.response_id,
                                       partial.expected_length,
                                       partial.received_length,
                                       partial.prefix,
                                       remote::ToString(partial.cause)});
    }
    if (reply.error != remote::Error::Ok && reply.error != remote::Error::ResponseTimeout &&
        reply.error != remote::Error::NoData) {
        output.error = reply.error == remote::Error::BackendUnavailable ? Error::BackendUnavailable
            : reply.error == remote::Error::IntegrityError              ? Error::InvalidResponse
            : reply.error == remote::Error::ResourceExhausted           ? Error::ResourceExhausted
            : reply.error == remote::Error::Interrupted                 ? Error::Interrupted
                                                                        : Error::RemoteError;
        output.detail = reply.detail.empty() ? remote::ToString(reply.error) : reply.detail;
        return true;
    }
    if (physicalFinal) {
        output.error = negative_ ? Error::EcuNegativeResponse : Error::Ok;
        output.detail = negative_ ? "ECU returned a final negative response"
                                  : "Validated complete ECU response";
        return true;
    }
    if (reply.terminal || timing::NowNs() >= receiveEnd || !hasContext ||
        !output.partial_data.empty()) {
        if (plan.functional) {
            if (completed_.empty())
                output.error = Error::ResponseTimeout;
            else if (completed_.size() < plan.sources.size())
                output.error = Error::PartialResponse;
            else
                output.error = negative_ ? Error::EcuNegativeResponse : Error::Ok;
        } else
            output.error = Error::ResponseTimeout;
        output.detail = "Configured receive window ended";
        return true;
    }
    return false;
}
} // namespace tcu::ada::service
