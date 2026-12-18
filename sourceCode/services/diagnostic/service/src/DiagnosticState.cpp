#include "DiagnosticState.h"
#include <sqlite3.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <map>
#include <mutex>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

namespace tcu::diagnostic::service {
namespace {
using Json = nlohmann::json;
using Bytes = std::vector<std::uint8_t>;
constexpr std::int64_t ms = 1000000;
constexpr std::size_t maximumStoreBytes = 16384;
constexpr std::uintmax_t maximumDatabaseFileBytes = 1024 * 1024;
constexpr std::size_t maximumRecoveryFiles = 16;
constexpr std::array<const char*, 3> dtcCodes{{"012345", "0ABCDE", "112233"}};
struct Failure : std::runtime_error {
    std::string code;
    Failure(std::string c, const char* detail) : std::runtime_error(detail), code(std::move(c)) {}
};
void Require(bool ok, const char* detail) {
    if (!ok) throw Failure("INVALID_ARGUMENT", detail);
}
std::int64_t Now() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
std::uint64_t Unsigned(const Json& value, std::uint64_t maximum = std::numeric_limits<std::int64_t>::max()) {
    Require(value.is_number_unsigned() || (value.is_number_integer() && value.get<std::int64_t>() >= 0), "Unsigned integer required");
    const auto number = value.get<std::uint64_t>();
    Require(number <= maximum, "Integer outside selected range");
    return number;
}
std::int64_t Deadline(const Json& value) {
    Require(value.is_string(), "Absolute monotonic deadline must be a decimal string");
    const auto text = value.get<std::string>();
    Require(!text.empty() && text.size() <= 19 && std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; }), "Invalid monotonic deadline");
    std::size_t used = 0;
    const auto number = std::stoll(text, &used);
    Require(used == text.size(), "Invalid monotonic deadline");
    return number;
}
std::string Identifier(const Json& value) {
    Require(value.is_string(), "Identifier string required");
    auto text = value.get<std::string>();
    Require(!text.empty() && text.size() <= 64 && std::all_of(text.begin(), text.end(), [](unsigned char c) { return c >= 0x21 && c <= 0x7e; }), "Identifier outside selected bounds");
    return text;
}
void Keys(const Json& value, std::initializer_list<const char*> allowed) {
    Require(value.is_object(), "Object required");
    for (const auto& item : value.items()) {
        Require(std::any_of(allowed.begin(), allowed.end(), [&](const char* name) { return item.key() == name; }), "Unknown field in fixture schema");
    }
}
Bytes ParseHex(const Json& value, std::size_t maximum = 64) {
    Require(value.is_string(), "Hex string required");
    const auto text = value.get<std::string>();
    Require(text.size() % 2 == 0 && text.size() <= maximum * 2, "Hex payload outside selected bounds");
    const auto nibble = [](char c) -> unsigned {
        if (c >= '0' && c <= '9') return static_cast<unsigned>(c - '0');
        if (c >= 'A' && c <= 'F') return static_cast<unsigned>(c - 'A' + 10);
        throw Failure("INVALID_ARGUMENT", "Payload hex must be uppercase without separators");
    };
    Bytes result;
    for (std::size_t i = 0; i < text.size(); i += 2)
        result.push_back(static_cast<std::uint8_t>((nibble(text[i]) << 4) | nibble(text[i + 1])));
    return result;
}
std::string Hex(const Bytes& value) {
    constexpr char digits[] = "0123456789ABCDEF";
    std::string text;
    for (auto byte : value) { text.push_back(digits[byte >> 4]); text.push_back(digits[byte & 15]); }
    return text;
}
Bytes NumberBytes(std::uint64_t number, unsigned size) {
    Bytes result(size);
    while (size) { result[--size] = number & 255; number >>= 8; }
    return result;
}
void Append(Bytes& target, const Bytes& bytes) { target.insert(target.end(), bytes.begin(), bytes.end()); }
unsigned Did(const Bytes& bytes, std::size_t offset) {
    return (static_cast<unsigned>(bytes.at(offset)) << 8) | bytes.at(offset + 1);
}
std::string DidText(unsigned did) { return Hex(NumberBytes(did, 2)); }
std::map<unsigned, std::size_t> StaticLengths() { return {{0xf190, 17}, {0xf189, 8}, {0x0100, 2}, {0x0101, 4}}; }
Json Capture(unsigned number) {
    return {{"number", number}, {"catalog_version", 1}, {"fixture_revision", 1},
            {"fields", {{"0100", "2EE0"}, {"0101", "0000002A"}}}};
}
Json InitialDataset(std::uint64_t revision) {
    return {{"schema_version", 1}, {"catalog_version", 1}, {"revision", revision},
            {"dtcs", Json::array({{{"code", "012345"}, {"status", 9}, {"captures", Json::array({Capture(1)})}},
                                  {{"code", "0ABCDE"}, {"status", 8}, {"captures", Json::array({Capture(2)})}},
                                  {{"code", "112233"}, {"status", 1}, {"captures", Json::array()}}})}};
}
Json ValidateDataset(const Json& input, std::uint64_t revision) {
    Keys(input, {"schema_version", "catalog_version", "revision", "dtcs"});
    Require(Unsigned(input.at("schema_version"), 1) == 1 && Unsigned(input.at("catalog_version"), 1) == 1, "Unsupported dataset schema/catalog version");
    if (input.contains("revision")) Require(Unsigned(input.at("revision")) == revision, "Dataset revision mismatch");
    const auto& items = input.at("dtcs");
    Require(items.is_array() && items.size() == dtcCodes.size(), "All three configured DTCs are required");
    std::map<std::string, Json> normalized;
    for (const auto& item : items) {
        Keys(item, {"code", "status", "captures"});
        const auto code = item.at("code").get<std::string>();
        Require(std::find(dtcCodes.begin(), dtcCodes.end(), code) != dtcCodes.end() && !normalized.count(code), "Unknown or duplicate DTC");
        const auto status = Unsigned(item.at("status"), 9);
        Require((status & ~9ULL) == 0, "Unsupported DTC status bit");
        const auto& captures = item.at("captures");
        Require(captures.is_array() && captures.size() <= 4, "At most four captures per DTC");
        std::map<unsigned, Json> ordered;
        for (const auto& capture : captures) {
            Keys(capture, {"number", "catalog_version", "fixture_revision", "fields"});
            const auto number = static_cast<unsigned>(Unsigned(capture.at("number"), 254));
            Require(number && !ordered.count(number), "Snapshot number must be unique and within01..FE");
            Require(Unsigned(capture.at("catalog_version"), 1) == 1 && Unsigned(capture.at("fixture_revision")) > 0, "Invalid capture metadata");
            const auto& fields = capture.at("fields");
            Keys(fields, {"0100", "0101"});
            Require(fields.size() == 2 && ParseHex(fields.at("0100")).size() == 2 && ParseHex(fields.at("0101")).size() == 4, "Capture fields must contain exact0100/0101 bytes");
            ordered.emplace(number, Json{{"number", number}, {"catalog_version", 1},
                                        {"fixture_revision", Unsigned(capture.at("fixture_revision"))}, {"fields", fields}});
        }
        Json result = Json::array();
        for (auto& entry : ordered) result.push_back(std::move(entry.second));
        normalized.emplace(code, Json{{"code", code}, {"status", status}, {"captures", std::move(result)}});
    }
    Json result{{"schema_version", 1}, {"catalog_version", 1}, {"revision", revision}, {"dtcs", Json::array()}};
    for (auto& entry : normalized) result["dtcs"].push_back(std::move(entry.second));
    Require(result.dump().size() <= maximumStoreBytes, "Dataset exceeds storage bound");
    return result;
}
class Statement {
  public:
    Statement(sqlite3* database, const char* sql) {
        if (sqlite3_prepare_v2(database, sql, -1, &value_, nullptr) != SQLITE_OK)
            throw Failure("BACKEND_UNAVAILABLE", "Diagnostic store query unavailable");
    }
    ~Statement() { sqlite3_finalize(value_); }
    sqlite3_stmt* get() const { return value_; }
  private:
    sqlite3_stmt* value_ = nullptr;
};
void Sql(sqlite3* database, const char* text) {
    if (sqlite3_exec(database, text, nullptr, nullptr, nullptr) != SQLITE_OK)
        throw Failure("BACKEND_UNAVAILABLE", "Diagnostic store transaction unavailable");
}
} // namespace

