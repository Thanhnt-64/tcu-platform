#include "DiagnosticState.h"
#include "support/Utilities.h"
#include <atomic>
#include <cassert>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sys/stat.h>

// Link with --wrap=fsync: exercise real syscall failure positions without a
// production test hook or pretending that a completed rename can be undone.
namespace {
std::atomic<unsigned> failSync{0};
}
extern "C" int __real_fsync(int);
extern "C" int __wrap_fsync(int fd) {
    struct stat status {};
    const auto requested = failSync.load();
    if (::fstat(fd, &status) == 0 &&
        ((requested == 1 && S_ISREG(status.st_mode)) ||
         (requested == 2 && S_ISDIR(status.st_mode)))) {
        failSync = 0;
        errno = EIO;
        return -1;
    }
    return __real_fsync(fd);
}
using namespace tcu::diagnostic;
using tcu::diagnostic::service::DiagnosticState;
namespace {
RequestContext Context() {
    RequestContext request;
    request.request_id = "sync-fault";
    request.call_deadline_mono_ns = tcu::support::NowNs() + 100000000;
    return request;
}
std::string Read(const std::filesystem::path& file) {
    std::ifstream stream(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}
} // namespace
int main() {
    std::string pattern = "/tmp/diagnostic-sync-XXXXXX";
    const auto created = ::mkdtemp(pattern.data());
    assert(created);
    const std::filesystem::path directory(created);
    {
        DiagnosticState state(directory.string());
        auto original = state.GetState(Context(), "TEST_ADMIN");
        assert(original.ready);
        const auto before = Read(directory / "diagnostic.bin");
        ReplaceDtcDatasetRequest update;
        static_cast<RequestContext&>(update) = Context();
        update.expected_revision = 1;
        update.dataset = original.dataset;
        update.dataset.revision = 0;
        update.dataset.dtcs[0].status = 0;
        failSync = 1;
        assert(state.ReplaceDtcDataset(update, "TEST_ADMIN").error == Error::StorageError);
        assert(Read(directory / "diagnostic.bin") == before);
        assert(state.GetState(Context(), "TEST_ADMIN").fixture_revision == 1);
        static_cast<RequestContext&>(update) = Context();
        failSync = 2;
        auto uncertain = state.ReplaceDtcDataset(update, "TEST_ADMIN");
        assert(uncertain.error == Error::OutcomeUncertain && uncertain.fixture_revision == 0);
        assert(Read(directory / "diagnostic.bin") != before);
        assert(!state.GetState(Context(), "TEST_ADMIN").ready);
        ExecutionRequest uds;
        static_cast<RequestContext&>(uds) = Context();
        uds.uds_request = {0x19, 1, 0xff};
        auto failure = state.Execute(uds, "DIAG_BRIDGE");
        assert(failure.error == Error::BackendUnavailable && failure.uds_response.empty());
        ResetFixtureRequest reset;
        static_cast<RequestContext&>(reset) = Context();
        reset.dataset = original.dataset;
        reset.dataset.revision = 0;
        reset.confirm_reinitialize = true;
        assert(state.ResetFixture(reset, "TEST_ADMIN").error == Error::Ok);
        assert(state.GetState(Context(), "TEST_ADMIN").ready);
    }
    std::filesystem::remove_all(directory);
    std::cout << "PASS real pre-rename file sync failure preserves bytes; post-rename directory "
                 "sync failure is uncertain/NOT_READY\n";
}
