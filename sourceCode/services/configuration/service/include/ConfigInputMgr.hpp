#pragma once
#include "Contracts.hpp"

namespace tcu::config::service {
class ConfigInputMgr final : public IMainEventSink {
  public:
    ConfigInputMgr(IPlatformEventSource&,
                   IExecutionContext& main_context,
                   std::function<void(const MainEvent&)> main_handler);
    ~ConfigInputMgr() override;
    Status Start(std::weak_ptr<IMainEventSink> self);
    void OnMainEvent(const MainEvent&) override;
    Status StopAndDrain(const DrainBudget&);

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace tcu::config::service
