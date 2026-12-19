#include "Log.h"
#include "Process.h"
#include "SlddDaemon.h"
#include <iostream>
int main(int argc, char** argv) {
    try {
        if (argc > 2)
            throw std::invalid_argument("usage: sldd-daemon [DRIVER_PORT]");
        const auto port = tcu::sldd::Port(argc == 2 ? argv[1] : "9000");
        ipc::log::Config logging;
        logging.service = "sldd-daemon";
        ipc::log::Logger::instance().configure(logging);
        ipc::rpc::Process process(8, false);
        ipc::rpc::Binder binder(process);
        auto root = std::make_shared<tcu::sldd::SlddDaemon>(binder);
        try {
            binder.publish<tcu::sldd::SlddApi>(port, root);
            std::cout << "READY tcu.sldd " << binder.identity() << std::endl;
            binder.waitForSignal();
        } catch (...) {
            root->Stop();
            process.stop();
            throw;
        }
        root->Stop();
        process.stop();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "sldd-daemon: " << e.what() << '\n';
        return 1;
    }
}
