#pragma once
#include "v1/Rpc.hpp"
namespace tcu::mcu {
struct MCUApi {
 static constexpr ipc::ServiceId id=0x1201;
 static constexpr const char* name="tcu.mcu";
 using Interface=v1::IJsonService;
 using Stub=v1::SecureStub;
};
}
