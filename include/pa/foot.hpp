#pragma once
// Foot placement layered ON TOP of a base animation pose:
//   base pose -> pelvis offset -> per-leg IK (weighted by contact) -> foot tilt
#include "ik.hpp"
#include "math.hpp"
#include "spring.hpp"

namespace pa {

struct GroundHit {
    Vec3 point;
    Vec3 normal{0, 1, 0};
    bool hit = false;
};

struct LegParams {
    float thigh = 0.45f, calf = 0.45f;
    float ankleHeight = 0.1f;  // ankle joint height above the sole
};

struct LegResult {
    Vec3 knee, ankle;
    Quat footRot;  // apply as a world-space offset on top of the animated foot rotation
    bool reached = false;
};

// Rotation tilting `up` toward the ground normal, clamped to maxAngle (exact angle via slerp).
// Smooth by construction: no hard threshold, no dead zone, no degenerate axis on flat ground.
inline Quat SlopeAlignment(const Vec3& normal, const Vec3& up, float maxAngle) {
    Quat q = Quat::FromTo(up.Normalized(), normal.Normalized());
    float ang = q.Angle();
    if (ang <= maxAngle || ang < kEps) return q;
    return Slerp(Quat{}, q, maxAngle / ang);
}

// ikWeight in [0,1]: drive from the animation's foot-contact phase (1 = planted, 0 = swinging).
// Blends the animated ankle toward the grounded ankle so swing-phase feet keep the authored motion.
inline LegResult SolveLeg(const Vec3& hip, const Vec3& animAnkle, const GroundHit& ground, const Vec3& up,
                          const Vec3& pole, const LegParams& lp, float ikWeight, float maxSlope = 0.6f) {
    Vec3 target = animAnkle;
    Quat rot;
    if (ground.hit) {
        Vec3 n = ground.normal.Normalized();
        Vec3 grounded = ground.point + n * lp.ankleHeight;  // ground.point = surface hit, NOT an ankle
        float w = Clamp(ikWeight, 0.0f, 1.0f);
        target = Lerp(animAnkle, grounded, w);
        rot = NLerp(Quat{}, SlopeAlignment(n, up, maxSlope), w);
    }
    IKResult ik = TwoBoneIK(hip, target, lp.thigh, lp.calf, pole);
    LegResult r;
    r.knee = ik.knee; r.ankle = ik.end; r.footRot = rot; r.reached = ik.reached;
    return r;
}

// Lowers (or raises) the pelvis so the lower foot can reach without hyperextending. Smoothed over time.
// deltaX = (grounded ankle height - animated ankle height) for each foot.
struct PelvisSolver {
    float offset = 0, vel = 0;
    float halfLife = 0.1f, maxDrop = 0.4f, maxRise = 0.1f;

    float Update(float deltaL, float deltaR, float dt) {
        float goal = Clamp(std::min(deltaL, deltaR), -maxDrop, maxRise);
        CriticallyDamped(offset, vel, goal, halfLife, dt);
        return offset;  // add to hip Y BEFORE calling SolveLeg
    }
};

}  // namespace pa
