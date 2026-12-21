#pragma once
#include "tools/sldd/core/CommandRegistry.h"
namespace tcu::sldd {
class ADASlddModule final : public ISlddModule {
  public:
    explicit ADASlddModule(SlddContext& context) : context_(context) {
    }
    void RegisterCommands(CommandRegistry&) override;

  private:
    SlddContext& context_;
    Result Execute(const Request&);
    Result GetStats(const Request&);
};
} // namespace tcu::sldd
