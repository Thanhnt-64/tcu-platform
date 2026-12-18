#include "Application.h"
#include "RemoteDiagMgr.h"
int main(int argc, char** argv) {
    return ipc::rpc::runService<tcu::remotediag::RemoteDiagApi,
                                tcu::remotediag::service::RemoteDiagMgr>(
        argc, argv, "tcu.remotediag", tcu::remotediag::RemoteDiagApi::name, {}, 16, false);
}
