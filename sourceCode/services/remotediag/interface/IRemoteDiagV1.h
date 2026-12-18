#pragma once
#include "v1/Rpc.hpp"
namespace tcu::remotediag {
struct RemoteDiagV1Api {
    static constexpr ipc::ServiceId id = 0x1001;
    static constexpr const char* name = "tcu.remotediag";
    using Interface = v1::IJsonService;
    using Stub = v1::SecureStub;
};
}
