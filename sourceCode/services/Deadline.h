#pragma once
#include "Error.h"
#include <algorithm>
#include <chrono>
#include <cstdint>

namespace tcu::timing {
using Deadline = std::int64_t;
inline constexpr const char* monotonicClockId = "linux-monotonic";
inline Deadline NowNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}
// Keep the original business budget across calls to downstream services.
inline std::chrono::milliseconds Remaining(Deadline deadline) {
    const auto now = NowNs();
    if (deadline <= now)
        throw ipc::rpc::Error(ipc::rpc::ErrorCode::Timeout, "absolute call deadline exhausted");
    return std::chrono::milliseconds(std::max<std::int64_t>(1, (deadline - now) / 1000000));
}
} // namespace tcu::timing
