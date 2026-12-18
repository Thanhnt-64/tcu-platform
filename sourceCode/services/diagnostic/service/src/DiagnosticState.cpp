#include "DiagnosticState.h"
#include "support/BinaryCodec.h"
#include "support/Utilities.h"
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <fcntl.h>
#include <filesystem>
#include <limits>
#include <map>
#include <mutex>
#include <stdexcept>
#include <sys/stat.h>
#include <type_traits>
#include <unistd.h>

namespace tcu::diagnostic::service {
namespace {
using Bytes = ipc::Bytes;
constexpr std::size_t maximumStoreBytes = 16384;
constexpr std::size_t maximumRecoveryFiles = 16;
constexpr std::uint32_t codes[] = {0x012345, 0x0abcde, 0x112233};
constexpr auto maximumRevision =
    static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
struct Failure : std::runtime_error {
    Error code;
    Failure(Error code, const char* detail) : std::runtime_error(detail), code(code) {
    }
};
void Require(bool valid, const char* detail) {
    if (!valid)
        throw Failure(Error::InvalidArgument, detail);
}
struct File {
    int fd = -1;
    explicit File(int fd) : fd(fd) {
    }
    ~File() {
        if (fd >= 0)
            ::close(fd);
    }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
};
Bytes NumberBytes(std::uint64_t value, unsigned size) {
    Bytes bytes(size);
    while (size) {
        bytes[--size] = value & 255;
        value >>= 8;
    }
    return bytes;
}
void Append(Bytes& target, const Bytes& source) {
    target.insert(target.end(), source.begin(), source.end());
}
std::uint16_t Did(const Bytes& bytes, std::size_t offset) {
    return (static_cast<unsigned>(bytes.at(offset)) << 8) | bytes.at(offset + 1);
}
const std::map<std::uint16_t, std::uint16_t>& StaticLengths() {
    static const std::map<std::uint16_t, std::uint16_t> lengths{
        {0xf190, 17}, {0xf189, 8}, {0x100, 2}, {0x101, 4}};
    return lengths;
}
bool SameCapture(const Capture& a, const Capture& b) {
    return a.number == b.number && a.catalog_version == b.catalog_version &&
        a.fixture_revision == b.fixture_revision && a.supply_voltage == b.supply_voltage &&
        a.boot_counter == b.boot_counter;
}
Dataset InitialDataset() {
    Capture capture;
    capture.number = 1;
    capture.supply_voltage = {0x2e, 0xe0};
    capture.boot_counter = {0, 0, 0, 42};
    Dataset data;
    data.revision = 1;
    data.dtcs.push_back({codes[0], 9, {capture}});
    capture.number = 2;
    data.dtcs.push_back({codes[1], 8, {capture}});
    data.dtcs.push_back({codes[2], 1, {}});
    return data;
}
Dataset ValidateDataset(Dataset data, std::uint64_t revision, bool stored = false) {
    Require(data.schema_version == 1 && data.catalog_version == 1,
            "Unsupported dataset schema/catalog version");
    Require(revision && revision <= maximumRevision &&
                (data.revision == revision || (!stored && !data.revision)),
            "Invalid dataset revision");
    Require(data.dtcs.size() == 3, "All three configured DTCs required");
    std::sort(data.dtcs.begin(), data.dtcs.end(), [](const auto& a, const auto& b) {
        return a.code < b.code;
    });
    for (std::size_t i = 0; i < 3; ++i) {
        auto& dtc = data.dtcs[i];
        Require(dtc.code == codes[i] && !(dtc.status & ~9U),
                "Unknown/duplicate DTC or unsupported status bit");
        Require(dtc.captures.size() <= 4, "At most four captures per DTC");
        std::sort(dtc.captures.begin(), dtc.captures.end(), [](const auto& a, const auto& b) {
            return a.number < b.number;
        });
        unsigned last = 0;
        for (const auto& capture : dtc.captures) {
            Require(capture.number > last && capture.number <= 254,
                    "Snapshot number must be unique within01..FE");
            Require(capture.catalog_version == 1 && capture.fixture_revision &&
                        capture.fixture_revision <= maximumRevision,
                    "Invalid capture metadata");
            last = capture.number;
        }
    }
    data.revision = revision;
    return data;
}
Bytes Snapshot(const Dataset& data) {
    const auto payload = codec::EncodeDataset(data);
    support::Writer out;
    out.U32(0x54434431);
    out.Blob(payload, maximumStoreBytes - 128);
    out.Text(support::Digest(payload), 64);
    Require(out.bytes.size() <= maximumStoreBytes, "Snapshot exceeds bound");
    return out.bytes;
}
Dataset ParseSnapshot(const Bytes& bytes) {
    support::Reader in(bytes);
    Require(in.U32() == 0x54434431, "Invalid snapshot magic");
    const auto payload = in.Blob(maximumStoreBytes - 128);
    Require(in.Text(64) == support::Digest(payload), "Invalid snapshot checksum");
    in.Finish();
    auto data = codec::DecodeDataset(payload);
    return ValidateDataset(data, data.revision, true);
}
} // namespace

struct DiagnosticState::Impl {
    struct Range {
        std::uint16_t source;
        unsigned position, size;
    };
    std::mutex mutex;
    std::atomic<bool> stopped{false};
    int directory = -1;
    Dataset dataset;
    bool ready = false, failNextCommit = false, uncertain = false;
    std::string reason = "Diagnostic store not initialized", recoveryBackup;
    LiveFixture live;
    std::map<std::uint16_t, std::vector<Range>> definitions;

