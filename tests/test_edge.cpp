// Edge cases and invariants.
#include <cstdio>
#include "pa/pa.hpp"
using namespace pa;

static int g_fail = 0, g_n = 0;
#define CHECK(c) do { ++g_n; if (!(c)) { ++g_fail; std::printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static bool Near(float a, float b, float t = 1e-3f) { return std::fabs(a - b) <= t; }
static bool Finite(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

int main() {
    Vec3 up{0, 1, 0};

    // Vec3
    CHECK(Vec3{}.Normalized().LengthSq() == 0.0f);
    CHECK(Near(Vec3{3, 4, 0}.Length(), 5.0f));
    CHECK(Near(ClampLength({10, 0, 0}, 2.0f).Length(), 2.0f) && Near(ClampLength({1, 0, 0}, 2.0f).Length(), 1.0f));
    CHECK(Near(Vec3{1, 0, 0}.Cross({0, 1, 0}).z, 1.0f));

    // Quaternion interpolation
    Quat a, b = Quat::FromAxisAngle({0, 1, 0}, 1.0f);
    CHECK(Near(Slerp(a, b, 0).Angle(), 0.0f) && Near(Slerp(a, b, 1).Angle(), 1.0f));
    CHECK(Near(Slerp(a, b, 0.5f).Angle(), 0.5f));
    Quat nb{-b.w, -b.x, -b.y, -b.z};  // same rotation, opposite sign: must take the short path
    CHECK(Near(NLerp(a, nb, 0.5f).Angle(), NLerp(a, b, 0.5f).Angle()));
    Quat c = b * b.Conjugate();
    CHECK(Near(c.Angle(), 0.0f));
    CHECK(Near((b * b).Angle(), 2.0f));

    // IK: arm solves like a leg; many random targets never produce NaN or wrong bone lengths
    for (int i = 0; i < 500; ++i) {
        Vec3 t{(Hash01(i * 3) - 0.5f) * 3, (Hash01(i * 3 + 1) - 0.5f) * 3, (Hash01(i * 3 + 2) - 0.5f) * 3};
        Vec3 pole{Hash01(i * 5) - 0.5f, Hash01(i * 5 + 1) - 0.5f, Hash01(i * 5 + 2) - 0.5f};
        IKResult r = TwoBoneIK({0, 0, 0}, t, 0.4f, 0.6f, pole);
        CHECK(Finite(r.knee) && Finite(r.end));
        CHECK(Near(r.knee.Length(), 0.4f, 2e-3f) && Near((r.end - r.knee).Length(), 0.6f, 2e-3f));
    }

    // Foot: no ground hit leaves animation untouched; weight 0.5 lands halfway
    {
        LegParams lp;
        GroundHit none;
        LegResult r = SolveLeg({0, 0.95f, 0}, {0, 0.1f, 0}, none, up, {0, 0, 1}, lp, 1.0f);
        CHECK(Near(r.ankle.y, 0.1f) && Near(r.footRot.Angle(), 0.0f));
        GroundHit g; g.hit = true; g.point = {0, 0.3f, 0};
        LegResult h = SolveLeg({0, 0.95f, 0}, {0, 0.1f, 0}, g, up, {0, 0, 1}, lp, 0.5f);
        CHECK(Near(h.ankle.y, 0.25f, 5e-3f));  // halfway between 0.1 and 0.3 + 0.1 ankle offset
        // Flat ground, any weight: identity tilt (no degenerate axis)
        CHECK(Near(SolveLeg({0, 0.95f, 0}, {0, 0.1f, 0}, g, up, {0, 0, 1}, lp, 1.0f).footRot.Angle(), 0.0f));
        // Upside-down normal is clamped, not NaN
        GroundHit d; d.hit = true; d.point = {0, 0.1f, 0}; d.normal = {0, -1, 0};
        LegResult dr = SolveLeg({0, 0.95f, 0}, {0, 0.1f, 0}, d, up, {0, 0, 1}, lp, 1.0f);
        CHECK(Finite(dr.knee) && dr.footRot.Angle() <= 0.6f + 1e-3f);
    }

    // Pelvis: clamps to maxDrop and maxRise, ignores the higher foot
    {
        PelvisSolver p;
        for (int i = 0; i < 300; ++i) p.Update(-5.0f, -5.0f, 1 / 60.0f);
        CHECK(Near(p.offset, -p.maxDrop, 5e-3f));
        PelvisSolver q;
        for (int i = 0; i < 300; ++i) q.Update(5.0f, 5.0f, 1 / 60.0f);
        CHECK(Near(q.offset, q.maxRise, 5e-3f));
        PelvisSolver r;
        for (int i = 0; i < 300; ++i) r.Update(-0.2f, 0.3f, 1 / 60.0f);
        CHECK(Near(r.offset, -0.2f, 5e-3f));
    }

    // Springs: stable at huge dt, critical (zeta=1) does not overshoot, Vec3 works
    {
        float x = 1, v = 0;
        CriticallyDamped(x, v, 0.0f, 0.1f, 10.0f);
        CHECK(std::isfinite(x) && Near(x, 0.0f, 1e-3f));
        Spring<float> s; s.SetDamping(300, 1.0f);
        float mx = 0;
        for (int i = 0; i < 240; ++i) { s.Step(1.0f, 1 / 60.0f); mx = std::max(mx, s.x); }
        CHECK(mx <= 1.001f && Near(s.x, 1.0f, 1e-2f));
        Vec3 px{}, pv{};
        for (int i = 0; i < 120; ++i) CriticallyDamped(px, pv, Vec3{1, 2, 3}, 0.1f, 1 / 60.0f);
        CHECK(Near(px.x, 1.0f, 1e-2f) && Near(px.z, 3.0f, 1e-2f));
        Spring<float> big; big.SetDamping(5000, 0.1f);
        for (int i = 0; i < 60; ++i) big.Step(1.0f, 0.1f);  // large dt: sub-stepping keeps it finite
        CHECK(std::isfinite(big.x) && std::fabs(big.x) < 10.0f);
    }

    // Noise: deterministic, seed-dependent, bounded fBm and breathing
    {
        CHECK(ValueNoise1D(3.7f, 5) == ValueNoise1D(3.7f, 5));
        bool differs = false;
        for (int i = 0; i < 20; ++i) differs = differs || ValueNoise1D(i * 0.5f, 1) != ValueNoise1D(i * 0.5f, 2);
        CHECK(differs);
        for (int i = 0; i < 500; ++i) {
            CHECK(std::fabs(Fbm1D(i * 0.21f - 50.0f, 4, 3)) <= 1.0f);
            CHECK(std::fabs(Breathing(i * 0.1f, 0.25f, 0.02f, 9)) <= 0.02f + 1e-5f);
        }
        CHECK(Near(ValueNoise1D(4.0f), Hash01(4u), 1e-5f));  // at integers noise equals the lattice hash
    }

    // Cartoon helpers
    {
        Squash none = SquashStretch({}, 5.0f);
        CHECK(Near(none.along, 1.0f) && Near(none.perp, 1.0f));
        Squash capped = SquashStretch({100, 0, 0}, 5.0f, 1.5f);
        CHECK(Near(capped.along, 1.5f));
        CHECK(Near(AnimateOnTwos(-0.01f), -2.0f / 24.0f));  // negative time floors correctly
        for (int i = 0; i < 300; ++i) {  // holds exactly 2 frames, then steps
            float t = i / 60.0f, q = AnimateOnTwos(t);
            CHECK(q <= t + 1e-4f && t - q < 2.0f / 24.0f + 1e-4f);
        }
    }

    // Chain: tiny counts, pinned anchor, stays finite under a violent anchor
    {
        VerletChain tiny; tiny.Init({0, 0, 0}, {1, 0, 0}, 1, 0.3f);  // clamped to 2 points
        tiny.Step({0, 0, 0}, 1 / 60.0f);
        CHECK(tiny.p.size() == 2 && Finite(tiny.p[1]));
        VerletChain ch; ch.Init({0, 0, 0}, {0, -1, 0}, 6, 0.2f);
        for (int i = 0; i < 300; ++i) ch.Step({(float)(i % 2) * 5.0f, 0, 0}, 1 / 60.0f);
        bool ok = true;
        for (auto& pt : ch.p) ok = ok && Finite(pt);
        CHECK(ok && ch.p[0].x == 5.0f * (299 % 2));
    }

    // Boids: empty and single-boid flocks are safe; separation pushes close pair apart
    {
        std::vector<Boid> none;
        StepBoids(none, BoidParams{}, 1 / 60.0f);
        std::vector<Boid> one{{{0, 0, 0}, {1, 0, 0}}};
        StepBoids(one, BoidParams{}, 1 / 60.0f);
        CHECK(Finite(one[0].p));
        std::vector<Boid> pair{{{0, 0, 0}, {}}, {{0.1f, 0, 0}, {}}};
        BoidParams P; P.wAli = 0; P.wCoh = 0;
        for (int i = 0; i < 30; ++i) StepBoids(pair, P, 1 / 60.0f);
        CHECK((pair[1].p - pair[0].p).Length() > 0.1f);
    }

    std::printf("%d/%d edge checks passed\n", g_n - g_fail, g_n);
    return g_fail ? 1 : 0;
}
