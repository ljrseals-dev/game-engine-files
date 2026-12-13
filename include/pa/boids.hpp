#pragma once
// Flocking (separation / alignment / cohesion). O(n^2): fine for hundreds; add a grid for more.
#include <vector>
#include "math.hpp"

namespace pa {

struct Boid { Vec3 p, v; };
struct BoidParams {
    float radius = 2.0f, sepRadius = 0.7f;
    float wSep = 1.5f, wAli = 1.0f, wCoh = 1.0f;
    float maxSpeed = 3.0f, maxForce = 6.0f;
};

inline void StepBoids(std::vector<Boid>& b, const BoidParams& P, float dt) {
    std::vector<Vec3> acc(b.size());
    for (size_t i = 0; i < b.size(); ++i) {
        Vec3 sep, ali, coh;
        int n = 0;
        for (size_t j = 0; j < b.size(); ++j) {
            if (i == j) continue;
            Vec3 d = b[j].p - b[i].p;
            float d2 = d.LengthSq();
            if (d2 >= P.radius * P.radius) continue;
            ++n; ali += b[j].v; coh += b[j].p;
            if (d2 < P.sepRadius * P.sepRadius && d2 > kEps) sep -= d * (1.0f / d2);
        }
        Vec3 steer = sep * P.wSep;
        if (n > 0) {
            float inv = 1.0f / (float)n;
            steer += (ali * inv - b[i].v) * P.wAli + (coh * inv - b[i].p) * P.wCoh;
        }
        acc[i] = ClampLength(steer, P.maxForce);
    }
    for (size_t i = 0; i < b.size(); ++i) {
        b[i].v = ClampLength(b[i].v + acc[i] * dt, P.maxSpeed);
        b[i].p += b[i].v * dt;
    }
}

}  // namespace pa
