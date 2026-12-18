#pragma once

#include "ProtocolMessage.h"
#include <chrono>
#include <cstdint>
#include <string>

namespace tcu::support {
using Deadline = std::int64_t;
Deadline NowNs();
std::chrono::milliseconds Remaining(Deadline deadline);
std::string Uuid();
std::string UpperHex(const ipc::Bytes& bytes);
ipc::Bytes ParseHex(const std::string& text);
std::string Digest(const ipc::Bytes& bytes);
} // namespace tcu::support