struct DiagnosticState::Impl {
    struct Range { unsigned source, position, size; };
    std::mutex mutex;
    std::atomic<bool> stopped{false};
    // Accessed only by the handler holding mutex or during construction.
    // SQLite invokes the progress callback synchronously on that same thread.
    std::int64_t sqlDeadline = 0;
    sqlite3* database = nullptr;
    std::filesystem::path stateFile;
    std::string recoveryBackup;
    Json dataset = nullptr;
    bool ready = false, failNextCommit = false;
    std::string reason = "Diagnostic store not initialized";
    std::uint64_t liveRevision = 1;
    unsigned voltage = 12000;
    std::uint32_t counter = 42;
    bool liveReady = true;
    std::map<unsigned, std::vector<Range>> definitions;

    explicit Impl(const std::string& directory) {
        sqlDeadline = Now() + 1000 * ms;
        try {
            Require(!directory.empty(), "TCU_DIAG_STATE_DIR must be explicitly configured");
            const std::filesystem::path root(directory), file = root / "diagnostic.sqlite";
            if (!std::filesystem::exists(root)) std::filesystem::create_directories(root);
            Require(std::filesystem::is_directory(root), "State directory is not a directory");
            stateFile = file;
            const bool exists = std::filesystem::exists(file);
            if (exists) CheckFileBounds();
            else Require(std::filesystem::is_empty(root), "First initialization requires an empty isolated state directory");
            if (sqlite3_open_v2(file.c_str(), &database, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr) != SQLITE_OK)
                throw Failure("BACKEND_UNAVAILABLE", "Diagnostic store could not be opened");
            ConfigureDatabase();
            if (!exists) {
                Sql(database, "BEGIN IMMEDIATE;");
                try {
                    Sql(database, "PRAGMA user_version=1;");
                    Sql(database, "CREATE TABLE diagnostic_state(id INTEGER PRIMARY KEY CHECK(id=1), payload TEXT NOT NULL CHECK(length(payload)<=16384));");
                    Store(InitialDataset(1), true);
                    Sql(database, "COMMIT;");
                } catch (...) { sqlite3_exec(database, "ROLLBACK;", nullptr, nullptr, nullptr); throw; }
            }
            Reload();
        } catch (const std::exception&) { ready = false; reason = "Diagnostic store unavailable or invalid; no implicit reseed"; }
        sqlDeadline = 0;
    }
    ~Impl() { if (database) sqlite3_close(database); }
    void Check(std::int64_t deadline) const {
        if (stopped) throw Failure("UNAVAILABLE", "Diagnostic service is stopping");
        if (Now() >= deadline) throw Failure("API_DEADLINE_EXCEEDED", "Local call deadline exhausted before action");
    }
    void CheckFileBounds() const {
        const std::array<std::string, 4> extensions{{"", "-journal", "-wal", "-shm"}};
        for (const auto& extension : extensions) {
            const auto file = std::filesystem::path(stateFile.string() + extension);
            if (!std::filesystem::exists(file)) {
                Require(!extension.empty(), "Diagnostic store disappeared");
                continue;
            }
            Require(std::filesystem::symlink_status(file).type() == std::filesystem::file_type::regular,
                    "Diagnostic store must be an isolated regular file");
            const auto size = std::filesystem::file_size(file);
            Require(size <= maximumDatabaseFileBytes && (!extension.empty() || size >= 100),
                    "Diagnostic store file is empty or exceeds1MiB");
        }
    }
    static int Progress(void* context) noexcept {
        const auto& self = *static_cast<Impl*>(context);
        return self.stopped.load() || (self.sqlDeadline && Now() >= self.sqlDeadline);
    }
    void ConfigureDatabase() {
        sqlite3_busy_timeout(database, 20);
        sqlite3_progress_handler(database, 1000, Progress, this);
        sqlite3_limit(database, SQLITE_LIMIT_LENGTH, static_cast<int>(maximumStoreBytes + 1024));
        sqlite3_limit(database, SQLITE_LIMIT_SQL_LENGTH, 65536);
        sqlite3_limit(database, SQLITE_LIMIT_ATTACHED, 0);
        Sql(database, "PRAGMA synchronous=FULL;");
        Sql(database, "PRAGMA journal_mode=DELETE;");
        Statement pages(database, "PRAGMA page_size;");
        if (sqlite3_step(pages.get()) != SQLITE_ROW)
            throw Failure("BACKEND_UNAVAILABLE", "Diagnostic store page size unavailable");
        const auto pageSize = sqlite3_column_int(pages.get(), 0);
        Require(pageSize >= 512 && pageSize <= 65536 && (pageSize & (pageSize - 1)) == 0,
                "Unexpected SQLite page size");
        const auto limit = maximumDatabaseFileBytes / static_cast<unsigned>(pageSize);
        const auto pragma = "PRAGMA max_page_count=" + std::to_string(limit) + ";";
        Statement bound(database, pragma.c_str());
        if (sqlite3_step(bound.get()) != SQLITE_ROW || sqlite3_column_int64(bound.get(), 0) > static_cast<sqlite3_int64>(limit))
            throw Failure("BACKEND_UNAVAILABLE", "Diagnostic store file bound unavailable");
    }
    void Store(const Json& proposed, bool insert) {
        Statement statement(database, insert ? "INSERT INTO diagnostic_state(id,payload) VALUES(1,?);" : "UPDATE diagnostic_state SET payload=? WHERE id=1;");
        const auto payload = proposed.dump();
        if (sqlite3_bind_text(statement.get(), 1, payload.c_str(), static_cast<int>(payload.size()), SQLITE_TRANSIENT) != SQLITE_OK || sqlite3_step(statement.get()) != SQLITE_DONE)
            throw Failure("BACKEND_UNAVAILABLE", "Diagnostic store write failed");
        if (!insert && sqlite3_changes(database) != 1) throw Failure("BACKEND_UNAVAILABLE", "Diagnostic store row missing");
    }
    void Reload() {
        try {
            if (!database) throw Failure("BACKEND_UNAVAILABLE", "Diagnostic store unavailable");
            CheckFileBounds();
            Statement version(database, "PRAGMA user_version;");
            if (sqlite3_step(version.get()) != SQLITE_ROW || sqlite3_column_int(version.get(), 0) != 1)
                throw Failure("BACKEND_UNAVAILABLE", "Unexpected diagnostic schema version");
            Statement check(database, "PRAGMA quick_check(1);");
            if (sqlite3_step(check.get()) != SQLITE_ROW || std::string(reinterpret_cast<const char*>(sqlite3_column_text(check.get(), 0))) != "ok")
                throw Failure("BACKEND_UNAVAILABLE", "Diagnostic store integrity failure");
            Statement statement(database, "SELECT payload FROM diagnostic_state WHERE id=1;");
            if (sqlite3_step(statement.get()) != SQLITE_ROW) throw Failure("BACKEND_UNAVAILABLE", "Diagnostic dataset missing");
            const auto size = sqlite3_column_bytes(statement.get(), 0);
            if (size <= 0 || static_cast<std::size_t>(size) > maximumStoreBytes)
                throw Failure("BACKEND_UNAVAILABLE", "Diagnostic dataset outside bounds");
            const auto* text = sqlite3_column_text(statement.get(), 0);
            const auto parsed = Json::parse(text, text + size);
            const auto revision = Unsigned(parsed.at("revision"));
            Require(revision > 0, "Stored revision must be positive");
            dataset = ValidateDataset(parsed, revision);
            ready = true;
            reason.clear();
        } catch (...) { ready = false; reason = "Diagnostic store unavailable or invalid; no implicit reseed"; throw Failure("BACKEND_UNAVAILABLE", "Diagnostic DTC data is not ready"); }
    }
    void Recover(const Json& proposed, std::int64_t deadline) {
        Require(!stateFile.empty(), "Explicit configured state directory required for recovery");
        Check(deadline);
        std::size_t artifacts = 0;
        for (const auto& entry : std::filesystem::directory_iterator(stateFile.parent_path())) {
            const auto name = entry.path().filename().string();
            if (name.find(stateFile.filename().string()) == 0 &&
                (name.find(".quarantine-") != std::string::npos || name.find(".reset-failed-") != std::string::npos)) ++artifacts;
        }
        // Reserve up to four original sidecars and four failed replacement
        // sidecars without silently deleting earlier corruption evidence.
        if (artifacts > maximumRecoveryFiles - 8)
            throw Failure("RESOURCE_EXHAUSTED", "Diagnostic recovery artifacts require explicit sandbox cleanup");
        if (database) { sqlite3_close(database); database = nullptr; }
        const auto suffix = std::to_string(Now());
        std::vector<std::pair<std::filesystem::path, std::filesystem::path>> backups;
        const std::array<std::string, 4> extensions{{"", "-journal", "-wal", "-shm"}};
        try {
            for (const auto& extension : extensions) {
                const auto from = std::filesystem::path(stateFile.string() + extension);
                const auto to = std::filesystem::path(from.string() + ".quarantine-" + suffix);
                if (std::filesystem::exists(from)) {
                    Require(!std::filesystem::exists(to), "Recovery backup already exists");
                    std::filesystem::rename(from, to);
                    backups.emplace_back(from, to);
                }
            }
            if (sqlite3_open_v2(stateFile.c_str(), &database, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr) != SQLITE_OK)
                throw Failure("BACKEND_UNAVAILABLE", "Recovery store could not be opened");
            ConfigureDatabase();
            Sql(database, "BEGIN IMMEDIATE;");
            try {
                Sql(database, "PRAGMA user_version=1;");
                Sql(database, "CREATE TABLE diagnostic_state(id INTEGER PRIMARY KEY CHECK(id=1), payload TEXT NOT NULL CHECK(length(payload)<=16384));");
                Store(proposed, true);
                if (failNextCommit) { failNextCommit = false; throw Failure("STORAGE_ERROR", "Injected recovery pre-commit failure"); }
                Check(deadline);
                Sql(database, "COMMIT;");
            } catch (...) { sqlite3_exec(database, "ROLLBACK;", nullptr, nullptr, nullptr); throw; }
            dataset = proposed; ready = true; reason.clear();
            recoveryBackup = stateFile.filename().string() + ".quarantine-" + suffix;
        } catch (...) {
            if (database) { sqlite3_close(database); database = nullptr; }
            // Preserve the corrupt original and failed replacement for diagnosis;
            // no failed recovery is converted into a healthy empty dataset.
            std::error_code ignored;
            for (const auto& extension : extensions) {
                const auto file = std::filesystem::path(stateFile.string() + extension);
                if (std::filesystem::exists(file, ignored))
                    std::filesystem::rename(file, file.string() + ".reset-failed-" + suffix, ignored);
            }
            for (auto item = backups.rbegin(); item != backups.rend(); ++item)
                std::filesystem::rename(item->second, item->first, ignored);
            ready = false;
            reason = "Explicit fixture recovery failed; original state retained for inspection";
            throw;
        }
    }
    std::uint64_t Revision() const { return ready ? dataset.at("revision").get<std::uint64_t>() : 0; }
    Json Lengths() const {
        Json result = Json::object();
        for (auto item : StaticLengths()) result[DidText(item.first)] = item.second;
        for (const auto& item : definitions) {
            std::size_t size = 0;
            for (auto range : item.second) size += range.size;
            result[DidText(item.first)] = size;
        }
        return result;
    }
    Json Reply(const std::string& id, const std::string& error = "OK", const std::string& detail = {}) const {
        return {{"api_major", 1}, {"request_id", id}, {"error", error}, {"detail", detail},
                {"source", "CURRENT_TCU"}, {"uds_hex", nullptr}, {"suppressed", false},
                {"fixture_revision", Revision()}, {"live_revision", liveRevision}, {"did_lengths", Lengths()}};
    }
    Json Wire(const std::string& id, const Bytes& pdu, bool functional, bool suppressPositive) const {
        auto result = Reply(id);
        const bool negative = pdu.size() == 3 && pdu[0] == 0x7f;
        const bool silence = (negative && functional && (pdu[2] == 0x11 || pdu[2] == 0x12 || pdu[2] == 0x31 || pdu[2] == 0x7e || pdu[2] == 0x7f)) || (!negative && suppressPositive);
        result["suppressed"] = silence;
        if (!silence) result["uds_hex"] = Hex(pdu);
        return result;
    }
    Bytes Source(unsigned did) const {
        if (did == 0xf190) return ParseHex("54435544454D4F30303030303030303031");
        if (did == 0xf189) return ParseHex("30302E30312E3030");
        if (!liveReady) throw Failure("BACKEND_UNAVAILABLE", "Simulated live DID provider is not ready");
        if (did == 0x100) return NumberBytes(voltage, 2);
        if (did == 0x101) return NumberBytes(counter, 4);
        throw Failure("INVALID_ARGUMENT", "Unknown static source");
    }
    Bytes ReadDid(const Bytes& request) const {
        if (request.size() < 3 || request.size() % 2 == 0 || request.size() > 9) return {0x7f, 0x22, 0x13};
        Bytes response{0x62};
        const auto staticLengths = StaticLengths();
        std::size_t required = 1;
        // Resolve definition/length errors before touching a volatile provider.
        for (std::size_t i = 1; i < request.size(); i += 2) {
            const auto did = Did(request, i);
            if (staticLengths.count(did)) required += 2 + staticLengths.at(did);
            else if (did >= 0xf300 && did <= 0xf303) {
                auto found = definitions.find(did);
                if (found == definitions.end()) return {0x7f, 0x22, 0x31};
                required += 2;
                for (auto range : found->second) required += range.size;
            }
        }
        if (required == 1) return {0x7f, 0x22, 0x31};
        if (required > 128) return {0x7f, 0x22, 0x14};
        for (std::size_t i = 1; i < request.size(); i += 2) {
            const auto did = Did(request, i);
            Bytes data;
            if (staticLengths.count(did)) data = Source(did);
            else if (did >= 0xf300 && did <= 0xf303) {
                auto found = definitions.find(did);
                if (found == definitions.end()) return {0x7f, 0x22, 0x31};
                for (auto range : found->second) {
                    auto source = Source(range.source);
                    data.insert(data.end(), source.begin() + range.position - 1, source.begin() + range.position - 1 + range.size);
                }
            } else continue;
            Append(response, NumberBytes(did, 2));
            Append(response, data);
        }
        if (response.size() == 1) return {0x7f, 0x22, 0x31};
        if (response.size() > 128) return {0x7f, 0x22, 0x14};
        return response;
    }
    Bytes Dynamic(const Bytes& request, unsigned subfunction, std::int64_t deadline) {
        if (subfunction != 1 && subfunction != 3) return {0x7f, 0x2c, 0x12};
        if (subfunction == 3) {
            if (request.size() != 2 && request.size() != 4) return {0x7f, 0x2c, 0x13};
            if (request.size() == 2) { Check(deadline); definitions.clear(); return {0x6c, 3}; }
            const auto target = Did(request, 2);
            if (target < 0xf200 || target > 0xf3ff) return {0x7f, 0x2c, 0x31};
            Check(deadline);
            definitions.erase(target);
            return {0x6c, 3, request[2], request[3]};
        }
        if (request.size() < 8 || (request.size() - 4) % 4 != 0) return {0x7f, 0x2c, 0x13};
        const auto target = Did(request, 2);
        if (target < 0xf300 || target > 0xf303) return {0x7f, 0x2c, 0x31};
        auto proposed = definitions.count(target) ? definitions.at(target) : std::vector<Range>{};
        const auto lengths = StaticLengths();
        for (std::size_t i = 4; i < request.size(); i += 4) {
            const auto source = Did(request, i);
            const unsigned position = request[i + 2], size = request[i + 3];
            auto known = lengths.find(source);
            if (known == lengths.end() || !position || !size || position - 1 + size > known->second ||
                ((source == 0x100 || source == 0x101) && (position != 1 || size != known->second)))
                return {0x7f, 0x2c, 0x31};
            proposed.push_back({source, position, size});
        }
        std::size_t size = 0;
        for (auto range : proposed) size += range.size;
        if (proposed.size() > 8 || size > 32) return {0x7f, 0x2c, 0x31};
        Check(deadline);
        definitions[target] = std::move(proposed);
        return {0x6c, 1, request[2], request[3]};
    }
    Bytes Dtc(const Bytes& request, unsigned subfunction) {
        if (subfunction < 1 || subfunction > 3) return {0x7f, 0x19, 0x12};
        if (request.size() != (subfunction == 3 ? 2U : 3U)) return {0x7f, 0x19, 0x13};
        Reload();
        const unsigned mask = subfunction == 3 ? 0 : request[2] & 9;
        Bytes response{0x59, static_cast<std::uint8_t>(subfunction)};
        if (subfunction == 1) {
            unsigned count = 0;
            for (const auto& dtc : dataset.at("dtcs")) if (dtc.at("status").get<unsigned>() & mask) ++count;
            Append(response, {9, 1, static_cast<std::uint8_t>(count >> 8), static_cast<std::uint8_t>(count)});
        } else if (subfunction == 2) {
            response.push_back(9);
            for (const auto& dtc : dataset.at("dtcs")) if (dtc.at("status").get<unsigned>() & mask) {
                Append(response, ParseHex(dtc.at("code")));
                response.push_back(dtc.at("status").get<unsigned>());
            }
        } else {
            for (const auto& dtc : dataset.at("dtcs")) for (const auto& capture : dtc.at("captures")) {
                Append(response, ParseHex(dtc.at("code")));
                response.push_back(capture.at("number").get<unsigned>());
            }
        }
        return response;
    }
    Json Execute(const Json& request, const std::string& id, std::int64_t deadline) {
        Require(request.at("target") == "CURRENT_TCU", "Diagnostic accepts CURRENT_TCU only");
        const auto addressing = request.at("addressing").get<std::string>();
        Require(addressing == "PHYSICAL" || addressing == "FUNCTIONAL", "Invalid addressing mode");
        const auto uds = ParseHex(request.at("uds_hex"));
        Require(!uds.empty(), "Empty UDS payload");
        Check(deadline);
        const bool functional = addressing == "FUNCTIONAL";
        const auto sid = uds[0];
        if (sid != 0x22 && sid != 0x19 && sid != 0x2c) return Wire(id, {0x7f, sid, 0x11}, functional, false);
        if (sid == 0x22) return Wire(id, ReadDid(uds), functional, false);
        if (uds.size() < 2) return Wire(id, {0x7f, sid, 0x13}, functional, false);
        const unsigned subfunction = uds[1] & 0x7f;
        const bool suppression = (uds[1] & 0x80) != 0;
        const auto response = sid == 0x19 ? Dtc(uds, subfunction) : Dynamic(uds, subfunction, deadline);
        return Wire(id, response, functional, suppression);
    }
    void ImmutableCaptures(const Json& proposed) const {
        for (const auto& oldDtc : dataset.at("dtcs")) for (const auto& oldCapture : oldDtc.at("captures")) {
            for (const auto& nextDtc : proposed.at("dtcs")) if (oldDtc.at("code") == nextDtc.at("code")) {
                for (const auto& nextCapture : nextDtc.at("captures")) if (oldCapture.at("number") == nextCapture.at("number"))
                    Require(oldCapture == nextCapture, "Existing capture is immutable; use new number or explicit ResetFixture");
            }
        }
    }
    void Commit(const Json& proposed, std::int64_t deadline) {
        Check(deadline);
        Sql(database, "BEGIN IMMEDIATE;");
        try {
            Store(proposed, false);
            if (failNextCommit) { failNextCommit = false; throw Failure("STORAGE_ERROR", "Injected pre-commit failure; prior dataset retained"); }
            Check(deadline);
            Sql(database, "COMMIT;");
        } catch (...) { sqlite3_exec(database, "ROLLBACK;", nullptr, nullptr, nullptr); throw; }
        // Do not replace the read view before SQLite acknowledges durable commit.
        dataset = proposed;
    }
    Json Admin(const Json& request, const std::string& operation, const std::string& id, std::int64_t deadline) {
        if (operation == "GetState" || operation == "GetCapabilities") {
            try { Reload(); } catch (const Failure&) {}
            auto result = Reply(id);
            result["ready"] = ready;
            result["reason"] = reason;
            result["recovery_backup"] = recoveryBackup.empty() ? Json(nullptr) : Json(recoveryBackup);
            result["profile_id"] = "LOCAL-DIAG-1";
            result["limits"] = {{"request_bytes", 64}, {"response_bytes", 128}, {"did_occurrences", 4}, {"dynamic_slots", 4}, {"dynamic_bytes", 32}, {"dynamic_ranges", 8}, {"captures_per_dtc", 4}, {"store_payload_bytes", maximumStoreBytes}, {"store_file_bytes", maximumDatabaseFileBytes}};
            result["revision"] = Revision();
            result["live"] = {{"revision", liveRevision}, {"supply_voltage_mv", voltage}, {"boot_counter", counter}, {"quality", liveReady ? "GOOD" : "NOT_READY"}};
            if (operation == "GetState") result["dataset"] = ready ? dataset : Json(nullptr);
            return result;
        }
        if (operation == "SetLiveFixture") {
            Require(Unsigned(request.at("expected_live_revision")) == liveRevision, "Live fixture revision conflict");
            const auto nextVoltage = static_cast<unsigned>(Unsigned(request.at("supply_voltage_mv"), 65535));
            const auto nextCounter = static_cast<std::uint32_t>(Unsigned(request.at("boot_counter"), 0xffffffffULL));
            const auto quality = request.value("quality", std::string("GOOD"));
            Require(quality == "GOOD" || quality == "NOT_READY", "Unsupported provider quality");
            Require(liveRevision < static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()), "Live revision exhausted");
            Check(deadline);
            voltage = nextVoltage; counter = nextCounter; liveReady = quality == "GOOD"; ++liveRevision;
            return Reply(id);
        }
        if (operation == "ConfigureFaults") {
            Require(request.at("fail_next_commit").is_boolean(), "Boolean failure switch required");
            Check(deadline); failNextCommit = request.at("fail_next_commit").get<bool>();
            return Reply(id);
        }
        if (operation != "ReplaceDtcDataset" && operation != "ResetFixture") throw Failure("UNSUPPORTED_OPERATION", "Unknown local control operation");
        try { Reload(); } catch (const Failure&) {
            if (operation != "ResetFixture") throw;
        }
        const auto expected = Unsigned(request.at("expected_revision"));
        if (expected != Revision()) throw Failure("REVISION_CONFLICT", "DTC dataset revision changed");
        Require(expected < static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()), "Revision exhausted");
        if (operation == "ResetFixture") Require(liveRevision < static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()), "Live revision exhausted");
        const auto proposed = ValidateDataset(request.at("dataset"), expected + 1);
        if (!ready) {
            Require(operation == "ResetFixture" && request.value("confirm_reinitialize", Json(false)) == true,
                    "Corrupt-store recovery requires explicit ResetFixture confirmation");
            Recover(proposed, deadline);
        } else {
            if (operation != "ResetFixture") ImmutableCaptures(proposed);
            Commit(proposed, deadline);
        }
        if (operation == "ResetFixture") {
            voltage = 12000; counter = 42; liveReady = true; ++liveRevision; definitions.clear();
        }
        return Reply(id);
    }
};

