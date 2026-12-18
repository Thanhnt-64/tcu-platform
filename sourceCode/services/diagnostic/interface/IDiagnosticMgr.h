#pragma once
#include "v1/Rpc.hpp"
namespace tcu::diagnostic {
struct DiagnosticApi {
    static constexpr ipc::ServiceId id = 0x1301;
    static constexpr const char* name = "tcu.diagnostic";
    using Interface = v1::IJsonService;
    using Stub = v1::SecureStub;
};
} // namespace tcu::diagnostic
