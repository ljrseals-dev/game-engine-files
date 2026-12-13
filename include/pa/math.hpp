#pragma once
// Minimal, dependency-free math core. All degenerate cases are guarded.
#include <algorithm>
#include <cmath>

namespace pa {

constexpr float kPi = 3.14159265358979f;
constexpr float kEps = 1e-6f;

inline float Clamp(float x, float lo, float hi) { return std::min(std::max(x, lo), hi); }
inline float Lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float SmoothStep(float e0, float e1, float x) {
    float t = Clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    float Dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
    Vec3 Cross(const Vec3& o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
    float LengthSq() const { return Dot(*this); }
    float Length() const { return std::sqrt(LengthSq()); }
    Vec3 Normalized() const {
        float l2 = LengthSq();
        return l2 < 1e-12f ? Vec3{} : (*this) * (1.0f / std::sqrt(l2));
    }
};
inline Vec3 operator*(float s, const Vec3& v) { return v * s; }
inline Vec3 Lerp(const Vec3& a, const Vec3& b, float t) { return a + (b - a) * t; }
inline Vec3 ClampLength(const Vec3& v, float maxLen) {
    float l2 = v.LengthSq();
    return l2 > maxLen * maxLen ? v * (maxLen / std::sqrt(l2)) : v;
}

struct Quat {
    float w = 1, x = 0, y = 0, z = 0;

    Quat operator*(const Quat& q) const {  // Hamilton product: apply q first, then this
        return {w * q.w - x * q.x - y * q.y - z * q.z,
                w * q.x + x * q.w + y * q.z - z * q.y,
                w * q.y - x * q.z + y * q.w + z * q.x,
                w * q.z + x * q.y - y * q.x + z * q.w};
    }
    Quat Conjugate() const { return {w, -x, -y, -z}; }
    float Dot(const Quat& q) const { return w * q.w + x * q.x + y * q.y + z * q.z; }
    Quat Normalized() const {
        float n = std::sqrt(w * w + x * x + y * y + z * z);
        if (n < kEps) return Quat{};
        float i = 1.0f / n;
        return {w * i, x * i, y * i, z * i};
    }
    // v' = v + 2w(q.v x v) + 2 q.v x (q.v x v)
    Vec3 Rotate(const Vec3& v) const {
        Vec3 qv{x, y, z};
        Vec3 t = qv.Cross(v) * 2.0f;
        return v + t * w + qv.Cross(t);
    }
    // Shortest-arc rotation angle in radians, [0, pi].
    float Angle() const { return 2.0f * std::acos(Clamp(std::fabs(w), 0.0f, 1.0f)); }

    static Quat FromAxisAngle(const Vec3& unitAxis, float angle) {
        float s = std::sin(angle * 0.5f);
        return {std::cos(angle * 0.5f), unitAxis.x * s, unitAxis.y * s, unitAxis.z * s};
    }
    // Shortest rotation taking unit vector a to unit vector b. No acos, no NaN.
    static Quat FromTo(const Vec3& a, const Vec3& b) {
        float d = a.Dot(b);
        if (d > 1.0f - 1e-7f) return Quat{};
        if (d < -1.0f + 1e-7f) {  // opposite: any perpendicular axis
            Vec3 axis = std::fabs(a.x) < 0.9f ? Vec3{1, 0, 0}.Cross(a) : Vec3{0, 1, 0}.Cross(a);
            return FromAxisAngle(axis.Normalized(), kPi);
        }
        Vec3 c = a.Cross(b);
        return Quat{1.0f + d, c.x, c.y, c.z}.Normalized();
    }
};

// Normalized lerp: cheap and valid (the blend that the naive "scale components" code gets wrong).
inline Quat NLerp(const Quat& a, Quat b, float t) {
    if (a.Dot(b) < 0) b = {-b.w, -b.x, -b.y, -b.z};
    return Quat{Lerp(a.w, b.w, t), Lerp(a.x, b.x, t), Lerp(a.y, b.y, t), Lerp(a.z, b.z, t)}.Normalized();
}
// Constant-angular-speed interpolation (exact angles; use when clamping by angle).
inline Quat Slerp(const Quat& a, Quat b, float t) {
    float d = a.Dot(b);
    if (d < 0) { b = {-b.w, -b.x, -b.y, -b.z}; d = -d; }
    if (d > 0.9995f) return NLerp(a, b, t);
    float th = std::acos(Clamp(d, -1.0f, 1.0f)), s = std::sin(th);
    float wa = std::sin((1 - t) * th) / s, wb = std::sin(t * th) / s;
    return Quat{wa * a.w + wb * b.w, wa * a.x + wb * b.x, wa * a.y + wb * b.y, wa * a.z + wb * b.z}.Normalized();
}

}  // namespace pa
