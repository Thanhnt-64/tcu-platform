#pragma once

#include "IRemoteDiagMgr.h"
#include "Types.h"
#include <stdexcept>

namespace tcu::ada::service {
struct Failure : std::runtime_error {
    Error code;

    Failure(Error value, const std::string& message) : std::runtime_error(message), code(value) {
    }
};

struct RequestPlan {
    bool local = false;
    bool functional = false;
    bool extended = false;
    bool firstPositive = false;
    std::uint32_t receiveMs = 1000;
    ipc::Bytes uds;
    std::vector<remotediag::Branch> branches;
    std::vector<remotediag::Source> sources;
};

RequestPlan resolveRequest(const Request& request);
Result resultFor(const std::string& id, Error error, std::string detail = {});
} // namespace tcu::ada::service
