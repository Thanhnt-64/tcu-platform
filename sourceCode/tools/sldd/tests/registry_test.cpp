#include "Process.h"
#include "services/Deadline.h"
#include "services/ada/sldd/ADASlddModule.h"
#include "services/power/sldd/PowerSlddModule.h"
#include "tools/sldd/core/CommandRegistry.h"
#include <iostream>
namespace s = tcu::sldd;
void Check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
s::Request Request(const std::string& command) {
    return {"unit-request", tcu::timing::NowNs() + 1000000000LL, command, {}};
}
int main() {
    try {
        s::CommandRegistry registry;
        auto handler = [](const s::Request& r) { return s::Failure(r, s::Error::Ok, "called"); };
        registry.Add({"unit.run", "help"}, handler);
        bool rejected = false;
        try {
            registry.Add({"unit.run", ""}, handler);
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        Check(rejected, "Duplicate name admitted");
        registry.Freeze();
        rejected = false;
        try {
            registry.Add({"unit.other", ""}, handler);
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        Check(rejected && registry.List().size() == 1, "Registry not frozen");
        s::CommandDispatcher dispatcher(registry);
        Check(dispatcher.Execute(Request("missing")).error == s::Error::UnknownCommand,
              "Unknown command dispatched");
        auto expired = Request("unit.run");
        expired.deadline = 1;
        Check(dispatcher.Execute(expired).error == s::Error::InvalidRequest,
              "Expired command dispatched");
        Check(dispatcher.Execute(Request("unit.run")).output == "called",
              "Registered handler unreachable");
        std::cout << "PASS frozen registry / duplicate / unknown / deadline\n";
        s::CommandRegistry capacity;
        for (int i = 0; i < 16; ++i)
            capacity.Add({"c" + std::to_string(i), ""}, handler);
        rejected = false;
        try {
            capacity.Add({"extra", ""}, handler);
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        Check(rejected, "Registry capacity ignored");
        auto oversized = Request("unit.run");
        oversized.arguments = {std::string(8191, 'a')};
        Check(s::Validate(oversized) == s::Error::InvalidRequest, "Argument bound ignored");
        oversized.arguments = {std::string(7000, 'a'), std::string(7000, 'b')};
        Check(s::Validate(oversized) == s::Error::InvalidRequest, "Aggregate bound ignored");
        s::Output output;
        output.Add(std::string(s::maxOutput, 'a'));
        output.Add("more");
        const auto result = output.Finish(Request("unit.run"));
        Check(result.error == s::Error::OutputLimit && result.output_truncated &&
                  result.output.size() == s::maxOutput,
              "Silent output truncation");
        std::cout << "PASS finite registry / aggregate arguments / explicit output limit\n";
        ipc::rpc::Process process(2, false);
        s::SlddContext context{ipc::rpc::Binder(process)};
        s::PowerSlddModule power(context);
        s::ADASlddModule ada(context);
        s::CommandRegistry modules;
        power.RegisterCommands(modules);
        ada.RegisterCommands(modules);
        modules.Freeze();
        s::CommandDispatcher commands(modules);
        auto powerBad = Request("power.get-context");
        powerBad.arguments = {"unexpected"};
        Check(commands.Execute(powerBad).error == s::Error::InvalidArguments,
              "Power bad arity resolved dependency");
        auto adaBad = Request("ada.request");
        adaBad.arguments = {"CURRENT_TCU", "XX"};
        Check(commands.Execute(adaBad).error == s::Error::InvalidArguments,
              "Invalid hex resolved dependency");
        adaBad.arguments = {"CURRENT_TCU", "22F190", "INVALID"};
        Check(commands.Execute(adaBad).error == s::Error::InvalidArguments,
              "Invalid addressing resolved dependency");
        Check(modules.List().size() == 4, "Unexpected business API scope");
        process.stop();
        std::cout << "PASS four module commands / invalid arguments before IPC / credential-free "
                     "typed API "
                     "split\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << e.what() << '\n';
        return 1;
    }
}
