#include "Application.h"
#include "MCUMgr.h"
int main(int argc, char** argv) {
    return ipc::rpc::runService<tcu::mcu::MCUApi, tcu::mcu::service::MCUMgr>(
        argc, argv, tcu::mcu::MCUApi::name, tcu::mcu::MCUApi::name, {}, 16, false);
}
