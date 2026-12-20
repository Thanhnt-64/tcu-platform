#include "CommandRegistry.h"
#include "Error.h"
#include "services/Deadline.h"
#include <algorithm>
#include <stdexcept>
namespace tcu::sldd {
namespace {
bool Identity(const std::string& text) {
    return !text.empty() && text.size() <= 64 &&
        std::all_of(text.begin(), text.end(), [](unsigned char c) { return c >= 33 && c <= 126; });
}
} // namespace
Error Validate(const Request& request) {
    const auto now = timing::NowNs();
    if (!Identity(request.request_id) || request.arguments.size() > 8 || request.deadline <= now ||
        request.deadline - now > 15000000000LL)
        return Error::InvalidRequest;
    std::size_t total = 0;
    for (const auto& arg : request.arguments) {
        if (arg.size() > 8190 || arg.find('\0') != std::string::npos)
            return Error::InvalidRequest;
        total += arg.size();
    }
    if (total > 12000 || (!request.command.empty() && !Identity(request.command)))
        return Error::InvalidRequest;
    return Error::Ok;
}
Result Failure(const Request& r, Error error, const std::string& message) {
    return {r.request_id, error, {}, message.substr(0, 256), false};
}
void CommandRegistry::Add(CommandInfo info, Handler handler) {
    if (frozen_ || entries_.size() >= 16 || !Identity(info.name) || info.help.size() > 256 ||
        !handler)
        throw std::invalid_argument("Invalid/late SLDD command registration");
    const auto key = info.name;
    if (!entries_.emplace(key, CommandEntry{std::move(info), std::move(handler)}).second)
        throw std::invalid_argument("Duplicate SLDD command");
}
void CommandRegistry::Freeze() {
    frozen_ = true;
}
const CommandEntry* CommandRegistry::Find(const std::string& name) const {
    if (!frozen_)
        throw std::logic_error("SLDD registry is not frozen");
    const auto found = entries_.find(name);
    return found == entries_.end() ? nullptr : &found->second;
}
std::vector<CommandInfo> CommandRegistry::List() const {
    if (!frozen_)
        throw std::logic_error("SLDD registry is not frozen");
    std::vector<CommandInfo> result;
    for (const auto& entry : entries_)
        result.push_back(entry.second.info);
    return result;
}
Result CommandDispatcher::Execute(const Request& r) const {
    if (const auto error = Validate(r); error != Error::Ok)
        return Failure(r, error, "Request/deadline outside SLDD bounds");
    const auto* entry = registry_.Find(r.command);
    if (!entry)
        return Failure(r, Error::UnknownCommand, "Unknown SLDD command; use list");
    try {
        return entry->handler(r);
    } catch (const ipc::rpc::Error& e) {
        return Failure(r,
                       e.code() == ipc::rpc::ErrorCode::Timeout ? Error::DeadlineExceeded
                                                                : Error::ServiceUnavailable,
                       "Downstream RPC failed; request is not automatically retried");
    } catch (const std::invalid_argument& e) {
        return Failure(r, Error::InvalidArguments, e.what());
    } catch (const std::exception&) {
        return Failure(r, Error::InternalError, "SLDD command failed; no automatic retry");
    }
}
void Output::Add(const std::string& value) {
    const auto count = std::min(value.size(), maxOutput - text_.size());
    text_.append(value, 0, count);
    truncated_ = truncated_ || count != value.size();
}
Result Output::Finish(const Request& r, const std::string& serviceError) {
    return {r.request_id,
            truncated_                 ? Error::OutputLimit
                : serviceError == "OK" ? Error::Ok
                                       : Error::ServiceError,
            serviceError,
            std::move(text_),
            truncated_};
}
timing::Deadline DownstreamDeadline(const Request& r, bool power) {
    const auto now = timing::NowNs();
    const auto end = r.deadline - 50000000LL;
    if (end <= now)
        throw ipc::rpc::Error(ipc::rpc::ErrorCode::Timeout, "No downstream budget");
    return power ? std::min<timing::Deadline>(end, now + 1000000000LL) : end;
}
unsigned short Port(const std::string& text) {
    if (text.empty() ||
        !std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; }))
        throw std::invalid_argument("Invalid Driver port");
    const auto number = std::stoul(text);
    if (!number || number > 65535)
        throw std::invalid_argument("Invalid Driver port");
    return static_cast<unsigned short>(number);
}
} // namespace tcu::sldd
