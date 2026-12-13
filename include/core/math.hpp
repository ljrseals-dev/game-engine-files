#pragma once
// 2D math, deterministic RNG and numeric helpers layered on the existing pa:: vector/quaternion types.
#include <cmath>
#include <cstdint>
#include <limits>
#include "pa/math.hpp"

namespace ue::core {

using pa::Vec3;
using pa::Quat;
constexpr float kPi = pa::kPi;

inline bool IsFinite(float x) { return std::isfinite(x); }
inline bool IsFinite(const Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
inline bool NearlyEqual(float a, float b, float eps = 1e-5f) {
    return std::fabs(a - b) <= eps * std::max(1.0f, std::max(std::fabs(a), std::fabs(b)));
}
inline float DegToRad(float d) { return d * (kPi / 180.0f); }
inline float RadToDeg(float r) { return r * (180.0f / kPi); }
// Replaces NaN/inf with `fallback`: the standard guard for values arriving from outside the engine.
inline float Sanitize(float x, float fallback = 0.0f) { return std::isfinite(x) ? x : fallback; }

struct Vec2 {
    float x = 0, y = 0;
    Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    Vec2 operator-() const { return {-x, -y}; }
    Vec2& operator+=(Vec2 o) { x += o.x; y += o.y; return *this; }
    Vec2& operator-=(Vec2 o) { x -= o.x; y -= o.y; return *this; }
    bool operator==(Vec2 o) const { return x == o.x && y == o.y; }
    float Dot(Vec2 o) const { return x * o.x + y * o.y; }
    float Cross(Vec2 o) const { return x * o.y - y * o.x; }  // z of the 3D cross product
    float LengthSq() const { return Dot(*this); }
    float Length() const { return std::sqrt(LengthSq()); }
    Vec2 Normalized() const { float l2 = LengthSq(); return l2 < 1e-12f ? Vec2{} : *this * (1.0f / std::sqrt(l2)); }
    Vec2 Perp() const { return {-y, x}; }
};
inline Vec2 operator*(float s, Vec2 v) { return v * s; }
inline Vec3 ToVec3(Vec2 v, float z = 0) { return {v.x, v.y, z}; }
inline Vec2 ToVec2(const Vec3& v) { return {v.x, v.y}; }

// Axis-aligned rectangle in 2D. Valid when min <= max on both axes.
struct AABB {
    Vec2 min, max;
    static AABB FromCenter(Vec2 c, Vec2 half) { return {c - half, c + half}; }
    bool Valid() const { return min.x <= max.x && min.y <= max.y; }
    Vec2 Center() const { return (min + max) * 0.5f; }
    Vec2 HalfSize() const { return (max - min) * 0.5f; }
    bool Contains(Vec2 p) const { return p.x >= min.x && p.x <= max.x && p.y >= min.y && p.y <= max.y; }
    bool Overlaps(const AABB& o) const { return min.x <= o.max.x && max.x >= o.min.x && min.y <= o.max.y && max.y >= o.min.y; }
    AABB Expanded(float m) const { return {{min.x - m, min.y - m}, {max.x + m, max.y + m}}; }
    AABB Union(const AABB& o) const { return {{std::min(min.x, o.min.x), std::min(min.y, o.min.y)}, {std::max(max.x, o.max.x), std::max(max.y, o.max.y)}}; }
};

// 2D affine transform (column-vector convention): p' = M * p, M = [a c tx; b d ty; 0 0 1].
struct Mat3 {
    float a = 1, b = 0, c = 0, d = 1, tx = 0, ty = 0;
    static Mat3 Translation(Vec2 t) { Mat3 m; m.tx = t.x; m.ty = t.y; return m; }
    static Mat3 Scale(Vec2 s) { Mat3 m; m.a = s.x; m.d = s.y; return m; }
    static Mat3 Rotation(float rad) { float cs = std::cos(rad), sn = std::sin(rad); Mat3 m; m.a = cs; m.b = sn; m.c = -sn; m.d = cs; return m; }
    Vec2 Apply(Vec2 p) const { return {a * p.x + c * p.y + tx, b * p.x + d * p.y + ty}; }
    Vec2 ApplyVector(Vec2 v) const { return {a * v.x + c * v.y, b * v.x + d * v.y}; }
    // this * o : apply `o` first, then `this`.
    Mat3 operator*(const Mat3& o) const {
        Mat3 r;
        r.a = a * o.a + c * o.b;  r.c = a * o.c + c * o.d;
        r.b = b * o.a + d * o.b;  r.d = b * o.c + d * o.d;
        r.tx = a * o.tx + c * o.ty + tx;  r.ty = b * o.tx + d * o.ty + ty;
        return r;
    }
    float Determinant() const { return a * d - b * c; }
    // Returns false (and leaves `out` untouched) for singular matrices.
    bool Inverse(Mat3& out) const {
        float det = Determinant();
        if (std::fabs(det) < 1e-12f) return false;
        float id = 1.0f / det;
        out.a = d * id; out.b = -b * id; out.c = -c * id; out.d = a * id;
        out.tx = -(out.a * tx + out.c * ty); out.ty = -(out.b * tx + out.d * ty);
        return true;
    }
};

// PCG32 (O'Neill). Identical output on every platform and compiler: the engine's only source of randomness.
class Rng {
public:
    explicit Rng(std::uint64_t seed = 1, std::uint64_t stream = 54) { Seed(seed, stream); }
    void Seed(std::uint64_t seed, std::uint64_t stream = 54) {
        state_ = 0; inc_ = (stream << 1u) | 1u;
        NextU32(); state_ += seed; NextU32();
    }
    std::uint32_t NextU32() {
        std::uint64_t old = state_;
        state_ = old * 6364136223846793005ull + inc_;
        std::uint32_t xs = (std::uint32_t)(((old >> 18u) ^ old) >> 27u);
        std::uint32_t rot = (std::uint32_t)(old >> 59u);
        return (xs >> rot) | (xs << ((~rot + 1u) & 31u));
    }
    float NextFloat01() { return (float)(NextU32() >> 8) * (1.0f / 16777216.0f); }  // [0,1), 24 random bits
    float Range(float lo, float hi) { return lo + (hi - lo) * NextFloat01(); }
    // Uniform in [0, n); returns 0 for n == 0. Unbiased (rejection sampling).
    std::uint32_t Below(std::uint32_t n) {
        if (n == 0) return 0;
        std::uint32_t threshold = (0u - n) % n;
        for (;;) { std::uint32_t r = NextU32(); if (r >= threshold) return r % n; }
    }
    std::uint64_t State() const { return state_; }
private:
    std::uint64_t state_ = 0, inc_ = 1;
};

}  // namespace ue::core
