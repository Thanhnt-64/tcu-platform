#pragma once
#include "IntegerCodec.h"
#include <cmath>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>

// Field widths and bounds shared by the TCU data contracts. Each interface
// chooses its own field order and schema. The payload itself is ipc::Bytes.
namespace tcu::fields {
using View = std::basic_string_view<std::uint8_t>;
inline View Read(const ipc::Bytes& data, std::size_t maximum = 64000) {
    if (data.size() > maximum)
        throw std::invalid_argument("oversized payload");
    return data.empty() ? View{} : View(data.data(), data.size());
}
View Read(ipc::Bytes&&, std::size_t = 64000) = delete;
inline View Take(View& in, std::size_t n) {
    if (n > in.size())
        throw std::invalid_argument("truncated field");
    const auto value = in.substr(0, n);
    in.remove_prefix(n);
    return value;
}
inline void Finish(View in) {
    if (!in.empty())
        throw std::invalid_argument("trailing data");
}
inline void U8(ipc::Bytes& out, std::uint8_t v) {
    out.push_back(v);
}
inline std::uint8_t U8(View& in) {
    return Take(in, 1)[0];
}
inline void U16(ipc::Bytes& out, std::uint16_t v) {
    out.push_back(v >> 8);
    out.push_back(v);
}
inline std::uint16_t U16(View& in) {
    const auto b = Take(in, 2);
    return (b[0] << 8) | b[1];
}
inline void U32(ipc::Bytes& out, std::uint32_t v) {
    // The native codec accepts signed words. Preserve the upper half of the
    // unsigned range without an out-of-range signed conversion in C++17.
    const auto word =
        v <= INT32_MAX ? static_cast<std::int32_t>(v) : -1 - static_cast<std::int32_t>(~v);
    const auto b = ipc::IntegerCodec::integer(word);
    out.insert(out.end(), b.begin(), b.end());
}
inline std::uint32_t U32(View& in) {
    const auto b = Take(in, 4);
    return static_cast<std::uint32_t>(ipc::IntegerCodec::integer(ipc::Bytes(b.begin(), b.end())));
}
inline void U64(ipc::Bytes& out, std::uint64_t v) {
    U32(out, v >> 32);
    U32(out, v);
}
inline std::uint64_t U64(View& in) {
    const std::uint64_t high = U32(in);
    return (high << 32) | U32(in);
}
inline void I64(ipc::Bytes& out, std::int64_t v) {
    U64(out, static_cast<std::uint64_t>(v));
}
inline std::int64_t I64(View& in) {
    const auto v = U64(in);
    return v <= INT64_MAX ? static_cast<std::int64_t>(v) : -1 - static_cast<std::int64_t>(~v);
}
inline void F64(ipc::Bytes& out, double v) {
    static_assert(sizeof(double) == sizeof(std::uint64_t) &&
                  std::numeric_limits<double>::is_iec559);
    if (!std::isfinite(v))
        throw std::invalid_argument("non-finite value");
    std::uint64_t bits;
    std::memcpy(&bits, &v, sizeof(bits));
    U64(out, bits);
}
inline double F64(View& in) {
    const auto bits = U64(in);
    double v;
    std::memcpy(&v, &bits, sizeof(v));
    if (!std::isfinite(v))
        throw std::invalid_argument("non-finite value");
    return v;
}
inline void Bool(ipc::Bytes& out, bool v) {
    out.push_back(v);
}
inline bool Bool(View& in) {
    const auto v = U8(in);
    if (v > 1)
        throw std::invalid_argument("invalid boolean");
    return v != 0;
}
inline void Count(ipc::Bytes& out, std::size_t n, std::size_t maximum) {
    if (n > maximum || n > UINT32_MAX)
        throw std::invalid_argument("collection too large");
    U32(out, n);
}
inline std::size_t Count(View& in, std::size_t maximum) {
    const auto n = U32(in);
    if (n > maximum)
        throw std::invalid_argument("collection too large");
    return n;
}
inline void Text(ipc::Bytes& out, std::string_view text, std::size_t maximum = 64) {
    Count(out, text.size(), maximum);
    out.insert(out.end(), text.begin(), text.end());
}
inline std::string Text(View& in, std::size_t maximum = 64) {
    const auto text = Take(in, Count(in, maximum));
    return {text.begin(), text.end()};
}
inline void Blob(ipc::Bytes& out, const ipc::Bytes& bytes, std::size_t maximum = 64000) {
    Count(out, bytes.size(), maximum);
    out.insert(out.end(), bytes.begin(), bytes.end());
}
inline ipc::Bytes Blob(View& in, std::size_t maximum = 64000) {
    const auto b = Take(in, Count(in, maximum));
    return {b.begin(), b.end()};
}
} // namespace tcu::fields
