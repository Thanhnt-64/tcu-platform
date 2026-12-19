#include "BinaryCodec.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace tcu::support {
void Writer::U8(std::uint8_t value) {
    bytes.push_back(value);
}
void Writer::U16(std::uint16_t value) {
    U8(value >> 8);
    U8(value);
}
void Writer::U32(std::uint32_t value) {
    for (int n = 3; n >= 0; --n)
        U8(value >> (n * 8));
}
void Writer::U64(std::uint64_t value) {
    for (int n = 7; n >= 0; --n)
        U8(value >> (n * 8));
}
void Writer::I64(std::int64_t value) {
    U64(static_cast<std::uint64_t>(value));
}
void Writer::F64(double value) {
    static_assert(sizeof(double) == sizeof(std::uint64_t) &&
                  std::numeric_limits<double>::is_iec559);
    if (!std::isfinite(value))
        throw std::invalid_argument("non-finite numeric payload");
    std::uint64_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    U64(bits);
}
void Writer::Bool(bool value) {
    U8(value ? 1 : 0);
}
void Writer::Count(std::size_t value, std::size_t maximum) {
    if (value > maximum || value > std::numeric_limits<std::uint32_t>::max())
        throw std::invalid_argument("binary collection bound exceeded");
    U32(static_cast<std::uint32_t>(value));
}
void Writer::Text(const std::string& value, std::size_t maximum) {
    Count(value.size(), maximum);
    bytes.insert(bytes.end(), value.begin(), value.end());
}
void Writer::Blob(const ipc::Bytes& value, std::size_t maximum) {
    Count(value.size(), maximum);
    bytes.insert(bytes.end(), value.begin(), value.end());
}
Reader::Reader(const ipc::Bytes& bytes) : bytes_(bytes) {
    if (bytes.size() > 65536)
        throw std::invalid_argument("binary message exceeds control bound");
}
std::uint8_t Reader::U8() {
    if (position_ == bytes_.size())
        throw std::invalid_argument("truncated binary payload");
    return bytes_[position_++];
}
std::uint16_t Reader::U16() {
    const auto high = U8();
    return static_cast<std::uint16_t>((high << 8) | U8());
}
std::uint32_t Reader::U32() {
    std::uint32_t value = 0;
    for (int i = 0; i < 4; ++i)
        value = (value << 8) | U8();
    return value;
}
std::uint64_t Reader::U64() {
    std::uint64_t value = 0;
    for (int i = 0; i < 8; ++i)
        value = (value << 8) | U8();
    return value;
}
std::int64_t Reader::I64() {
    const auto value = U64();
    if (value <= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
        return static_cast<std::int64_t>(value);
    return -1 - static_cast<std::int64_t>(std::numeric_limits<std::uint64_t>::max() - value);
}
double Reader::F64() {
    const auto bits = U64();
    double value;
    std::memcpy(&value, &bits, sizeof(value));
    if (!std::isfinite(value))
        throw std::invalid_argument("non-finite numeric payload");
    return value;
}
bool Reader::Bool() {
    const auto value = U8();
    if (value > 1)
        throw std::invalid_argument("invalid boolean");
    return value != 0;
}
std::size_t Reader::Count(std::size_t maximum) {
    const auto count = U32();
    if (count > maximum)
        throw std::invalid_argument("binary collection bound exceeded");
    return count;
}
ipc::Bytes Reader::Blob(std::size_t maximum) {
    const auto count = Count(maximum);
    if (count > bytes_.size() - position_)
        throw std::invalid_argument("truncated binary field");
    const auto begin = bytes_.begin() + static_cast<std::ptrdiff_t>(position_);
    position_ += count;
    return ipc::Bytes(begin, begin + static_cast<std::ptrdiff_t>(count));
}
std::string Reader::Text(std::size_t maximum) {
    const auto value = Blob(maximum);
    return std::string(value.begin(), value.end());
}
void Reader::Finish() const {
    if (position_ != bytes_.size())
        throw std::invalid_argument("trailing binary payload");
}
} // namespace tcu::support