    explicit Impl(const std::string& path) {
        try {
            Require(!path.empty(), "Explicit TCU_DIAG_STATE_DIR required");
            if (!std::filesystem::exists(path)) {
                const auto root = std::filesystem::absolute(path);
                std::filesystem::create_directories(root);
                // Persist every newly created ancestor entry before acknowledging
                // a snapshot in a directory whose parent entry could be lost.
                for (auto parent = root.parent_path(); !parent.empty();) {
                    File ancestor(::open(parent.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
                    if (ancestor.fd < 0 || ::fsync(ancestor.fd))
                        throw Failure(Error::BackendUnavailable,
                                      "State directory creation not durable");
                    const auto next = parent.parent_path();
                    if (next == parent)
                        break;
                    parent = next;
                }
            }
            directory = ::open(path.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
            if (directory < 0)
                throw Failure(Error::BackendUnavailable, "State directory unavailable");
            struct stat status {};
            if (::fstatat(directory, "diagnostic.bin", &status, AT_SYMLINK_NOFOLLOW) == 0)
                Reload();
            else {
                if (errno != ENOENT)
                    throw Failure(Error::BackendUnavailable, "State file unavailable");
                Require(std::filesystem::is_empty(path),
                        "First initialization requires empty isolated directory");
                Commit(InitialDataset(), support::NowNs() + 1000000000, false);
            }
            // A crash before rename may leave this one bounded staging file.
            // A valid committed file is authoritative; no implicit recovery seed.
            if (ready)
                ::unlinkat(directory, ".diagnostic.pending", 0);
        } catch (const std::exception&) {
            ready = false;
            reason = "Diagnostic store unavailable or invalid; no implicit reseed";
        }
    }
    ~Impl() {
        if (directory >= 0)
            ::close(directory);
    }
    void Check(support::Deadline deadline) const {
        if (stopped)
            throw Failure(Error::Unavailable, "Diagnostic stopping");
        if (support::NowNs() >= deadline)
            throw Failure(Error::ApiDeadlineExceeded, "Local call deadline exhausted");
    }
    support::Deadline Admit(const RequestContext& request,
                            const std::string& role,
                            bool execute = false,
                            bool capabilities = false) const {
        Require(request.api_major == 1 && !request.request_id.empty() &&
                    request.request_id.size() <= 64 &&
                    std::all_of(request.request_id.begin(),
                                request.request_id.end(),
                                [](unsigned char c) { return c >= 0x21 && c <= 0x7e; }),
                "Invalid API version/request identifier");
        const auto deadline = std::min(request.call_deadline_mono_ns, support::NowNs() + 100000000);
        Check(deadline);
        if (execute ? (role != "DIAG_BRIDGE")
                    : (role != "TEST_ADMIN" && !(capabilities && role == "DIAG_BRIDGE")))
            throw Failure(Error::AccessDenied, "Caller lacks local diagnostic permission");
        return deadline;
    }
    std::uint64_t Revision() const {
        return ready ? dataset.revision : 0;
    }
    Result Reply(const RequestContext& request,
                 Error error = Error::Ok,
                 const std::string& detail = {}) const {
        Result result;
        result.request_id = request.request_id;
        result.error = error;
        result.detail = detail;
        result.fixture_revision = Revision();
        result.live_revision = live.revision;
        for (const auto& length : StaticLengths())
            result.did_lengths.push_back({length.first, length.second});
        for (const auto& definition : definitions) {
            std::uint16_t size = 0;
            for (auto range : definition.second)
                size += range.size;
            result.did_lengths.push_back({definition.first, size});
        }
        return result;
    }
    template <class Response, class Action>
    Response Handle(const RequestContext& request,
                    const std::string& role,
                    bool execute,
                    bool capabilities,
                    Action action) {
        std::lock_guard<std::mutex> lock(mutex);
        Response result;
        try {
            const auto deadline = Admit(request, role, execute, capabilities);
            action(result, deadline);
            static_cast<Result&>(result) = Reply(request);
        } catch (const Failure& failure) {
            if constexpr (std::is_same_v<Response, ExecutionResult>) {
                result.uds_response.clear();
                result.suppressed = false;
            }
            static_cast<Result&>(result) = Reply(request, failure.code, failure.what());
        } catch (const std::exception&) {
            if constexpr (std::is_same_v<Response, ExecutionResult>) {
                result.uds_response.clear();
                result.suppressed = false;
            }
            static_cast<Result&>(result) =
                Reply(request, Error::BackendUnavailable, "Diagnostic operation unavailable");
        }
        return result;
    }
    void Reload() {
        try {
            if (directory < 0 || uncertain)
                throw Failure(Error::BackendUnavailable,
                              "Diagnostic store requires explicit recovery");
            File input(::openat(
                directory, "diagnostic.bin", O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
            struct stat status {};
            if (input.fd < 0 || ::fstat(input.fd, &status) || !S_ISREG(status.st_mode) ||
                status.st_size <= 0 || status.st_size > static_cast<off_t>(maximumStoreBytes))
                throw Failure(Error::BackendUnavailable, "Invalid bounded diagnostic state file");
            Bytes bytes(static_cast<std::size_t>(status.st_size));
            std::size_t offset = 0;
            while (offset < bytes.size()) {
                const auto count = ::read(input.fd, bytes.data() + offset, bytes.size() - offset);
                if (count < 0 && errno == EINTR)
                    continue;
                if (count <= 0)
                    throw Failure(Error::BackendUnavailable, "Diagnostic state read failed");
                offset += static_cast<std::size_t>(count);
            }
            std::uint8_t extra;
            if (::read(input.fd, &extra, 1) != 0)
                throw Failure(Error::BackendUnavailable, "Diagnostic state changed during read");
            dataset = ParseSnapshot(bytes);
            ready = true;
            reason.clear();
        } catch (...) {
            ready = false;
            reason = uncertain ? "Commit outcome uncertain; explicit ResetFixture required"
                               : "Diagnostic store unavailable or invalid; no implicit reseed";
            throw Failure(Error::BackendUnavailable, "Diagnostic DTC data is not ready");
        }
    }
    void Commit(const Dataset& proposed, support::Deadline deadline, bool recovery) {
        Check(deadline);
        if (directory < 0)
            throw Failure(Error::BackendUnavailable, "Configured directory unavailable");
        if (failNextCommit) {
            failNextCommit = false;
            throw Failure(Error::StorageError,
                          "Injected pre-commit failure; prior bytes/revision retained");
        }
        const auto bytes = Snapshot(proposed);
        // Fixed staging name bounds crash artifacts. Never follow an injected link.
        if (::unlinkat(directory, ".diagnostic.pending", 0) && errno != ENOENT)
            throw Failure(Error::StorageError, "Staging cleanup failed");
        File output(::openat(directory,
                             ".diagnostic.pending",
                             O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW,
                             0600));
        if (output.fd < 0)
            throw Failure(Error::StorageError, "Staging create failed");
        bool renamed = false;
        try {
            std::size_t offset = 0;
            while (offset < bytes.size()) {
                Check(deadline);
                const auto count = ::write(output.fd, bytes.data() + offset, bytes.size() - offset);
                if (count < 0 && errno == EINTR)
                    continue;
                if (count <= 0)
                    throw Failure(Error::StorageError, "Snapshot write failed");
                offset += static_cast<std::size_t>(count);
            }
            if (::fsync(output.fd))
                throw Failure(Error::StorageError, "Snapshot sync failed before commit");
            Check(deadline);
            if (recovery)
                PreserveOriginal();
            if (::renameat(directory, ".diagnostic.pending", directory, "diagnostic.bin"))
                throw Failure(Error::StorageError, "Atomic snapshot rename failed");
            renamed = true;
            if (::fsync(directory)) {
                ready = false;
                uncertain = true;
                reason = "Commit outcome uncertain; explicit ResetFixture required";
                throw Failure(
                    Error::OutcomeUncertain,
                    "Rename completed but directory sync failed; query/recover before retry");
            }
            dataset = proposed;
            ready = true;
            uncertain = false;
            reason.clear();
        } catch (...) {
            if (!renamed)
                ::unlinkat(directory, ".diagnostic.pending", 0);
            throw;
        }
    }
    void PreserveOriginal() {
        std::size_t artifacts = 0;
        // fd-relative directory avoids trusting a renamed configured path.
        const auto root = std::filesystem::path("/proc/self/fd") / std::to_string(directory);
        for (const auto& entry : std::filesystem::directory_iterator(root)) {
            const auto name = entry.path().filename().string();
            if (name.find("diagnostic.bin.quarantine-") == 0) {
                ++artifacts;
                struct stat status {};
                if (::fstatat(directory, name.c_str(), &status, AT_SYMLINK_NOFOLLOW) ||
                    !S_ISREG(status.st_mode) ||
                    status.st_size > static_cast<off_t>(maximumStoreBytes))
                    throw Failure(Error::ResourceExhausted,
                                  "Recovery evidence exceeds bounded artifact profile");
            }
        }
        if (artifacts >= maximumRecoveryFiles)
            throw Failure(Error::ResourceExhausted,
                          "Recovery artifacts require explicit sandbox cleanup");
        struct stat status {};
        if (::fstatat(directory, "diagnostic.bin", &status, AT_SYMLINK_NOFOLLOW)) {
            if (errno == ENOENT)
                return;
            throw Failure(Error::StorageError, "Original snapshot unavailable");
        }
        if (!S_ISREG(status.st_mode) || status.st_size > static_cast<off_t>(maximumStoreBytes))
            throw Failure(Error::ResourceExhausted,
                          "Original evidence exceeds bounded recovery profile");
        const auto name = "diagnostic.bin.quarantine-" + std::to_string(support::NowNs());
        if (::linkat(directory, "diagnostic.bin", directory, name.c_str(), 0))
            throw Failure(Error::StorageError, "Could not preserve original snapshot");
        recoveryBackup = name;
    }
    Bytes Source(std::uint16_t did) const {
        if (did == 0xf190)
            return support::ParseHex("54435544454D4F30303030303030303031");
        if (did == 0xf189)
            return support::ParseHex("30302E30312E3030");
        if (live.quality != Quality::Good)
            throw Failure(Error::BackendUnavailable, "Live DID provider not ready");
        if (did == 0x100)
            return NumberBytes(live.supply_voltage_mv, 2);
        if (did == 0x101)
            return NumberBytes(live.boot_counter, 4);
        throw Failure(Error::InvalidArgument, "Unknown source DID");
    }
    Bytes ReadDid(const Bytes& request) const {
        if (request.size() < 3 || request.size() % 2 == 0 || request.size() > 9)
            return {0x7f, 0x22, 0x13};
        std::size_t required = 1;
        for (std::size_t i = 1; i < request.size(); i += 2) {
            const auto did = Did(request, i);
            if (StaticLengths().count(did))
                required += 2 + StaticLengths().at(did);
            else if (did >= 0xf300 && did <= 0xf303) {
                auto found = definitions.find(did);
                if (found == definitions.end())
                    return {0x7f, 0x22, 0x31};
                required += 2;
                for (auto range : found->second)
                    required += range.size;
            }
        }
        if (required == 1)
            return {0x7f, 0x22, 0x31};
        if (required > 128)
            return {0x7f, 0x22, 0x14};
        Bytes response{0x62};
        for (std::size_t i = 1; i < request.size(); i += 2) {
            const auto did = Did(request, i);
            Bytes data;
            if (StaticLengths().count(did))
                data = Source(did);
            else if (did >= 0xf300 && did <= 0xf303) {
                for (auto range : definitions.at(did)) {
                    const auto source = Source(range.source);
                    data.insert(data.end(),
                                source.begin() + range.position - 1,
                                source.begin() + range.position - 1 + range.size);
                }
            } else
                continue;
            Append(response, NumberBytes(did, 2));
            Append(response, data);
        }
        return response;
    }
    Bytes Dynamic(const Bytes& request, unsigned subfunction, support::Deadline deadline) {
        if (subfunction != 1 && subfunction != 3)
            return {0x7f, 0x2c, 0x12};
        if (subfunction == 3) {
            if (request.size() != 2 && request.size() != 4)
                return {0x7f, 0x2c, 0x13};
            if (request.size() == 2) {
                Check(deadline);
                definitions.clear();
                return {0x6c, 3};
            }
            const auto target = Did(request, 2);
            if (target < 0xf200 || target > 0xf3ff)
                return {0x7f, 0x2c, 0x31};
            Check(deadline);
            definitions.erase(target);
            return {0x6c, 3, request[2], request[3]};
        }
        if (request.size() < 8 || (request.size() - 4) % 4)
            return {0x7f, 0x2c, 0x13};
        const auto target = Did(request, 2);
        if (target < 0xf300 || target > 0xf303)
            return {0x7f, 0x2c, 0x31};
        auto proposed = definitions.count(target) ? definitions.at(target) : std::vector<Range>{};
        for (std::size_t i = 4; i < request.size(); i += 4) {
            const auto source = Did(request, i);
            const unsigned position = request[i + 2], size = request[i + 3];
            auto known = StaticLengths().find(source);
            if (known == StaticLengths().end() || !position || !size ||
                position - 1 + size > known->second ||
                ((source == 0x100 || source == 0x101) && (position != 1 || size != known->second)))
                return {0x7f, 0x2c, 0x31};
            proposed.push_back({source, position, size});
        }
        std::size_t size = 0;
        for (auto range : proposed)
            size += range.size;
        if (proposed.size() > 8 || size > 32)
            return {0x7f, 0x2c, 0x31};
        Check(deadline);
        definitions[target] = std::move(proposed);
        return {0x6c, 1, request[2], request[3]};
    }
    Bytes DtcRequest(const Bytes& request, unsigned subfunction) {
        if (subfunction < 1 || subfunction > 3)
            return {0x7f, 0x19, 0x12};
        if (request.size() != (subfunction == 3 ? 2U : 3U))
            return {0x7f, 0x19, 0x13};
        Reload();
        const unsigned mask = subfunction == 3 ? 0 : request[2] & 9;
        Bytes response{0x59, static_cast<std::uint8_t>(subfunction)};
        if (subfunction == 1) {
            unsigned count = 0;
            for (const auto& dtc : dataset.dtcs)
                if (dtc.status & mask)
                    ++count;
            Append(response,
                   {9, 1, static_cast<std::uint8_t>(count >> 8), static_cast<std::uint8_t>(count)});
        } else if (subfunction == 2) {
            response.push_back(9);
            for (const auto& dtc : dataset.dtcs)
                if (dtc.status & mask) {
                    Append(response, NumberBytes(dtc.code, 3));
                    response.push_back(dtc.status);
                }
        } else {
            for (const auto& dtc : dataset.dtcs)
                for (const auto& capture : dtc.captures) {
                    Append(response, NumberBytes(dtc.code, 3));
                    response.push_back(capture.number);
                }
        }
        return response;
    }
    void Wire(ExecutionResult& result, const Bytes& pdu, bool functional, bool sprmib) const {
        const bool negative = pdu.size() == 3 && pdu[0] == 0x7f;
        result.suppressed = (negative && functional &&
                             (pdu[2] == 0x11 || pdu[2] == 0x12 || pdu[2] == 0x31 ||
                              pdu[2] == 0x7e || pdu[2] == 0x7f)) ||
            (!negative && sprmib);
        if (!result.suppressed)
            result.uds_response = pdu;
    }
    void Capabilities(CapabilitiesResult& result) {
        try {
            Reload();
        } catch (const Failure&) {
        }
        result.ready = ready;
        result.reason = reason;
        result.recovery_backup = recoveryBackup;
        result.live = live;
    }
    void Replace(const ReplaceDtcDatasetRequest& request,
                 support::Deadline deadline,
                 bool reset,
                 bool confirm) {
        try {
            Reload();
        } catch (const Failure&) {
            if (!reset)
                throw;
        }
        if (request.expected_revision != Revision())
            throw Failure(Error::RevisionConflict, "DTC dataset revision changed");
        Require(request.expected_revision < maximumRevision, "Revision exhausted");
        if (reset)
            Require(live.revision < maximumRevision, "Live revision exhausted");
        const auto proposed = ValidateDataset(request.dataset, request.expected_revision + 1);
        if (!ready)
            Require(reset && confirm, "Corrupt store requires explicit ResetFixture confirmation");
        if (!reset) {
            for (std::size_t i = 0; i < dataset.dtcs.size(); ++i) {
                for (const auto& previous : dataset.dtcs[i].captures)
                    for (const auto& next : proposed.dtcs[i].captures) {
                        if (previous.number == next.number)
                            Require(SameCapture(previous, next),
                                    "Existing capture immutable; use new number or ResetFixture");
                    }
            }
        }
        Commit(proposed, deadline, !ready);
        if (reset) {
            const auto revision = live.revision + 1;
            live = LiveFixture{};
            live.revision = revision;
            definitions.clear();
        }
    }
};

DiagnosticState::DiagnosticState(const std::string& directory)
    : impl_(std::make_unique<Impl>(directory)) {
}
DiagnosticState::~DiagnosticState() = default;
void DiagnosticState::Stop() {
    impl_->stopped = true;
}
ExecutionResult DiagnosticState::Execute(const ExecutionRequest& request, const std::string& role) {
    return impl_->Handle<ExecutionResult>(
        request, role, true, false, [&](auto& result, auto deadline) {
            Require(request.target == "CURRENT_TCU", "Only CURRENT_TCU accepted");
            Require(request.addressing == Addressing::Physical ||
                        request.addressing == Addressing::Functional,
                    "Invalid addressing");
            const auto& uds = request.uds_request;
            Require(!uds.empty() && uds.size() <= 64, "Request PDU outside1..64 byte bound");
            const bool functional = request.addressing == Addressing::Functional;
            const auto sid = uds[0];
            if (sid != 0x22 && sid != 0x19 && sid != 0x2c)
                impl_->Wire(result, {0x7f, sid, 0x11}, functional, false);
            else if (sid == 0x22)
                impl_->Wire(result, impl_->ReadDid(uds), functional, false);
            else if (uds.size() < 2)
                impl_->Wire(result, {0x7f, sid, 0x13}, functional, false);
            else {
                const auto subfunction = uds[1] & 0x7f;
                const auto pdu = sid == 0x19 ? impl_->DtcRequest(uds, subfunction)
                                             : impl_->Dynamic(uds, subfunction, deadline);
                impl_->Wire(result, pdu, functional, (uds[1] & 0x80) != 0);
            }
            impl_->Check(deadline);
        });
}
CapabilitiesResult DiagnosticState::GetCapabilities(const RequestContext& request,
                                                    const std::string& role) {
    return impl_->Handle<CapabilitiesResult>(
        request, role, false, true, [&](auto& result, auto deadline) {
            impl_->Capabilities(result);
            impl_->Check(deadline);
        });
}
StateResult DiagnosticState::GetState(const RequestContext& request, const std::string& role) {
    return impl_->Handle<StateResult>(
        request, role, false, false, [&](auto& result, auto deadline) {
            impl_->Capabilities(result);
            if (impl_->ready)
                result.dataset = impl_->dataset;
            impl_->Check(deadline);
        });
}
Result DiagnosticState::SetLiveFixture(const SetLiveFixtureRequest& request,
                                       const std::string& role) {
    return impl_->Handle<Result>(request, role, false, false, [&](auto&, auto deadline) {
        if (request.expected_live_revision != impl_->live.revision)
            throw Failure(Error::RevisionConflict, "Live fixture revision changed");
        Require(request.quality == Quality::Good || request.quality == Quality::NotReady,
                "Invalid provider quality");
        Require(impl_->live.revision < maximumRevision, "Live revision exhausted");
        impl_->Check(deadline);
        impl_->live.supply_voltage_mv = request.supply_voltage_mv;
        impl_->live.boot_counter = request.boot_counter;
        impl_->live.quality = request.quality;
        ++impl_->live.revision;
    });
}
Result DiagnosticState::ReplaceDtcDataset(const ReplaceDtcDatasetRequest& request,
                                          const std::string& role) {
    return impl_->Handle<Result>(request, role, false, false, [&](auto&, auto deadline) {
        impl_->Replace(request, deadline, false, false);
    });
}
Result DiagnosticState::ResetFixture(const ResetFixtureRequest& request, const std::string& role) {
    return impl_->Handle<Result>(request, role, false, false, [&](auto&, auto deadline) {
        impl_->Replace(request, deadline, true, request.confirm_reinitialize);
    });
}
Result DiagnosticState::ConfigureFaults(const ConfigureFaultsRequest& request,
                                        const std::string& role) {
    return impl_->Handle<Result>(request, role, false, false, [&](auto&, auto deadline) {
        impl_->Check(deadline);
        impl_->failNextCommit = request.fail_next_commit;
    });
}
} // namespace tcu::diagnostic::service
