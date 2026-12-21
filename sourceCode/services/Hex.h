#pragma once
#include "Bytes.h"
#include <stdexcept>
#include <string>

namespace tcu::hex {
inline std::string UpperHex(const ipc::Bytes& bytes) {
    constexpr char digits[] = "0123456789ABCDEF";
    std::string value;
    value.reserve(bytes.size() * 2);
    for (auto byte : bytes) {
        value.push_back(digits[byte >> 4]);
        value.push_back(digits[byte & 15]);
    }
    return value;
}
inline ipc::Bytes ParseHex(const std::string& text) {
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
} // namespace tcu::hex
