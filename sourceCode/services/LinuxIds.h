#pragma once
#include <cerrno>
#include <fstream>
#include <stdexcept>
#include <string>
#include <sys/random.h>

namespace tcu::ids {
// Power, Vehicle Data and Connectivity compare timestamps only within the same boot.
inline const std::string& HostBootId() {
    static const auto boot = [] {
        std::ifstream input("/proc/sys/kernel/random/boot_id");
        std::string value;
        if (!std::getline(input, value) || value.size() != 36)
            throw std::runtime_error("Linux boot ID unavailable");
        for (std::size_t i = 0; i < value.size(); ++i) {
            const bool sep = i == 8 || i == 13 || i == 18 || i == 23;
            const char c = value[i];
            if (sep ? c != '-' : !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
                throw std::runtime_error("Invalid Linux boot ID");
        }
        return value;
    }();
    return boot;
}

// A fresh operation or service generation ID, independent of the Binder endpoint.
inline std::string Uuid() {
    unsigned char bytes[16];
    ssize_t n;
    do {
        n = ::getrandom(bytes, sizeof(bytes), 0);
    } while (n < 0 && errno == EINTR);
    if (n != sizeof(bytes))
        throw std::runtime_error("system random source unavailable");
    bytes[6] = (bytes[6] & 15) | 0x40;
    bytes[8] = (bytes[8] & 63) | 0x80;
    constexpr char digits[] = "0123456789abcdef";
    std::string id;
    id.reserve(36);
    for (auto b : bytes) {
        if (id.size() == 8 || id.size() == 13 || id.size() == 18 || id.size() == 23)
            id.push_back('-');
        id.push_back(digits[b >> 4]);
        id.push_back(digits[b & 15]);
    }
    return id;
}
} // namespace tcu::ids
