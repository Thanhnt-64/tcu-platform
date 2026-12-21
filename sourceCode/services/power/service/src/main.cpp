#include "Binder.h"
#include "Log.h"
#include "PowerMgr.h"
#include "Process.h"
#include <iostream>
int main(int argc, char** argv) {
    try {
        const auto number = argc > 1 ? std::stoul(argv[1]) : 9000;
        if (!number || number > 65535)
            throw std::invalid_argument("Invalid Driver port");
        ipc::log::Config logging;
        logging.service = "Power";
        ipc::log::Logger::instance().configure(logging);
        ipc::rpc::Process process(16, false);
        ipc::rpc::Binder binder(process);
        auto service = tcu::power::service::PowerMgr::create(binder);
        try {
            binder.publish<tcu::power::PowerMgrApi>(static_cast<unsigned short>(number), service);
            service->PublishFixture(static_cast<unsigned short>(number));
            std::cout << "READY " << tcu::power::PowerMgrApi::name << ' ' << binder.identity()
                      << std::endl;
            binder.waitForSignal();
        } catch (...) {
            service->Stop();
            process.stop();
            throw;
        }
        service->Stop();
        process.stop();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Power: " << error.what() << '\n';
        return 1;
    }
}
