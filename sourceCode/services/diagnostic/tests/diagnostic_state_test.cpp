#include "DiagnosticState.h"
#include <atomic>
#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>
#include <cstdlib>

using tcu::diagnostic::service::DiagnosticState;
using Json = DiagnosticState::Json;
namespace {
std::int64_t Now() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
Json Request(const std::string& operation) {
    return {{"api_major", 1}, {"operation", operation}, {"request_id", "unit-request"},
            {"call_deadline_mono_ns", std::to_string(Now() + 100000000)}};
}
Json Admin(DiagnosticState& state, const std::string& operation, Json fields = Json::object()) {
    auto request = Request(operation);
    request.update(fields);
    return state.Handle(request, "TEST_ADMIN");
}
Json Uds(DiagnosticState& state, const std::string& bytes, const std::string& addressing = "PHYSICAL") {
    auto request = Request("Execute");
    request.update({{"target", "CURRENT_TCU"}, {"addressing", addressing}, {"uds_hex", bytes}});
    return state.Handle(request, "DIAG_BRIDGE");
}
void Wire(DiagnosticState& state, const std::string& request, const std::string& expected, const std::string& addressing = "PHYSICAL") {
    auto reply = Uds(state, request, addressing);
    if (reply.at("error") != "OK" || reply.at("suppressed") != false || reply.at("uds_hex") != expected) {
        std::cerr << request << " => " << reply.dump() << ", expected " << expected << '\n';
        std::abort();
    }
}
struct Directory {
    std::filesystem::path path;
    Directory() {
        std::filesystem::create_directories("build/v1");
        std::string pattern = "build/v1/diag-unit-XXXXXX";
        char* created = mkdtemp(pattern.data());
        assert(created);
        path = std::filesystem::absolute(created);
    }
    ~Directory() { std::filesystem::remove_all(path); }
};
}

