#include "DiagnosticMgr.h"
#include "DiagnosticState.h"
#include "IDiagnosticMgr.h"
#include <cstdlib>

namespace tcu::diagnostic::service {
struct DiagnosticMgr::Impl {
    Impl() : state([] {
        const auto* configured = std::getenv("TCU_DIAG_STATE_DIR");
        return configured ? std::string(configured) : std::string{};
    }()) {}
    DiagnosticState state;
};
DiagnosticMgr::DiagnosticMgr(tcu::v1::Runtime&) : impl_(std::make_unique<Impl>()) {}
DiagnosticMgr::~DiagnosticMgr() { Stop(); }
tcu::v1::Json DiagnosticMgr::Invoke(const tcu::v1::Json& request) {
    return impl_->state.Handle(request, tcu::v1::CurrentCaller().role);
}
void DiagnosticMgr::Stop() { impl_->state.Stop(); }
} // namespace tcu::diagnostic::service

#ifdef TCU_DIAGNOSTIC_V2_MAIN
int main(int argc, char** argv) {
    return tcu::v1::RunService<tcu::diagnostic::DiagnosticApi,
                             tcu::diagnostic::service::DiagnosticMgr>(argc, argv);
}
#endif
