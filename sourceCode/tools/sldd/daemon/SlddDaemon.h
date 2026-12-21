#pragma once
#include "tools/sldd/core/CommandRegistry.h"
#include "tools/sldd/interface/ISlddMgr.h"
#include <condition_variable>
#include <memory>
#include <mutex>
namespace tcu::sldd {
class SlddDaemon final : public ISlddMgr {
  public:
    explicit SlddDaemon(ipc::rpc::Binder);
    ~SlddDaemon() override;
    CommandList ListCommands(const Request&) override;
    Result ExecuteCommand(const Request&) override;
    void Stop();

  private:
    // Reverse destruction: dispatcher/registry disappear before borrowed modules.
    SlddContext context_;
    std::vector<std::unique_ptr<ISlddModule>> modules_;
    CommandRegistry registry_;
    CommandDispatcher dispatcher_;
    std::mutex mutex_;
    std::condition_variable drained_;
    bool stopping_ = false;
    unsigned active_ = 0;
    void Complete();
};
} // namespace tcu::sldd
