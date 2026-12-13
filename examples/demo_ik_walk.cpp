// Demo 3: procedural walker with two-bone foot IK (scenes/walker.scene), plus a standalone skeletal IK reach test.
#include "animation/skeletal_model.hpp"
#include "demo_util.hpp"
int main(int argc, char** argv) {
    int rc = demo::RunSceneDemo("ik walk", "walker.scene", "demo_ik_walk.gif", argc, argv);
    if (rc) return rc;
    using namespace ue::anim;
    Skeleton sk; auto h = sk.AddBone("hip", -1, {{0, 1, 0}, Quat{}, {1, 1, 1}}); auto k = sk.AddBone("knee", h.value(), {{0, -0.5f, 0}, Quat{}, {1, 1, 1}});
    auto a = sk.AddBone("ankle", k.value(), {{0, -0.5f, 0}, Quat{}, {1, 1, 1}});
    Pose p = BindPose(sk); float worst = 0;
    for (int i = 0; i < 100; ++i) { Vec3 t{0.25f * std::sin(i * 0.2f), 0.15f + 0.1f * std::fabs(std::sin(i * 0.1f)), 0};
        if (!SolveTwoBoneIK(sk, p, h.value(), k.value(), a.value(), t, {1, 0, 0})) return demo::Fail("IK rejected valid input");
        auto w = ComputeWorld(sk, p); worst = std::max(worst, (w[2].position - t).Length()); }
    std::printf("  IK foot-target error over 100 targets: max %.5f\n", worst);
    return worst < 1e-2f ? 0 : demo::Fail("IK did not reach reachable targets");
}
