#pragma once
// Springs: the cheapest way to get smooth, reactive, organic motion.
#include <cmath>
#include "math.hpp"

namespace pa {

// Critically damped spring, closed form (unconditionally stable for any dt).
// Use to SMOOTH procedural outputs (pelvis height, IK weights, foot targets): no overshoot, no popping.
// halfLife ~ how quickly it settles (seconds). Works for float or Vec3.
template <class T>
void CriticallyDamped(T& x, T& v, const T& goal, float halfLife, float dt) {
    float y = 0.69314718f / std::max(halfLife, 1e-5f);  // ln2 / halfLife
    T j0 = x - goal;
    T j1 = v + j0 * y;
    float e = std::exp(-y * dt);
    x = (j0 + j1 * dt) * e + goal;
    v = (v - j1 * (y * dt)) * e;
}

// Underdamped spring for CARTOON follow-through/overshoot. Sub-stepped semi-implicit Euler (stable).
// zeta < 1 overshoots (0.2 = bouncy, 0.6 = gentle), zeta = 1 critical.
template <class T>
struct Spring {
    T x{}, v{};
    float stiffness = 200.0f, damping = 8.0f;

    void SetDamping(float k, float zeta) { stiffness = k; damping = 2.0f * zeta * std::sqrt(k); }
    void Step(const T& goal, float dt) {
        int n = std::max(1, (int)std::ceil(dt * 240.0f));
        float h = dt / (float)n;
        for (int i = 0; i < n; ++i) {
            T a = (goal - x) * stiffness - v * damping;
            v = v + a * h;
            x = x + v * h;
        }
    }
};

}  // namespace pa
