#pragma once
#include "Binder.h"
#include "services/Deadline.h"
#include "tools/sldd/interface/Types.h"
#include <functional>
#include <map>
namespace tcu::sldd {
struct SlddContext {
    ipc::rpc::Binder binder;
};
using Handler = std::function<Result(const Request&)>;
struct CommandEntry {
    CommandInfo info;
    Handler handler;
};
class CommandRegistry {
  public:
    void Add(CommandInfo, Handler);
    void Freeze();
    const CommandEntry* Find(const std::string&) const;
    std::vector<CommandInfo> List() const;

  private:
    std::map<std::string, CommandEntry> entries_;
    bool frozen_ = false;
};
class ISlddModule {
  public:
    virtual ~ISlddModule() = default;
    virtual void RegisterCommands(CommandRegistry&) = 0;
};
class CommandDispatcher {
  public:
    explicit CommandDispatcher(const CommandRegistry& registry) : registry_(registry) {
    }
    Result Execute(const Request&) const;

  private:
    const CommandRegistry& registry_;
};
class Output {
  public:
    void Add(const std::string&);
    Result Finish(const Request&, const std::string& serviceError = "OK");

  private:
    std::string text_;
    bool truncated_ = false;
};
Error Validate(const Request&);
Result Failure(const Request&, Error, const std::string& message);
timing::Deadline DownstreamDeadline(const Request&, bool power);
unsigned short Port(const std::string&);
} // namespace tcu::sldd
