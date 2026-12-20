#pragma once

#include "Types.h"

namespace tcu::ada {
class IADAMgr {
  public:
    virtual ~IADAMgr() = default;
    virtual Result Execute(const Request&) = 0;
    virtual Stats GetStats(const StatsRequest&) = 0;
};
} // namespace tcu::ada
