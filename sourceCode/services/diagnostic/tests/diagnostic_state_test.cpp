#include "DiagnosticState.h"
#include "support/Utilities.h"
#include <atomic>
#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>

using namespace tcu::diagnostic;
using tcu::diagnostic::service::DiagnosticState;
namespace {
RequestContext Context() {
    RequestContext request;
    request.request_id = "unit-request";
    request.call_deadline_mono_ns = tcu::support::NowNs() + 100000000;
    return request;
}
template <class T> T Request() {
    T request;
    static_cast<RequestContext&>(request) = Context();
    return request;
}
StateResult State(DiagnosticState& state) {
    return state.GetState(Context(), "TEST_ADMIN");
}
ExecutionResult
Uds(DiagnosticState& state, const std::string& pdu, Addressing addressing = Addressing::Physical) {
    auto request = Request<ExecutionRequest>();
    request.uds_request = tcu::support::ParseHex(pdu);
    request.addressing = addressing;
    return state.Execute(request, "DIAG_BRIDGE");
}
void Wire(DiagnosticState& state,
          const std::string& request,
          const std::string& expected,
          Addressing addressing = Addressing::Physical) {
    const auto result = Uds(state, request, addressing);
    if (result.error != Error::Ok || result.suppressed ||
        tcu::support::UpperHex(result.uds_response) != expected) {
        std::cerr << request << " => error " << static_cast<unsigned>(result.error) << " "
                  << tcu::support::UpperHex(result.uds_response) << ", expected " << expected
                  << '\n';
        std::abort();
    }
}
Result Replace(DiagnosticState& state, Dataset data, std::uint64_t expected) {
    auto request = Request<ReplaceDtcDatasetRequest>();
    request.dataset = std::move(data);
    request.dataset.revision = 0;
    request.expected_revision = expected;
    return state.ReplaceDtcDataset(request, "TEST_ADMIN");
}
Result Reset(DiagnosticState& state, Dataset data, std::uint64_t expected, bool confirm = false) {
    auto request = Request<ResetFixtureRequest>();
    request.dataset = std::move(data);
    request.dataset.revision = 0;
    request.expected_revision = expected;
    request.confirm_reinitialize = confirm;
    return state.ResetFixture(request, "TEST_ADMIN");
}
void Fault(DiagnosticState& state) {
    auto request = Request<ConfigureFaultsRequest>();
    request.fail_next_commit = true;
    assert(state.ConfigureFaults(request, "TEST_ADMIN").error == Error::Ok);
}
std::string FileBytes(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}
struct Directory {
    std::filesystem::path path;
    Directory() {
        std::string pattern = "/tmp/diagnostic-unit-XXXXXX";
        const auto created = ::mkdtemp(pattern.data());
        assert(created);
        path = created;
    }
    ~Directory() {
        std::filesystem::remove_all(path);
    }
};
} // namespace
int main() {
    Directory directory;
    Dataset initial;
    {
        DiagnosticState state(directory.path.string());
        auto view = State(state);
        assert(view.ready && view.fixture_revision == 1);
        initial = view.dataset;
        const std::pair<const char*, const char*> vectors[] = {
            {"22F190", "62F19054435544454D4F30303030303030303031"},
            {"22F189", "62F18930302E30312E3030"},
            {"2201000101", "6201002EE001010000002A"},
            {"220100DEAD0101", "6201002EE001010000002A"},
            {"2201000100", "6201002EE001002EE0"},
            {"220100F304", "6201002EE0"},
            {"22", "7F2213"},
            {"2201", "7F2213"},
            {"2201000100010001000100", "7F2213"},
            {"22DEAD", "7F2231"},
            {"220100F300", "7F2231"},
            {"22DEADF300", "7F2231"},
            {"2C01F30001000102", "6C01F300"},
            {"22F300", "62F3002EE0"},
            {"2C01F30001010104", "6C01F300"},
            {"22F300", "62F3002EE00000002A"},
            {"2C01F30001000002", "7F2C31"},
            {"2C01F30001000201", "7F2C31"},
            {"2C01F301F3000102", "7F2C31"},
            {"2C01F302F1900104F1890402", "6C01F302"},
            {"22F302", "62F302544355443031"},
            {"2C01F302F190010101000002", "7F2C31"},
            {"22F302", "62F302544355443031"},
            {"22F300", "62F3002EE00000002A"},
            {"2C03F300", "6C03F300"},
            {"2C03F300", "6C03F300"},
            {"22F300", "7F2231"},
            {"2C03F304", "6C03F304"},
            {"2C030100", "7F2C31"},
            {"2C03", "6C03"},
            {"2C03", "6C03"},
            {"2C02F300110001", "7F2C12"},
            {"2C01F300010001", "7F2C13"},
            {"1901FF", "590109010003"},
            {"190101", "590109010002"},
            {"190108", "590109010002"},
            {"190100", "590109010000"},
            {"190180", "590109010000"},
            {"1902FF", "590209012345090ABCDE0811223301"},
            {"190201", "5902090123450911223301"},
            {"190208", "590209012345090ABCDE08"},
            {"190200", "590209"},
            {"190280", "590209"},
            {"1903", "5903012345010ABCDE02"},
            {"190300", "7F1913"},
            {"1901", "7F1913"},
            {"190401234501", "7F1912"},
            {"1003", "7F1011"},
            {"1101", "7F1111"},
            {"1981", "7F1913"}};
        for (const auto& vector : vectors)
            Wire(state, vector.first, vector.second);
        Wire(state, "1981", "7F1913", Addressing::Functional);
        for (const auto* request : {"1003", "1904", "22DEAD"}) {
            auto result = Uds(state, request, Addressing::Functional);
            assert(result.error == Error::Ok && result.suppressed && result.uds_response.empty());
        }
        for (const auto* request : {"1981FF", "2C81F30001000102"})
            assert(Uds(state, request).suppressed);
        Wire(state, "22F300", "62F3002EE0");
        std::string definition = "2C01F303", expected = "62F303";
        for (unsigned i = 0; i < 8; ++i) {
            definition += "01010104";
            expected += "0000002A";
        }
        Wire(state, definition, "6C01F303");
        Wire(state, "2C01F30301010104", "7F2C31");
        Wire(state, "22F303", expected);
        Wire(state, "22F303F303F303F303", "7F2214");
        auto live = Request<SetLiveFixtureRequest>();
        live.expected_live_revision = 1;
        live.supply_voltage_mv = 11000;
        assert(state.SetLiveFixture(live, "TEST_ADMIN").error == Error::Ok);
        Wire(state, "22F300", "62F3002AF8");
        assert(State(state).dataset.dtcs[0].captures[0].supply_voltage ==
               initial.dtcs[0].captures[0].supply_voltage);
        auto data = initial;
        data.dtcs[0].status = 0;
        assert(Replace(state, data, 1).fixture_revision == 2);
        Wire(state, "1901FF", "590109010002");
        Wire(state, "1903", "5903012345010ABCDE02");
        auto invalid = data;
        invalid.dtcs[0].captures[0].supply_voltage = {0, 0};
        assert(Replace(state, invalid, 2).error == Error::InvalidArgument);
        invalid = data;
        invalid.dtcs[2].status = 2;
        assert(Replace(state, invalid, 2).error == Error::InvalidArgument);
        assert(Replace(state, data, 1).error == Error::RevisionConflict);
        const auto oldBytes = FileBytes(directory.path / "diagnostic.bin");
        Fault(state);
        data.dtcs[0].status = 9;
        assert(Replace(state, data, 2).error == Error::StorageError);
        assert(State(state).fixture_revision == 2 &&
               FileBytes(directory.path / "diagnostic.bin") == oldBytes);
        live = Request<SetLiveFixtureRequest>();
        live.expected_live_revision = 2;
        live.quality = Quality::NotReady;
        assert(state.SetLiveFixture(live, "TEST_ADMIN").error == Error::Ok);
        assert(Uds(state, "220100").error == Error::BackendUnavailable);
        Wire(state, "2201", "7F2213");
        Wire(state, "220100F301", "7F2231");
        Wire(state, "22F303F303F303F303", "7F2214");
        Wire(state, "22F190", "62F19054435544454D4F30303030303030303031");
        auto expired = Request<SetLiveFixtureRequest>();
        expired.call_deadline_mono_ns = tcu::support::NowNs() - 1;
        assert(state.SetLiveFixture(expired, "TEST_ADMIN").error == Error::ApiDeadlineExceeded);
        assert(State(state).live_revision == 3);
        auto forbidden = Request<ExecutionRequest>();
        forbidden.uds_request = {0x22, 0xf1, 0x90};
        assert(state.Execute(forbidden, "TEST_ADMIN").error == Error::AccessDenied);
        forbidden.target = "ECU_A";
        assert(state.Execute(forbidden, "DIAG_BRIDGE").error == Error::InvalidArgument);
        forbidden.target = "CURRENT_TCU";
        forbidden.uds_request.resize(65);
        assert(state.Execute(forbidden, "DIAG_BRIDGE").error == Error::InvalidArgument);
        assert(state.GetCapabilities(Context(), "DIAG_BRIDGE").error == Error::Ok);
        assert(state.GetState(Context(), "DIAG_BRIDGE").error == Error::AccessDenied);
        std::cout
            << "PASS DTO catalog/goldens/bounds/suppression/quality/auth/CAS/precommit bytes\n";
    }
    {
        DiagnosticState restarted(directory.path.string());
        Wire(restarted, "1901FF", "590109010002");
        Wire(restarted, "1903", "5903012345010ABCDE02");
        Wire(restarted, "2201000101", "6201002EE001010000002A");
        Wire(restarted, "22F300", "7F2231");
        auto original = State(restarted).dataset, replacement = original;
        replacement.dtcs[0].captures[0].number = 3;
        replacement.dtcs[1].captures.clear();
        std::atomic<bool> bad{false};
        std::vector<std::thread> readers;
        for (unsigned thread = 0; thread < 3; ++thread)
            readers.emplace_back([&] {
                for (unsigned i = 0; i < 50; ++i) {
                    const auto result = Uds(restarted, "1903");
                    const auto bytes = tcu::support::UpperHex(result.uds_response);
                    if (result.error != Error::Ok ||
                        (bytes != "5903012345010ABCDE02" && bytes != "590301234503"))
                        bad = true;
                }
            });
        for (std::uint64_t i = 0; i < 10; ++i) {
            auto result = Replace(restarted, i % 2 ? original : replacement, 2 + i);
            assert(result.error == Error::Ok && result.fixture_revision == 3 + i);
        }
        for (auto& reader : readers)
            reader.join();
        assert(!bad);
        // Two writers with the same CAS cannot both commit.
        std::atomic<unsigned> successes{0}, conflicts{0};
        auto writer = [&] {
            const auto result = Replace(restarted, original, 12);
            if (result.error == Error::Ok)
                ++successes;
            if (result.error == Error::RevisionConflict)
                ++conflicts;
        };
        std::thread a(writer), b(writer);
        a.join();
        b.join();
        assert(successes == 1 && conflicts == 1);
        std::cout << "PASS durable restart/volatile reset/coherent readers/CAS racing writers\n";
    }
    {
        std::ofstream stream(directory.path / "diagnostic.bin", std::ios::binary | std::ios::trunc);
        stream << "deliberately corrupt test state";
    }
    {
        DiagnosticState corrupt(directory.path.string());
        assert(!State(corrupt).ready);
        auto result = Uds(corrupt, "1901FF");
        assert(result.error == Error::BackendUnavailable && result.uds_response.empty());
        Wire(corrupt, "1901", "7F1913");
        Wire(corrupt, "1904", "7F1912");
        assert(Reset(corrupt, initial, 0).error == Error::InvalidArgument);
        Fault(corrupt);
        assert(Reset(corrupt, initial, 0, true).error == Error::StorageError);
        assert(FileBytes(directory.path / "diagnostic.bin") == "deliberately corrupt test state");
        assert(Reset(corrupt, initial, 0, true).error == Error::Ok);
        auto view = State(corrupt);
        assert(view.ready && view.fixture_revision == 1 && !view.recovery_backup.empty());
        assert(FileBytes(directory.path / view.recovery_backup) ==
               "deliberately corrupt test state");
        Wire(corrupt, "1901FF", "590109010003");
        std::cout << "PASS corrupt store fail closed/no reseed/explicit bounded recovery\n";
    }
    {
        Directory fullDirectory;
        DiagnosticState fullState(fullDirectory.path.string());
        auto full = initial;
        auto capture = initial.dtcs[0].captures[0];
        for (auto& dtc : full.dtcs) {
            dtc.captures.clear();
            for (unsigned i = 1; i <= 4; ++i) {
                capture.number = i;
                dtc.captures.push_back(capture);
            }
        }
        assert(Reset(fullState, full, 1).error == Error::Ok);
        Wire(fullState,
             "1903",
             "5903012345010123450201234503012345040ABCDE010ABCDE020ABCDE030ABCDE0411223301112233021"
             "122330311223304");
        auto invalid = full;
        invalid.dtcs[0].captures.push_back(capture);
        assert(Replace(fullState, invalid, 2).error == Error::InvalidArgument);
        invalid = full;
        invalid.dtcs[0].captures[1].number = 1;
        assert(Replace(fullState, invalid, 2).error == Error::InvalidArgument);
        invalid = full;
        invalid.dtcs[2].code = 0x123456;
        assert(Replace(fullState, invalid, 2).error == Error::InvalidArgument);
        auto live = Request<SetLiveFixtureRequest>();
        live.expected_live_revision = 2;
        live.supply_voltage_mv = 0;
        live.boot_counter = 0;
        assert(fullState.SetLiveFixture(live, "TEST_ADMIN").error == Error::Ok);
        Wire(fullState, "2201000101", "6201000000010100000000");
        // A valid-field bit flip must fail checksum rather than silently change a status.
        auto bytes = FileBytes(fullDirectory.path / "diagnostic.bin");
        bytes[15] ^= 1;
        {
            std::ofstream stream(fullDirectory.path / "diagnostic.bin",
                                 std::ios::binary | std::ios::trunc);
            stream.write(bytes.data(), bytes.size());
        }
        assert(!State(fullState).ready);
        const auto encoded = codec::EncodeDataset(full);
        assert(codec::DecodeDataset(encoded).dtcs.size() == 3);
        auto trailing = encoded;
        trailing.push_back(0);
        bool rejected = false;
        try {
            (void)codec::DecodeDataset(trailing);
        } catch (const std::exception&) {
            rejected = true;
        }
        assert(rejected);
        std::cout << "PASS12-capture capacity/rejection/zeros/checksum/bounded codec\n";
    }
    {
        Directory oversized;
        {
            std::ofstream stream(oversized.path / "diagnostic.bin", std::ios::binary);
            stream.seekp(16384);
            stream.put('\0');
        }
        DiagnosticState state(oversized.path.string());
        assert(!State(state).ready);
        assert(std::filesystem::file_size(oversized.path / "diagnostic.bin") == 16385);
        assert(Reset(state, initial, 0, true).error == Error::ResourceExhausted);
        std::cout << "PASS oversized snapshot rejected without reseed/unbounded quarantine\n";
    }
    {
        Directory artifacts;
        for (unsigned i = 0; i < 16; ++i) {
            std::ofstream stream(artifacts.path /
                                 ("diagnostic.bin.quarantine-" + std::to_string(i)));
            stream << "bounded corruption evidence";
        }
        {
            std::ofstream stream(artifacts.path / "diagnostic.bin");
            stream << "corrupt";
        }
        DiagnosticState state(artifacts.path.string());
        assert(Reset(state, initial, 0, true).error == Error::ResourceExhausted);
        assert(FileBytes(artifacts.path / "diagnostic.bin") == "corrupt");
        assert(std::distance(std::filesystem::directory_iterator(artifacts.path),
                             std::filesystem::directory_iterator{}) == 17);
        std::cout
            << "PASS recovery artifact quota preserves originals without creating more evidence\n";
    }
    {
        Directory emptyStore;
        { std::ofstream stream(emptyStore.path / "diagnostic.bin"); }
        DiagnosticState state(emptyStore.path.string());
        assert(!State(state).ready &&
               std::filesystem::file_size(emptyStore.path / "diagnostic.bin") == 0);
        Directory links;
        std::filesystem::create_symlink(emptyStore.path / "diagnostic.bin",
                                        links.path / "diagnostic.bin");
        DiagnosticState linked(links.path.string());
        assert(!State(linked).ready);
        assert(Reset(linked, initial, 0, true).error == Error::ResourceExhausted);
        std::cout << "PASS empty existing snapshot and symlink fail closed without reseed\n";
    }
}
