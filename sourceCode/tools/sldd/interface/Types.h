#pragma once
#include "services/Deadline.h"
#include <string>
#include <vector>
namespace tcu::sldd {
inline constexpr std::size_t maxOutput = 32768;
enum class Error : std::uint8_t {
    Ok,
    InvalidRequest,
    UnknownCommand,
    InvalidArguments,
    AccessDenied,
    ServiceUnavailable,
    DeadlineExceeded,
    ServiceError,
    OutputLimit,
    Busy,
    Stopping,
    InternalError
};
const char* ToString(Error);
struct Request {
    std::string request_id;
    timing::Deadline deadline = 0;
    std::string command;
    std::vector<std::string> arguments;
};
struct Result {
    std::string request_id;
    Error error = Error::Ok;
    std::string service_error;
    std::string output;
    bool output_truncated = false;
};
struct CommandInfo {
    std::string name, help;
};
struct CommandList {
    std::string request_id;
    Error error = Error::Ok;
    std::vector<CommandInfo> commands;
};
} // namespace tcu::sldd
