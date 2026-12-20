#pragma once
#include "Hex.h"
#include <openssl/sha.h>

namespace tcu::fingerprint {
inline std::string Digest(const ipc::Bytes& bytes) {
    unsigned char result[SHA256_DIGEST_LENGTH];
    SHA256(bytes.data(), bytes.size(), result);
    return hex::UpperHex(ipc::Bytes(result, result + SHA256_DIGEST_LENGTH));
}
} // namespace tcu::fingerprint
