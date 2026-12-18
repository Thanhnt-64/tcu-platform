#pragma once
#include "v1/Rpc.hpp"

namespace tcu::ada::v1api {
struct ADAApi {
    static constexpr ipc::ServiceId id = 0x1101;
    static constexpr const char* name = "tcu.ada";
    using Interface = tcu::v1::IJsonService;
    using Stub = tcu::v1::SecureStub;
};
} // namespace tcu::ada::v1api