DiagnosticState::DiagnosticState(const std::string& state_directory) : impl_(std::make_unique<Impl>(state_directory)) {}
DiagnosticState::~DiagnosticState() = default;
void DiagnosticState::Stop() { impl_->stopped = true; }
DiagnosticState::Json DiagnosticState::Handle(const Json& request, const std::string& role) {
    std::string id;
    std::int64_t deadline = 0;
    // All mutable business state and corresponding read metadata share one lock.
    std::lock_guard<std::mutex> lock(impl_->mutex);
    try {
        Require(request.is_object(), "Object request required");
        id = Identifier(request.at("request_id"));
        Require(Unsigned(request.at("api_major"), 1) == 1, "API major1 required");
        const auto operation = Identifier(request.at("operation"));
        deadline = std::min<std::int64_t>(Deadline(request.at("call_deadline_mono_ns")), Now() + 100 * ms);
        impl_->Check(deadline);
        impl_->sqlDeadline = deadline;
        struct SqlBudget {
            Impl& impl;
            ~SqlBudget() { impl.sqlDeadline = 0; }
        } budget{*impl_};
        if (operation == "Execute") {
            if (role != "DIAG_BRIDGE") throw Failure("ACCESS_DENIED", "Only trusted RemoteDiag may execute local requests");
            auto result = impl_->Execute(request, id, deadline);
            impl_->Check(deadline);
            return result;
        }
        if (role != "TEST_ADMIN" && !(operation == "GetCapabilities" && role == "DIAG_BRIDGE"))
            throw Failure("ACCESS_DENIED", "Local fixture operation requires test administrator");
        auto result = impl_->Admin(request, operation, id, deadline);
        impl_->Check(deadline);
        return result;
    } catch (const Failure& failure) {
        if (deadline && Now() >= deadline) return impl_->Reply(id, "API_DEADLINE_EXCEEDED", "Local processing deadline exhausted; query state before retrying a mutation");
        return impl_->Reply(id, failure.code, failure.what());
    }
    catch (const std::exception&) { return impl_->Reply(id, "INVALID_ARGUMENT", "Missing or malformed local diagnostic request fields"); }
}
} // namespace tcu::diagnostic::service
