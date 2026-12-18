#include "Utilities.h"
#include "Error.h"
#include <algorithm>
#include <cerrno>
#include <limits>
#include <openssl/sha.h>
#include <stdexcept>
#include <sys/random.h>

namespace tcu::support {
Deadline NowNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}
std::chrono::milliseconds Remaining(Deadline deadline) {
    const auto remaining = deadline - NowNs();
    if (remaining <= 0)
        throw ipc::rpc::Error(ipc::rpc::ErrorCode::Timeout, "absolute call deadline exhausted");
    return std::chrono::milliseconds(std::max<std::int64_t>(1, remaining / 1000000));
}
std::string UpperHex(const ipc::Bytes& bytes) {
    constexpr char digits[] = "0123456789ABCDEF";
    std::string value;
    value.reserve(bytes.size() * 2);
    for (auto byte : bytes) {
        value.push_back(digits[byte >> 4]);
        value.push_back(digits[byte & 15]);
    }
    return value;
}
ipc::Bytes ParseHex(const std::string& text) {
    if (text.size() % 2 || text.size() > 131072)
        throw std::invalid_argument("invalid hexadecimal length");
    auto nibble = [](char c) -> unsigned {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        throw std::invalid_argument("uppercase hexadecimal required");
    };
    ipc::Bytes bytes;
    bytes.reserve(text.size() / 2);
    for (std::size_t i = 0; i < text.size(); i += 2)
        bytes.push_back((nibble(text[i]) << 4) | nibble(text[i + 1]));
    return bytes;
}
std::string Uuid() {
    ipc::Bytes bytes(16);
    std::size_t done = 0;
    while (done < bytes.size()) {
        const auto count = ::getrandom(bytes.data() + done, bytes.size() - done, 0);
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0)
            throw std::runtime_error("system random source unavailable");
        done += static_cast<std::size_t>(count);
    }
    bytes[6] = (bytes[6] & 15) | 0x40;
    bytes[8] = (bytes[8] & 63) | 0x80;
    auto value = UpperHex(bytes);
    std::transform(value.begin(), value.end(), value.begin(), [](char c) {
        return c >= 'A' && c <= 'F' ? static_cast<char>(c - 'A' + 'a') : c;
    });
    return value.substr(0, 8) + "-" + value.substr(8, 4) + "-" + value.substr(12, 4) + "-" +
        value.substr(16, 4) + "-" + value.substr(20);
}
std::string Digest(const ipc::Bytes& bytes) {
    unsigned char result[SHA256_DIGEST_LENGTH];
    SHA256(bytes.data(), bytes.size(), result);
    return UpperHex(ipc::Bytes(result, result + SHA256_DIGEST_LENGTH));
}
} // namespace tcu::support
