#include "Binder.h"
#include "Log.h"
#include "Process.h"
#include "VehicleDataMgr.h"
#include <iostream>
int main(int argc, char** argv) {
    try {
        const auto number = argc > 1 ? std::stoul(argv[1]) : 9000;
        if (!number || number > 65535)
            throw std::invalid_argument("Invalid Driver port");
        ipc::log::Config logging;
        logging.service = "VehicleData";
        ipc::log::Logger::instance().configure(logging);
        ipc::rpc::Process process(16, false);
        ipc::rpc::Binder binder(process);
        auto service = tcu::vehicle::service::VehicleDataMgr::create(binder);
        try {
            binder.publish<tcu::vehicle::VehicleDataMgrApi>(static_cast<unsigned short>(number),
                                                            service);
            service->PublishFixture(static_cast<unsigned short>(number));
            std::cout << "READY " << tcu::vehicle::VehicleDataMgrApi::name << ' '
                      << binder.identity() << std::endl;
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
        std::cerr << "VehicleData: " << error.what() << '\n';
        return 1;
    }
}
