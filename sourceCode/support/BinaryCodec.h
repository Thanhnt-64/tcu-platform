#pragma once

#include "ProtocolMessage.h"
#include <cstddef>
#include <cstdint>
#include <string>

namespace tcu::support {
// Service payload utilities only. Native binderSocket owns every frame,
// connection, endpoint, request ID and dispatch operation.
class Writer {
  public:
    ipc::Bytes bytes;
    void U8(std::uint8_t value);
    void U16(std::uint16_t value);
    void U32(std::uint32_t value);
    void U64(std::uint64_t value);
    void I64(std::int64_t value);
    void F64(double value);
    void Bool(bool value);
    void Text(const std::string& value, std::size_t maximum = 64);
    void Blob(const ipc::Bytes& value, std::size_t maximum = 64000);
    void Count(std::size_t value, std::size_t maximum);
};

class Reader {
  public:
    explicit Reader(const ipc::Bytes& bytes);
    std::uint8_t U8();
    std::uint16_t U16();
    std::uint32_t U32();
    std::uint64_t U64();
    std::int64_t I64();
    double F64();
    bool Bool();
    std::string Text(std::size_t maximum = 64);
    ipc::Bytes Blob(std::size_t maximum = 64000);
    std::size_t Count(std::size_t maximum);
    void Finish() const;

  private:
    const ipc::Bytes& bytes_;
    std::size_t position_ = 0;
};
} // namespace tcu::support
