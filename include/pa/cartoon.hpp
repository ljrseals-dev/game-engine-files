#pragma once
// Cartoon principles as small, composable functions.
#include "math.hpp"

namespace pa {

// Squash & stretch: stretch along velocity, thin the perpendicular axes (volume preserved: along * perp^2 = 1).
struct Squash { Vec3 axis{0, 1, 0}; float along = 1, perp = 1; };
inline Squash SquashStretch(const Vec3& velocity, float refSpeed, float maxStretch = 1.5f) {
    Squash s;
    float sp = velocity.Length();
    if (sp < kEps || refSpeed < kEps) return s;
    s.axis = velocity * (1.0f / sp);
    s.along = Lerp(1.0f, maxStretch, Clamp(sp / refSpeed, 0.0f, 1.0f));
    s.perp = 1.0f / std::sqrt(s.along);
    return s;
}

// Easing with ANTICIPATION (dips backward first) and OVERSHOOT (passes the goal, settles). t in [0,1].
inline float EaseInBack(float t, float s = 1.70158f) { return (s + 1.0f) * t * t * t - s * t * t; }
inline float EaseOutBack(float t, float s = 1.70158f) { t -= 1.0f; return 1.0f + (s + 1.0f) * t * t * t + s * t * t; }

// Animating "on twos": quantize time so procedural motion steps like hand-drawn frames.
// holdFrames=2 at 24 fps = 12 poses per second.
inline float AnimateOnTwos(float time, float fps = 24.0f, int holdFrames = 2) {
    float step = (float)holdFrames / fps;
    return std::floor(time / step + 1e-4f) * step;
}

}  // namespace pa
