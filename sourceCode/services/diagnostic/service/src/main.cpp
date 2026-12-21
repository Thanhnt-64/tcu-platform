#include "Application.h"
#include "DiagnosticMgr.h"
#include "IDiagnosticMgr.h"

int main(int argc, char** argv) {
    using tcu::diagnostic::DiagnosticApi;
    return ipc::rpc::runService<DiagnosticApi, tcu::diagnostic::service::DiagnosticMgr>(
        argc, argv, DiagnosticApi::name, DiagnosticApi::name, {}, 16, false);
}
