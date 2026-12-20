#include "Log.h"
#include "Process.h"
#include "services/Deadline.h"
#include "services/LinuxIds.h"
#include "tools/sldd/core/CommandRegistry.h"
#include "tools/sldd/interface/ISlddMgr.h"
#include <algorithm>
#include <iostream>
int main(int argc, char** argv) {
    try {
        unsigned short port = 9000;
        long budget = 5000;
        std::string requestId = tcu::ids::Uuid();
        int index = 1;
        while (index < argc && std::string(argv[index]).rfind("--", 0) == 0) {
            const std::string flag = argv[index++];
            if (flag == "--help") {
                std::cout << "tcu-cli [--driver-port PORT] [--timeout-ms MS] [--request-id ID] "
                             "list|help|power get-context|power list-holds|ada get-stats|ada "
                             "request TARGET UDS_HEX [PHYSICAL|FUNCTIONAL]\n";
                return 0;
            }
            if (index >= argc)
                throw std::invalid_argument("Missing option value");
            const std::string value = argv[index++];
            if (flag == "--driver-port")
                port = tcu::sldd::Port(value);
            else if (flag == "--timeout-ms") {
                if (value.empty() || !std::all_of(value.begin(), value.end(), [](char c) {
                        return c >= '0' && c <= '9';
                    }))
                    throw std::invalid_argument("Invalid timeout");
                budget = std::stol(value);
            } else if (flag == "--request-id")
                requestId = value;
            else
                throw std::invalid_argument("Unknown option");
        }
        if (budget < 200 || budget > 15000 || index >= argc)
            throw std::invalid_argument("Use --help; timeout must be200..15000ms");
        tcu::sldd::Request request;
        request.request_id = requestId;
        const std::string module = argv[index++];
        const bool list = module == "list" || module == "help";
        if (list) {
            if (index != argc)
                throw std::invalid_argument("list/help takes no arguments");
        } else {
            if (index >= argc)
                throw std::invalid_argument("Expected module and command");
            request.command = module + "." + argv[index++];
            while (index < argc)
                request.arguments.push_back(argv[index++]);
        }
        request.deadline = tcu::timing::NowNs() + budget * 1000000LL;
        if (tcu::sldd::Validate(request) != tcu::sldd::Error::Ok)
            throw std::invalid_argument("Request outside SLDD bounds");
        ipc::log::Config logging;
        logging.service = "tcu-cli";
        ipc::log::Logger::instance().configure(logging);
        ipc::rpc::Process process(2, false);
        ipc::rpc::Binder binder(process);
        process.start(port, 0x1f21, "tcu.sldd.cli." + tcu::ids::Uuid());
        auto proxy = binder.getService<tcu::sldd::SlddApi>(
            tcu::sldd::SlddApi::name, tcu::timing::Remaining(request.deadline));
        tcu::sldd::Error error;
        if (list) {
            const auto result = proxy.ListCommands(request);
            error = result.error;
            std::cout << "request_id=" << result.request_id
                      << "\nstatus=" << tcu::sldd::ToString(error) << '\n';
            for (const auto& entry : result.commands)
                std::cout << entry.name << " : " << entry.help << std::endl;
        } else {
            const auto result = proxy.ExecuteCommand(request);
            error = result.error;
            std::cout << "request_id=" << result.request_id
                      << "\nstatus=" << tcu::sldd::ToString(error)
                      << "\nservice_error=" << result.service_error
                      << "\noutput_truncated=" << (result.output_truncated ? "true" : "false")
                      << '\n'
                      << result.output;
            if (!result.output.empty() && result.output.back() != '\n')
                std::cout << '\n';
        }
        process.stop();
        return error == tcu::sldd::Error::Ok ? 0 : 2;
    } catch (const std::exception& e) {
        std::cerr << "tcu-cli: " << e.what() << '\n';
        return 1;
    }
}