int main() {
    Directory temporary;
    Json initialDataset;
    {
        DiagnosticState state(temporary.path.string());
        auto view = Admin(state, "GetState");
        assert(view.at("ready") == true && view.at("revision") == 1);
        initialDataset = view.at("dataset");
        Wire(state, "22F190", "62F19054435544454D4F30303030303030303031");
        Wire(state, "22F189", "62F18930302E30312E3030");
        Wire(state, "2201000101", "6201002EE001010000002A");
        Wire(state, "2201000101", "6201002EE001010000002A");
        Wire(state, "220100DEAD0101", "6201002EE001010000002A");
        Wire(state, "2201000100", "6201002EE001002EE0");
        Wire(state, "220100F304", "6201002EE0");
        for (const auto* malformed : {"22", "2201", "2201000100010001000100"}) Wire(state, malformed, "7F2213");
        for (const auto* undefined : {"22DEAD", "22F300", "220100F300", "22DEADF300"}) Wire(state, undefined, "7F2231");
        Wire(state, "2C01F30001000102", "6C01F300");
        Wire(state, "22F300", "62F3002EE0");
        Wire(state, "2C01F30001010104", "6C01F300");
        Wire(state, "22F300", "62F3002EE00000002A");
        Wire(state, "2C01F30001000002", "7F2C31");
        Wire(state, "2C01F30001000201", "7F2C31");
        Wire(state, "2C01F301F3000102", "7F2C31");
        Wire(state, "2C01F302F1900104F1890402", "6C01F302");
        Wire(state, "22F302", "62F302544355443031");
        Wire(state, "2C01F302F190010101000002", "7F2C31");
        Wire(state, "22F302", "62F302544355443031");
        Wire(state, "22F300", "62F3002EE00000002A");
        Wire(state, "2C03F300", "6C03F300");
        Wire(state, "2C03F300", "6C03F300");
        Wire(state, "22F300", "7F2231");
        Wire(state, "2C03F304", "6C03F304");
        Wire(state, "2C030100", "7F2C31");
        Wire(state, "2C03", "6C03");
        Wire(state, "2C03", "6C03");
        Wire(state, "2C02F300110001", "7F2C12");
        Wire(state, "2C01F300010001", "7F2C13");
        std::string definition = "2C01F303";
        for (int i = 0; i < 8; ++i) definition += "01010104";
        Wire(state, definition, "6C01F303");
        Wire(state, "2C01F30301010104", "7F2C31");
        std::string dynamic = "62F303";
        for (int i = 0; i < 8; ++i) dynamic += "0000002A";
        Wire(state, "22F303", dynamic);
        Wire(state, "22F303F303F303F303", "7F2214");
        const std::vector<std::pair<std::string, std::string>> dtcVectors{
            {"1901FF", "590109010003"}, {"190101", "590109010002"}, {"190108", "590109010002"},
            {"190100", "590109010000"}, {"190180", "590109010000"},
            {"1902FF", "590209012345090ABCDE0811223301"}, {"190201", "5902090123450911223301"},
            {"190208", "590209012345090ABCDE08"}, {"190200", "590209"}, {"190280", "590209"},
            {"1903", "5903012345010ABCDE02"}, {"190300", "7F1913"}, {"1901", "7F1913"},
            {"190401234501", "7F1912"}};
        for (const auto& vector : dtcVectors) Wire(state, vector.first, vector.second);
        Wire(state, "1003", "7F1011");
        Wire(state, "1101", "7F1111");
        Wire(state, "1981", "7F1913");
        Wire(state, "1981", "7F1913", "FUNCTIONAL");
        assert(Uds(state, "1003", "FUNCTIONAL").at("suppressed") == true);
        assert(Uds(state, "1904", "FUNCTIONAL").at("suppressed") == true);
        assert(Uds(state, "22DEAD", "FUNCTIONAL").at("suppressed") == true);
        assert(Uds(state, "1981FF").at("suppressed") == true);
        assert(Uds(state, "2C81F30001000102").at("suppressed") == true);
        Wire(state, "22F300", "62F3002EE0");
        auto changed = Admin(state, "SetLiveFixture", {{"expected_live_revision", 1}, {"supply_voltage_mv", 11000}, {"boot_counter", 42}});
        assert(changed.at("error") == "OK");
        Wire(state, "22F300", "62F3002AF8");
        auto data = Admin(state, "GetState").at("dataset");
        assert(data.at("dtcs").at(0).at("captures").at(0).at("fields").at("0100") == "2EE0");
        data["dtcs"][0]["status"] = 0;
        data.erase("revision");
        auto updated = Admin(state, "ReplaceDtcDataset", {{"expected_revision", 1}, {"dataset", data}});
        assert(updated.at("error") == "OK" && updated.at("fixture_revision") == 2);
        Wire(state, "1901FF", "590109010002");
        Wire(state, "1903", "5903012345010ABCDE02");
        auto invalid = data;
        invalid["dtcs"][0]["captures"][0]["fields"]["0100"] = "0000";
        assert(Admin(state, "ReplaceDtcDataset", {{"expected_revision", 2}, {"dataset", invalid}}).at("error") == "INVALID_ARGUMENT");
        assert(Admin(state, "GetState").at("revision") == 2);
        invalid = data; invalid["dtcs"][2]["status"] = 2;
        assert(Admin(state, "ReplaceDtcDataset", {{"expected_revision", 2}, {"dataset", invalid}}).at("error") == "INVALID_ARGUMENT");
        assert(Admin(state, "ReplaceDtcDataset", {{"expected_revision", 1}, {"dataset", data}}).at("error") == "REVISION_CONFLICT");
        assert(Admin(state, "ConfigureFaults", {{"fail_next_commit", true}}).at("error") == "OK");
        data["dtcs"][0]["status"] = 9;
        assert(Admin(state, "ReplaceDtcDataset", {{"expected_revision", 2}, {"dataset", data}}).at("error") == "STORAGE_ERROR");
        assert(Admin(state, "GetState").at("revision") == 2);
        Wire(state, "1901FF", "590109010002");
        assert(Admin(state, "SetLiveFixture", {{"expected_live_revision", 2}, {"supply_voltage_mv", 0}, {"boot_counter", 0}, {"quality", "NOT_READY"}}).at("error") == "OK");
        assert(Uds(state, "220100").at("error") == "BACKEND_UNAVAILABLE");
        Wire(state, "2201", "7F2213");
        Wire(state, "220100F301", "7F2231");
        Wire(state, "22F303F303F303F303", "7F2214");
        Wire(state, "22F190", "62F19054435544454D4F30303030303030303031");
        auto expired = Request("SetLiveFixture");
        expired.update({{"expected_live_revision", 3}, {"supply_voltage_mv", 1}, {"boot_counter", 1}, {"call_deadline_mono_ns", std::to_string(Now() - 1)}});
        assert(state.Handle(expired, "TEST_ADMIN").at("error") == "API_DEADLINE_EXCEEDED");
        assert(Admin(state, "GetState").at("live_revision") == 3);
        auto forbidden = Request("Execute");
        forbidden.update({{"target", "CURRENT_TCU"}, {"addressing", "PHYSICAL"}, {"uds_hex", "22F190"}});
        assert(state.Handle(forbidden, "TESTER").at("error") == "ACCESS_DENIED");
        forbidden["target"] = "ECU_A";
        assert(state.Handle(forbidden, "DIAG_BRIDGE").at("error") == "INVALID_ARGUMENT");
        std::cout << "PASS local DID/DTC/2C/suppression/bounds/auth/deadline/commit rollback vectors\n";
    }
    {
        DiagnosticState restarted(temporary.path.string());
        Wire(restarted, "1901FF", "590109010002");
        Wire(restarted, "1903", "5903012345010ABCDE02");
        Wire(restarted, "2201000101", "6201002EE001010000002A");
        Wire(restarted, "22F300", "7F2231");
        assert(Admin(restarted, "GetState").at("revision") == 2);
        std::atomic<bool> bad{false};
        std::vector<std::thread> readers;
        for (int thread = 0; thread < 4; ++thread) readers.emplace_back([&] {
            for (int i = 0; i < 20; ++i) {
                auto value = Uds(restarted, "1903");
                if (value.at("error") != "OK" || value.at("uds_hex") != "5903012345010ABCDE02") bad = true;
            }
        });
        for (auto& reader : readers) reader.join();
        assert(!bad);
        auto original = Admin(restarted, "GetState").at("dataset");
        auto replacement = original;
        replacement["dtcs"][0]["captures"][0]["number"] = 3;
        replacement["dtcs"][1]["captures"] = Json::array();
        original.erase("revision"); replacement.erase("revision");
        readers.clear();
        for (int thread = 0; thread < 2; ++thread) readers.emplace_back([&] {
            for (int i = 0; i < 40; ++i) {
                auto value = Uds(restarted, "1903");
                if (value.at("error") != "OK" ||
                    (value.at("uds_hex") != "5903012345010ABCDE02" && value.at("uds_hex") != "590301234503")) bad = true;
            }
        });
        for (std::uint64_t i = 0; i < 10; ++i) {
            auto value = Admin(restarted, "ReplaceDtcDataset",
                               {{"expected_revision", 2 + i}, {"dataset", i % 2 ? original : replacement}});
            assert(value.at("error") == "OK" && value.at("fixture_revision") == 3 + i);
        }
        for (auto& reader : readers) reader.join();
        assert(!bad);
        std::cout << "PASS durable restart, volatile reset and coherent concurrent DTC views\n";
    }
    {
        std::ofstream corrupt(temporary.path / "diagnostic.sqlite", std::ios::binary | std::ios::trunc);
        corrupt << "deliberately corrupt test state";
    }
    {
        DiagnosticState corrupt(temporary.path.string());
        assert(Admin(corrupt, "GetCapabilities").at("ready") == false);
        auto failure = Uds(corrupt, "1901FF");
        assert(failure.at("error") == "BACKEND_UNAVAILABLE" && failure.at("uds_hex").is_null());
        Wire(corrupt, "1901", "7F1913");
        Wire(corrupt, "1904", "7F1912");
        auto proposed = initialDataset;
        assert(Admin(corrupt, "ResetFixture", {{"expected_revision", 0}, {"dataset", proposed}}).at("error") == "INVALID_ARGUMENT");
        assert(Admin(corrupt, "ConfigureFaults", {{"fail_next_commit", true}}).at("error") == "OK");
        assert(Admin(corrupt, "ResetFixture", {{"expected_revision", 0}, {"confirm_reinitialize", true}, {"dataset", proposed}}).at("error") == "STORAGE_ERROR");
        assert(Admin(corrupt, "GetCapabilities").at("ready") == false);
        std::ifstream original(temporary.path / "diagnostic.sqlite", std::ios::binary);
        const std::string bytes{std::istreambuf_iterator<char>(original), std::istreambuf_iterator<char>()};
        assert(bytes == "deliberately corrupt test state");
        auto recovered = Admin(corrupt, "ResetFixture", {{"expected_revision", 0}, {"confirm_reinitialize", true}, {"dataset", proposed}});
        assert(recovered.at("error") == "OK" && recovered.at("fixture_revision") == 1);
        auto view = Admin(corrupt, "GetState");
        assert(view.at("ready") == true && view.at("recovery_backup").is_string());
        assert(std::filesystem::exists(temporary.path / view.at("recovery_backup").get<std::string>()));
        Wire(corrupt, "1901FF", "590109010003");
        Wire(corrupt, "22F300", "7F2231");
        std::cout << "PASS corrupt existing store fails closed, malformed UDS precedence preserved\n";
    }
    {
        Directory oversized;
        const auto file = oversized.path / "diagnostic.sqlite";
        {
            std::ofstream stream(file, std::ios::binary);
            stream.seekp(1024 * 1024);
            stream.put('\0');
        }
        DiagnosticState state(oversized.path.string());
        assert(Admin(state, "GetCapabilities").at("ready") == false);
        assert(std::filesystem::file_size(file) == 1024 * 1024 + 1);
        assert(Uds(state, "1901FF").at("error") == "BACKEND_UNAVAILABLE");
        Wire(state, "1901", "7F1913");
        std::cout << "PASS oversized existing database rejected before load, no implicit reseed\n";
    }
    {
        Directory limits;
        DiagnosticState state(limits.path.string());
        auto full = initialDataset;
        full.erase("revision");
        const auto captured = initialDataset.at("dtcs").at(0).at("captures").at(0);
        for (auto& dtc : full["dtcs"]) {
            dtc["captures"] = Json::array();
            for (int number = 1; number <= 4; ++number) {
                auto record = captured; record["number"] = number;
                dtc["captures"].push_back(record);
            }
        }
        assert(Admin(state, "ResetFixture", {{"expected_revision", 1}, {"dataset", full}}).at("error") == "OK");
        Wire(state, "1903", "5903012345010123450201234503012345040ABCDE010ABCDE020ABCDE030ABCDE0411223301112233021122330311223304");
        auto invalid = full;
        invalid["dtcs"][0]["captures"].push_back(captured);
        assert(Admin(state, "ReplaceDtcDataset", {{"expected_revision", 2}, {"dataset", invalid}}).at("error") == "INVALID_ARGUMENT");
        invalid = full;
        invalid["dtcs"][0]["captures"][1]["number"] = 1;
        assert(Admin(state, "ReplaceDtcDataset", {{"expected_revision", 2}, {"dataset", invalid}}).at("error") == "INVALID_ARGUMENT");
        invalid = full;
        invalid["dtcs"][2]["code"] = "123456";
        assert(Admin(state, "ReplaceDtcDataset", {{"expected_revision", 2}, {"dataset", invalid}}).at("error") == "INVALID_ARGUMENT");
        invalid = full;
        invalid["dtcs"][2]["captures"][0]["fields"]["0101"] = "000000";
        assert(Admin(state, "ReplaceDtcDataset", {{"expected_revision", 2}, {"dataset", invalid}}).at("error") == "INVALID_ARGUMENT");
        assert(Admin(state, "GetState").at("revision") == 2);
        assert(Admin(state, "SetLiveFixture", {{"expected_live_revision", 2}, {"supply_voltage_mv", 0}, {"boot_counter", 0}}).at("error") == "OK");
        Wire(state, "2201000101", "6201000000010100000000");
        assert(Uds(state, "22" + std::string(128, '0')).at("error") == "INVALID_ARGUMENT");
        std::cout << "PASS twelve-capture capacity, dataset rejection atomicity and zero-value encoding\n";
    }
}
