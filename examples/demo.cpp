#include <cstdio>
#include "pa/pa.hpp"
using namespace pa;

int main() {
    LegParams lp;
    Vec3 up{0, 1, 0}, fwd{0, 0, 1};
    float slope = 20.0f * kPi / 180.0f;

    GroundHit g;
    g.hit = true;
    g.point = {0, 0.15f, 0.1f};
    g.normal = {0, std::cos(slope), -std::sin(slope)};

    PelvisSolver pelvis;
    std::printf("-- foot IK on a 20 deg ramp (pelvis settles over time) --\n");
    for (int f = 0; f < 6; ++f) {
        float off = pelvis.Update(-0.12f, 0.0f, 1 / 60.0f);
        Vec3 hip{0, 0.9f + off, 0};
        LegResult r = SolveLeg(hip, {0, 0.1f, 0}, g, up, fwd, lp, 1.0f);
        std::printf("frame %d  pelvis %+.3f  knee (%.2f %.2f %.2f)  ankle (%.2f %.2f %.2f)  tilt %.1f deg\n", f, off,
                    r.knee.x, r.knee.y, r.knee.z, r.ankle.x, r.ankle.y, r.ankle.z, r.footRot.Angle() * 180 / kPi);
    }

    std::printf("-- cartoon --\n");
    Squash s = SquashStretch({0, 8, 0}, 8.0f, 1.6f);
    std::printf("stretch along velocity %.2f, perpendicular %.2f\n", s.along, s.perp);
    std::printf("anticipation dip at t=0.2: %.3f, overshoot at t=0.8: %.3f\n", EaseInBack(0.2f), EaseOutBack(0.8f));
    for (float t = 0; t < 0.25f; t += 1 / 60.0f) std::printf("%.3f->%.3f ", t, AnimateOnTwos(t));
    std::printf("\n-- breathing --\n");
    for (int i = 0; i < 5; ++i) std::printf("%+.4f ", Breathing(i * 0.5f));
    std::printf("\n");
    return 0;
}
