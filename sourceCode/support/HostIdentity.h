#pragma once
#include <string>
namespace tcu::support {
// Linux host boot and monotonic clock identity. Reading it grants no privileges.
const std::string& HostBootId();
inline constexpr const char* monotonicClockId = "linux-monotonic";
} // namespace tcu::support
