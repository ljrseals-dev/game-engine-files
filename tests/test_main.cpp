#include <cstdio>
#include "pa/pa.hpp"
using namespace pa;

static int g_fail = 0, g_n = 0;
#define CHECK(c) do { ++g_n; if (!(c)) { ++g_fail; std::printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static bool Near(float a, float b, float t = 1e-3f) { return std::fabs(a - b) <= t; }
static bool NearV(Vec3 a, Vec3 b, float t = 1e-3f) { return (a - b).Length() <= t; }

int main() {
    Vec3 up{0, 1, 0};

    // Quaternions
    CHECK(NearV(Quat::FromAxisAngle({0, 1, 0}, kPi / 2).Rotate({1, 0, 0}), {0, 0, -1}));
    Vec3 n = Vec3{0.3f, 0.9f, -0.2f}.Normalized();
    CHECK(NearV(Quat::FromTo(up, n).Rotate(up), n));
    CHECK(NearV(Quat::FromTo(up, -up).Rotate(up), -up));
    Quat q = NLerp(Quat{}, Quat::FromTo(up, n), 0.3f);
    CHECK(Near(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z, 1.0f));

    // Slope alignment: clamped to exact max angle, identity on flat ground
    Vec3 n45 = Vec3{0, std::cos(kPi / 4), -std::sin(kPi / 4)};
    CHECK(Near(SlopeAlignment(n45, up, 20 * kPi / 180).Angle(), 20 * kPi / 180, 2e-3f));
    CHECK(Near(SlopeAlignment(up, up, 0.5f).Angle(), 0.0f));

    // Two-bone IK
    {
        Vec3 hip{0, 1, 0}, tgt{0.2f, 0.2f, 0.1f};
        IKResult r = TwoBoneIK(hip, tgt, 0.5f, 0.5f, {0, 0, 1});
        CHECK(r.reached);
        CHECK(Near((r.knee - hip).Length(), 0.5f));
        CHECK(Near((r.end - r.knee).Length(), 0.5f));
        CHECK(NearV(r.end, tgt));
        CHECK(r.knee.Dot(Vec3{0, 0, 1}) - ((hip + r.end) * 0.5f).Dot(Vec3{0, 0, 1}) > 0);  // bends toward pole
        IKResult far = TwoBoneIK(hip, {0, -5, 0}, 0.5f, 0.5f, {0, 0, 1});
        CHECK(!far.reached);
        CHECK(Near((far.knee - hip).Length(), 0.5f) && Near((far.end - far.knee).Length(), 0.5f));
        IKResult same = TwoBoneIK(hip, hip, 0.5f, 0.5f, {0, 0, 1});  // zero-length target: no NaN
        CHECK(std::isfinite(same.knee.x) && std::isfinite(same.knee.y) && std::isfinite(same.knee.z));
        IKResult par = TwoBoneIK(hip, {0, 0.2f, 0}, 0.5f, 0.5f, {0, 1, 0});  // pole parallel to leg
        CHECK(std::isfinite(par.knee.x) && Near((par.knee - hip).Length(), 0.5f));
    }

    // Leg solve on a ramp: ankle sits on the surface offset, foot tilts, weight 0 keeps animation
    {
        LegParams lp;
        GroundHit g; g.hit = true; g.point = {0, 0.2f, 0}; g.normal = n45;
        LegResult r = SolveLeg({0, 0.95f, 0}, {0, 0.1f, 0}, g, up, {0, 0, 1}, lp, 1.0f);
        CHECK(NearV(r.ankle, g.point + n45 * lp.ankleHeight));
        CHECK(r.footRot.Angle() > 0.3f);
        LegResult s = SolveLeg({0, 0.95f, 0}, {0, 0.1f, 0}, g, up, {0, 0, 1}, lp, 0.0f);
        CHECK(NearV(s.ankle, {0, 0.1f, 0}) && Near(s.footRot.Angle(), 0.0f));
    }

    // Pelvis + critically damped spring: converges, never overshoots
    {
        PelvisSolver ps;
        bool overshoot = false;
        for (int i = 0; i < 120; ++i) { float o = ps.Update(-0.3f, 0.0f, 1 / 60.0f); if (o < -0.3001f) overshoot = true; }
        CHECK(Near(ps.offset, -0.3f, 5e-3f) && !overshoot);
        float x = 1, v = 0;
        for (int i = 0; i < 120; ++i) CriticallyDamped(x, v, 0.0f, 0.1f, 1 / 60.0f);
        CHECK(x >= 0 && x < 0.01f);
    }

    // Underdamped spring overshoots (cartoon follow-through)
    {
        Spring<float> s; s.SetDamping(200, 0.3f);
        float mx = 0;
        for (int i = 0; i < 120; ++i) { s.Step(1.0f, 1 / 60.0f); mx = std::max(mx, s.x); }
        CHECK(mx > 1.05f);
    }

    // Cartoon helpers
    {
        Squash sq = SquashStretch({6, 0, 0}, 6.0f, 1.5f);
        CHECK(Near(sq.along * sq.perp * sq.perp, 1.0f));
        CHECK(EaseInBack(0.2f) < 0 && EaseOutBack(0.8f) > 1.0f);
        CHECK(Near(EaseInBack(1.0f), 1.0f) && Near(EaseOutBack(1.0f), 1.0f));
        CHECK(Near(AnimateOnTwos(0.05f), 0.0f) && Near(AnimateOnTwos(0.09f), 2.0f / 24.0f));
        CHECK(Near(AnimateOnTwos(1.0f), 1.0f));
    }

    // Noise
    for (int i = 0; i < 1000; ++i) { float v = ValueNoise1D(i * 0.137f - 20.0f, 7); CHECK(v >= 0 && v <= 1); }

    // Verlet chain keeps segment lengths while the anchor moves
    {
        VerletChain c; c.Init({0, 2, 0}, {1, 0, 0}, 8, 0.25f);
        for (int i = 0; i < 200; ++i) c.Step({std::sin(i * 0.05f), 2, 0}, 1 / 60.0f);
        bool ok = true;
        for (size_t i = 1; i < c.p.size(); ++i) ok = ok && Near((c.p[i] - c.p[i - 1]).Length(), 0.25f, 1e-3f);
        CHECK(ok);
    }

    // Boids respect speed cap
    {
        std::vector<Boid> b;
        for (int i = 0; i < 30; ++i) b.push_back({{(float)(i % 6) * 0.4f, (float)(i / 6) * 0.4f, 0}, {1, 0, 0}});
        BoidParams P;
        for (int i = 0; i < 100; ++i) StepBoids(b, P, 1 / 60.0f);
        bool ok = true;
        for (auto& x : b) ok = ok && x.v.Length() <= P.maxSpeed + 1e-3f && std::isfinite(x.p.x);
        CHECK(ok);
    }

    std::printf("%d/%d checks passed\n", g_n - g_fail, g_n);
    return g_fail ? 1 : 0;
}
