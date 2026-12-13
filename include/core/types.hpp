#pragma once
// Shared fixed-width aliases and engine identity. No dependencies beyond the standard library.
#include <cstddef>
#include <cstdint>

namespace ue {

constexpr int kVersionMajor = 0;
constexpr int kVersionMinor = 4;
constexpr int kVersionPatch = 0;
inline const char* VersionString() { return "0.4.0"; }

namespace core {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using i32 = std::int32_t;
using i64 = std::int64_t;

// 64-bit FNV-1a, used for deterministic state fingerprints. Feed raw bytes or typed values.
class Hasher {
public:
    void Bytes(const void* data, std::size_t n) {
        const u8* p = static_cast<const u8*>(data);
        for (std::size_t i = 0; i < n; ++i) { h_ ^= p[i]; h_ *= 1099511628211ull; }
    }
    template <class T> void Value(const T& v) { Bytes(&v, sizeof(T)); }
    u64 Digest() const { return h_; }
private:
    u64 h_ = 14695981039346656037ull;
};

}  // namespace core
}  // namespace ue
