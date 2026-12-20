#define IPC_LOG_SERVICE "tcu.ada"
#include "ADAApi.h"
#include "ADAMgr.h"
#include "Application.h"

int main(int argc, char** argv) {
    // Concurrent dispatch keeps GetStats and cancellation responsive during a synchronous job.
    return ipc::rpc::runService<tcu::ada::ADAApi, tcu::ada::service::ADAMgr>(
        argc, argv, "tcu.ada", tcu::ada::ADAApi::name, {}, 16, false);
}
