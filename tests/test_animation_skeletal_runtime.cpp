#include "animation/retargeting.hpp"
#include "test_util.hpp"
#include <limits>

using namespace ue::anim;

int main() {
    Skeleton source, destination;
    BoneTransform root, child;
    root.rotation = Quat{};
    child.position = {0.0f, 1.0f, 0.0f};
    auto sr = source.AddBone("root", -1, root);
    auto sc = source.AddBone("arm", sr.value(), child);
    auto dr = destination.AddBone("root", -1, root);
    auto dc = destination.AddBone("upper_arm", dr.value(), child);
    CHECK(sr && sc && dr && dc);

    Pose sourcePose = BindPose(source);
    sourcePose.local[1].position.y = 2.0f;
    RetargetMap mapping;
    CHECK(mapping.Add(source, destination, {"root", "root", 1.0f}));
    CHECK(mapping.Add(source, destination, {"arm", "upper_arm", 2.0f}));
    CHECK(mapping.Validate(source, destination));
    auto retargeted = mapping.Apply(source, sourcePose, destination);
    CHECK(retargeted);
    CHECK_NEAR(retargeted.value().local[1].position.y, 3.0f, 1e-5f);

    Pose invalid = sourcePose;
    invalid.local[0].position.x = std::numeric_limits<float>::infinity();
    CHECK(!mapping.Apply(source, invalid, destination));
    CHECK(!source.AddBone("bad", -1, BoneTransform{{0,0,0}, Quat{0,0,0,0}, {1,1,1}}));

    Pose other = BindPose(source);
    std::vector<float> badMask{0.0f, std::numeric_limits<float>::quiet_NaN()};
    CHECK(!BlendPoses(sourcePose, other, 0.5f, &badMask));

    Skeleton chain;
    BoneTransform a, b, c;
    b.position = {0, 1, 0}; c.position = {0, 1, 0};
    auto i0 = chain.AddBone("hip", -1, a);
    auto i1 = chain.AddBone("knee", i0.value(), b);
    auto i2 = chain.AddBone("ankle", i1.value(), c);
    CHECK(i0 && i1 && i2);
    Pose pose = BindPose(chain);
    CHECK(SolveTwoBoneIK(chain, pose, i0.value(), i1.value(), i2.value(),
                         {0.5f, 1.5f, 0.0f}, {0,0,1}, 1.0f));
    return tu::Finish("animation_skeletal_runtime");
}
