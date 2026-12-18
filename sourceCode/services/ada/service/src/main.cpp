#include "ADAMgr.h"
#include "Application.h"
int main(int argc, char** argv) {
    return ipc::rpc::runService<tcu::ada::ADAApi, tcu::ada::service::ADAMgr>(
        argc, argv, "tcu.ada", tcu::ada::ADAApi::name, {}, 16, false);
}
