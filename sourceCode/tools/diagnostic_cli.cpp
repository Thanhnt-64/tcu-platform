#include "IADAMgr.h"
#include "Log.h"
#include "services/Deadline.h"
#include "services/Hex.h"
#include "services/LinuxIds.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iostream>

int main(int argc, char** argv) {
    try {
        if (argc < 4 || argc > 6)
            throw std::invalid_argument("usage: diagnostic-cli DRIVER_PORT TARGET UDS_HEX "
                                        "[PHYSICAL|FUNCTIONAL] [DEADLINE_MS]");
        const auto port = std::stoul(argv[1]);
        const auto budget = argc == 6 ? std::stoll(argv[5]) : 14000;
        if (port > 65535 || budget < 1000 || budget > 15000)
            throw std::invalid_argument("port/deadline outside selected profile");
        ipc::log::Config logging;
        logging.service = "diagnostic-cli";
        ipc::log::Logger::instance().configure(logging);
        ipc::rpc::Process process(2, false);
        ipc::rpc::Binder binder(process);
        process.start(static_cast<unsigned short>(port), 0x1f01, "tcu.cli." + tcu::ids::Uuid());
        tcu::ada::Request request;
        request.request_id = tcu::ids::Uuid();
        request.target = argv[2];
        std::string hex = argv[3];
        std::transform(hex.begin(), hex.end(), hex.begin(), [](unsigned char c) {
            return static_cast<char>(std::toupper(c));
        });
        request.uds_request = tcu::hex::ParseHex(hex);
        const std::string addressing = argc >= 5 ? argv[4] : "PHYSICAL";
        if (addressing != "PHYSICAL" && addressing != "FUNCTIONAL")
            throw std::invalid_argument("unknown addressing mode");
        request.addressing = addressing == "PHYSICAL" ? tcu::ada::Addressing::Physical
                                                      : tcu::ada::Addressing::Functional;
        request.call_deadline = tcu::timing::NowNs() + budget * 1000000LL;
        auto ada = binder.getService<tcu::ada::ADAApi>(
            tcu::ada::ADAApi::name, tcu::timing::Remaining(request.call_deadline));
        const auto result = ada.Execute(request);
        std::cout << "request_id=" << result.request_id << '\n'
                  << "error=" << tcu::ada::ToString(result.error) << '\n';
        if (!result.detail.empty())
            std::cout << "detail=" << result.detail << '\n';
        if (result.suppressed)
            std::cout << "suppressed=true\n";
        for (const auto& response : result.responses)
            std::cout << "response=" << response.source_ecu << ':'
                      << tcu::hex::UpperHex(response.uds) << '\n';
        for (const auto& partial : result.partial_data)
            std::cout << "partial=" << partial.received_length << '/' << partial.expected_length
                      << ':' << tcu::hex::UpperHex(partial.prefix) << '\n';
        if (!result.cleanup_error.empty())
            std::cout << "cleanup_error=" << result.cleanup_error << '\n';
        process.stop();
        return result.error == tcu::ada::Error::Ok ? 0 : 2;
    } catch (const std::exception& error) {
        std::cerr << "diagnostic-cli: " << error.what() << '\n';
        return 1;
    }
}
