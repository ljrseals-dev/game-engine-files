// Deterministic boids flock: prints centroid, spread, and mean speed.
#include <cstdio>
#include "pa/pa.hpp"
using namespace pa;

int main() {
    std::vector<Boid> b;
    for (uint32_t i = 0; i < 40; ++i) {
        Vec3 p{Hash01(i * 3) * 6, Hash01(i * 3 + 1) * 6, Hash01(i * 3 + 2) * 6};
        Vec3 v{Hash01(i * 7) - 0.5f, Hash01(i * 7 + 1) - 0.5f, Hash01(i * 7 + 2) - 0.5f};
        b.push_back({p, v});
    }
    BoidParams P;
    std::printf("step  centroid(x y z)         spread  speed\n");
    for (int s = 0; s <= 300; ++s) {
        if (s % 60 == 0) {
            Vec3 c; float sp = 0;
            for (auto& x : b) { c += x.p; sp += x.v.Length(); }
            c = c * (1.0f / (float)b.size());
            float spread = 0;
            for (auto& x : b) spread += (x.p - c).Length();
            std::printf("%3d   (%5.2f %5.2f %5.2f)   %5.2f   %.2f\n", s, c.x, c.y, c.z, spread / (float)b.size(), sp / (float)b.size());
        }
        StepBoids(b, P, 1 / 60.0f);
    }
    return 0;
}
