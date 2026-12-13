#pragma once
#include <cstdint>
#include "math.hpp"

namespace pa {

inline float Hash01(uint32_t n) {
    n = (n << 13) ^ n;
    n = n * (n * n * 15731u + 789221u) + 1376312589u;
    return (float)(n & 0x7fffffffu) / 2147483647.0f;
}
// Smooth 1D value noise in [0,1]. Seed gives each character/instance its own variation.
inline float ValueNoise1D(float x, uint32_t seed = 0) {
    if (!std::isfinite(x)) x = 0.0f;
    x = Clamp(x, -1.0e9f, 1.0e9f);  // keeps the int conversion below inside int32 range (no UB)
    float f = std::floor(x), t = x - f;
    t = t * t * (3.0f - 2.0f * t);
    uint32_t i = (uint32_t)(int32_t)f + seed * 1013u;
    return Lerp(Hash01(i), Hash01(i + 1u), t);
}
inline float SignedNoise1D(float x, uint32_t seed = 0) { return ValueNoise1D(x, seed) * 2.0f - 1.0f; }
inline float Fbm1D(float x, int octaves = 3, uint32_t seed = 0) {
    float sum = 0, amp = 0.5f, norm = 0;
    for (int i = 0; i < octaves; ++i) { sum += amp * SignedNoise1D(x, seed + (uint32_t)i); norm += amp; x *= 2.0f; amp *= 0.5f; }
    return sum / norm;
}
// Idle breathing: sine core + slow noise so it never looks like a loop. Output ~[-depth, depth].
inline float Breathing(float t, float breathsPerSec = 0.25f, float depth = 0.02f, uint32_t seed = 0) {
    return depth * (0.8f * std::sin(2.0f * kPi * breathsPerSec * t) + 0.2f * SignedNoise1D(t * 0.3f, seed));
}

}  // namespace pa
