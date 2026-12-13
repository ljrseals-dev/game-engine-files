#pragma once
// Verlet distance-constraint chain: tails, ropes, tentacles, antennae, scarves.
#include <vector>
#include "math.hpp"

namespace pa {

struct VerletChain {
    std::vector<Vec3> p, prev;
    float segment = 0.2f, damping = 0.98f;
    Vec3 gravity{0, -9.8f, 0};

    void Init(const Vec3& anchor, const Vec3& dir, int count, float segLen) {
        segment = segLen;
        p.assign((size_t)std::max(count, 2), anchor);
        for (size_t i = 0; i < p.size(); ++i) p[i] = anchor + dir.Normalized() * (segLen * (float)i);
        prev = p;
    }
    // Point 0 is pinned to `anchor` (the bone it hangs from).
    void Step(const Vec3& anchor, float dt, int iterations = 8) {
        for (size_t i = 1; i < p.size(); ++i) {
            Vec3 vel = (p[i] - prev[i]) * damping;
            prev[i] = p[i];
            p[i] += vel + gravity * (dt * dt);
        }
        for (int it = 0; it < iterations; ++it) {
            p[0] = anchor;
            for (size_t i = 1; i < p.size(); ++i) {
                Vec3 d = p[i] - p[i - 1];
                float l = d.Length();
                if (l > kEps) p[i] = p[i - 1] + d * (segment / l);
            }
        }
        prev[0] = p[0] = anchor;
    }
};

}  // namespace pa
