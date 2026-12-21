#pragma once
#include "Types.hpp"

namespace tcu::config {
class IConfigListenMgr {
  public:
    virtual ~IConfigListenMgr() = default;
    virtual void onConfigChanged(const ConfigNotification&) = 0;
};
} // namespace tcu::config
