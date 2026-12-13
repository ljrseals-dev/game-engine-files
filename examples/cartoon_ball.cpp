// Bouncing ball: stretch in flight, squash on impact (underdamped spring), drawn on twos.
#include <cstdio>
#include "pa/pa.hpp"
using namespace pa;

int main() {
    Vec3 p{0, 3, 0}, v{};
    const float g = -20.0f, dt = 1 / 60.0f, radius = 0.5f;
    Spring<float> squash;           // x = scale offset along Y (0 = none, negative = squashed)
    squash.SetDamping(400, 0.25f);  // bouncy

    std::printf("pose_time  y     scaleY scaleXZ\n");
    for (int f = 0; f < 150; ++f) {
        float t = f * dt;
        v.y += g * dt;
        p += v * dt;
        float goal = 0.0f;
        if (p.y < radius && v.y < 0) {  // impact: squash hard, bounce with energy loss
            p.y = radius;
            squash.x = -0.4f; squash.v = 0;
            v.y = -v.y * 0.8f;
        } else {
            goal = SquashStretch(v, 10.0f, 1.5f).along - 1.0f;  // stretch while moving fast
        }
        squash.Step(goal, dt);
        float along = 1.0f + squash.x, perp = 1.0f / std::sqrt(along);
        if (f % 4 == 0)
            std::printf("%.3f      %.2f  %.2f   %.2f\n", AnimateOnTwos(t), p.y, along, perp);
    }
    return 0;
}
