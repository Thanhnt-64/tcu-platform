#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace tcu::ada::v1 {
using UdsBytes = std::vector<std::uint8_t>;
enum class ResponseKind { Positive, Negative, Pending, Invalid };
struct Validation {
    ResponseKind kind = ResponseKind::Invalid;
    std::string error;
};

// Caller supplies the selected ECU/operation catalog. This helper does not
// invent unknown DID lengths, session policy, source matching or timeouts.
inline Validation ValidateResponse(const UdsBytes& request, const UdsBytes& response,
                                   const std::map<std::uint16_t, std::size_t>& did_lengths) {
    const auto invalid = [](const char* text) { return Validation{ResponseKind::Invalid, text}; };
    if (request.empty() || response.empty() || request.size() > 4095 || response.size() > 4095)
        return invalid("UDS PDU length is outside the profile");
    const auto sid = request[0];
    if (response[0] == 0x7f) {
        if (response.size() != 3 || response[1] != sid || response[2] == 0)
            return invalid("Invalid negative-response format or original SID");
        return {response[2] == 0x78 ? ResponseKind::Pending : ResponseKind::Negative, {}};
    }
    if (sid > 0xbf || response[0] != static_cast<std::uint8_t>(sid + 0x40))
        return invalid("Positive response SID does not match request");
    switch (sid) {
    case 0x22: {
        if (request.size() < 3 || request.size() % 2 == 0)
            return invalid("Invalid RDBI request used for response validation");
        std::size_t offset = 1;
        bool found = false;
        for (std::size_t index = 1; index < request.size(); index += 2) {
            const auto did = static_cast<std::uint16_t>((request[index] << 8) | request[index + 1]);
            const auto expected = did_lengths.find(did);
            if (expected == did_lengths.end())
                continue; // ISO RDBI permits omission of ordinary unsupported DIDs.
            if (response.size() - offset < 2 || response[offset] != request[index] ||
                response[offset + 1] != request[index + 1])
                return invalid("RDBI response DID/order does not match request");
            offset += 2;
            if (expected->second > response.size() - offset)
                return invalid("RDBI response data is incomplete");
            offset += expected->second;
            found = true;
        }
        if (!found || offset != response.size())
            return invalid("RDBI response contains unexpected or missing data");
        break;
    }
    case 0x19: {
        if (request.size() < 2 || response.size() < 2 || response[1] != (request[1] & 0x7f))
            return invalid("ReadDTCInformation subfunction echo mismatch");
        const auto subfunction = request[1] & 0x7f;
        if (subfunction == 1) {
            if (response.size() != 6 || response[2] != 0x09 || response[3] != 0x01)
                return invalid("Invalid reportNumberOfDTCByStatusMask response");
        } else if (subfunction == 2) {
            if (response.size() < 3 || response[2] != 0x09 || (response.size() - 3) % 4 != 0)
                return invalid("Invalid reportDTCByStatusMask response");
        } else if (subfunction == 3) {
            if ((response.size() - 2) % 4 != 0)
                return invalid("Invalid reportDTCSnapshotIdentification response");
        } else {
            return invalid("DTC positive response has no selected subfunction profile");
        }
        break;
    }
    case 0x10:
        if (request.size() != 2 || response.size() != 6 || response[1] != (request[1] & 0x7f))
            return invalid("Invalid DiagnosticSessionControl response");
        break;
    case 0x11:
    case 0x3e:
        if (request.size() != 2 || response.size() != 2 || response[1] != (request[1] & 0x7f))
            return invalid("Subfunction echo or response length mismatch");
        break;
    case 0x2c:
        if (request.size() < 2 || response.size() < 2 || response[1] != (request[1] & 0x7f))
            return invalid("Dynamic DID subfunction echo mismatch");
        if (request.size() == 2 && (request[1] & 0x7f) == 3) {
            if (response.size() != 2)
                return invalid("Clear-all dynamic DID response has unexpected data");
        } else if (request.size() < 4 || response.size() != 4 ||
                   request[2] != response[2] || request[3] != response[3]) {
            return invalid("Dynamic DID echo mismatch");
        }
        break;
    default:
        return invalid("Positive response has no selected operation validator");
    }
    return {ResponseKind::Positive, {}};
}
} // namespace tcu::ada::v1
