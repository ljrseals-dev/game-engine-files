#pragma once
#include "math.hpp"

namespace pa {

struct IKResult {
    Vec3 knee, end;
    bool reached = false;  // false if target was out of reach and got clamped
};

// Analytic two-bone IK (leg: hip->knee->ankle, arm: shoulder->elbow->wrist).
// `pole` = direction the knee/elbow should bend toward (e.g. character forward for knees).
// Triangle solved with projections (no acos, no sign flips): knee = root + dir*h + bendDir*r,
// h = (a^2 - b^2 + L^2) / 2L,  r = sqrt(a^2 - h^2).
inline IKResult TwoBoneIK(const Vec3& root, const Vec3& target, float a, float b, const Vec3& pole) {
    IKResult r;
    Vec3 d = target - root;
    float len = d.Length();
    Vec3 dir = len > kEps ? d * (1.0f / len) : Vec3{0, -1, 0};

    float minR = std::fabs(a - b) + 1e-4f, maxR = (a + b) * 0.9999f;
    r.reached = len >= minR && len <= maxR;
    float L = Clamp(len, minR, maxR);

    float h = (a * a - b * b + L * L) / (2.0f * L);
    float rad = std::sqrt(std::max(0.0f, a * a - h * h));

    // Bend direction = pole projected onto the plane perpendicular to the leg.
    Vec3 p = pole - dir * pole.Dot(dir);
    if (p.LengthSq() < 1e-8f) {  // pole parallel to leg: pick any stable perpendicular
        Vec3 alt = std::fabs(dir.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
        p = alt - dir * alt.Dot(dir);
    }
    p = p.Normalized();

    r.knee = root + dir * h + p * rad;
    r.end = root + dir * L;
    return r;
}

}  // namespace pa
