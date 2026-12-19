#pragma once
#include "tools/sldd/core/CommandRegistry.h"
namespace tcu::sldd {
class PowerSlddModule final : public ISlddModule {
  public:
    explicit PowerSlddModule(SlddContext& context) : context_(context) {
    }
    void RegisterCommands(CommandRegistry&) override;

  private:
    SlddContext& context_;
    Result GetContext(const Request&);
    Result ListHolds(const Request&);
};
} // namespace tcu::sldd
