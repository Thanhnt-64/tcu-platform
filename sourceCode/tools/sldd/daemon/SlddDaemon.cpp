#include "SlddDaemon.h"
#include "CallerContext.h"
#include "services/ada/sldd/ADASlddModule.h"
#include "services/power/sldd/PowerSlddModule.h"
namespace tcu::sldd {
SlddDaemon::SlddDaemon(ipc::rpc::Binder binder) : context_{binder}, dispatcher_(registry_) {
    modules_.emplace_back(std::make_unique<ADASlddModule>(context_));
    modules_.emplace_back(std::make_unique<PowerSlddModule>(context_));
    for (auto& module : modules_)
        module->RegisterCommands(registry_);
    registry_.Freeze();
}
SlddDaemon::~SlddDaemon() {
    Stop();
}
CommandList SlddDaemon::ListCommands(const Request& r) {
    CommandList result{r.request_id, Error::Ok, {}};
    result.error = Validate(r);
    if (result.error != Error::Ok)
        return result;
    if (!r.command.empty() || !r.arguments.empty()) {
        result.error = Error::InvalidRequest;
        return result;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (stopping_) {
        result.error = Error::Stopping;
        return result;
    }
    result.commands = registry_.List();
    return result;
}
Result SlddDaemon::ExecuteCommand(const Request& r) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (stopping_)
            return Failure(r, Error::Stopping, "SLDD is stopping");
        if (active_ >= 4)
            return Failure(r, Error::Busy, "Four active commands; no debug queue");
        ++active_;
    }
    try {
        auto result = dispatcher_.Execute(r);
        Complete();
        return result;
    } catch (...) {
        Complete();
        throw;
    }
}
void SlddDaemon::Complete() {
    std::lock_guard<std::mutex> lock(mutex_);
    --active_;
    drained_.notify_all();
}
void SlddDaemon::Stop() {
    std::unique_lock<std::mutex> lock(mutex_);
    stopping_ = true;
    drained_.wait(lock, [this] { return active_ == 0; });
}
} // namespace tcu::sldd
