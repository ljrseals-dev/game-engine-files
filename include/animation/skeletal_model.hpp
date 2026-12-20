#pragma once
// Bone hierarchy, poses, blending, forward kinematics and two-bone IK integration (built on pa::TwoBoneIK).
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "animation/animation.hpp"
#include "pa/ik.hpp"

namespace ue::anim {

struct BoneTransform {
    Vec3 position;
    Quat rotation;
    Vec3 scale{1, 1, 1};
};

struct Bone { std::string name; int parent = -1; BoneTransform bind; };

inline bool ValidTransform(const BoneTransform& t) {
    const float qn = t.rotation.x*t.rotation.x + t.rotation.y*t.rotation.y +
                     t.rotation.z*t.rotation.z + t.rotation.w*t.rotation.w;
    return core::IsFinite(t.position) && core::IsFinite(t.scale) &&
           std::isfinite(t.rotation.x) && std::isfinite(t.rotation.y) &&
           std::isfinite(t.rotation.z) && std::isfinite(t.rotation.w) &&
           std::isfinite(qn) && qn > 1e-12f;
}

class Skeleton {
public:
    // Parents must be added before children (so index order is a valid evaluation order). Names are unique.
    core::Result<int> AddBone(const std::string& name, int parent, const BoneTransform& bind) {
        if (name.empty()) return core::Result<int>(core::ErrorCode::InvalidArgument, "empty bone name");
        if (Find(name) >= 0) return core::Result<int>(core::ErrorCode::AlreadyExists, "duplicate bone '" + name + "'");
        if (parent < -1 || parent >= (int)bones_.size()) return core::Result<int>(core::ErrorCode::InvalidArgument, "parent must be an existing bone or -1");
        if (!ValidTransform(bind)) return core::Result<int>(core::ErrorCode::InvalidArgument, "bind transform must be finite with a non-zero quaternion");
        BoneTransform normalized = bind;
        normalized.rotation = normalized.rotation.Normalized();
        bones_.push_back({name, parent, normalized});
        return (int)bones_.size() - 1;
    }
    int Find(const std::string& name) const { for (size_t i = 0; i < bones_.size(); ++i) if (bones_[i].name == name) return (int)i; return -1; }
    size_t Size() const { return bones_.size(); }
    const Bone& operator[](size_t i) const { return bones_[i]; }
private:
    std::vector<Bone> bones_;
};

struct Pose { std::vector<BoneTransform> local; };

inline Pose BindPose(const Skeleton& s) { Pose p; for (size_t i = 0; i < s.Size(); ++i) p.local.push_back(s[i].bind); return p; }

inline BoneTransform Blend(const BoneTransform& a, const BoneTransform& b, float t) {
    return {anim::Blend(a.position, b.position, t), anim::Blend(a.rotation, b.rotation, t), anim::Blend(a.scale, b.scale, t)};
}
// Per-bone weight (mask) blend: result = a + (b - a) * w * mask[i]. Missing mask entries count as 1.
inline core::Result<Pose> BlendPoses(const Pose& a, const Pose& b, float w, const std::vector<float>* mask = nullptr) {
    if (a.local.size() != b.local.size()) return core::Result<Pose>(core::ErrorCode::InvalidArgument, "pose size mismatch");
    if (!std::isfinite(w)) return core::Result<Pose>(core::ErrorCode::InvalidArgument, "blend weight must be finite");
    if (mask) for (float value : *mask)
        if (!std::isfinite(value)) return core::Result<Pose>(core::ErrorCode::InvalidArgument, "bone mask values must be finite");
    for (const auto& transform : a.local) if (!ValidTransform(transform))
        return core::Result<Pose>(core::ErrorCode::InvalidArgument, "source pose contains an invalid transform");
    for (const auto& transform : b.local) if (!ValidTransform(transform))
        return core::Result<Pose>(core::ErrorCode::InvalidArgument, "target pose contains an invalid transform");
    w = std::min(std::max(w, 0.0f), 1.0f);
    Pose r; r.local.resize(a.local.size());
    for (size_t i = 0; i < a.local.size(); ++i) {
        float m = mask && i < mask->size() ? std::min(std::max((*mask)[i], 0.0f), 1.0f) : 1.0f;
        r.local[i] = Blend(a.local[i], b.local[i], w * m);
    }
    return r;
}

// World transforms via forward kinematics. Returns empty if the pose does not match the skeleton.
inline std::vector<BoneTransform> ComputeWorld(const Skeleton& s, const Pose& p) {
    std::vector<BoneTransform> w;
    if (p.local.size() != s.Size()) return w;
    w.resize(s.Size());
    for (size_t i = 0; i < s.Size(); ++i) {
        const BoneTransform& l = p.local[i]; int par = s[i].parent;
        if (par < 0) { w[i] = l; continue; }
        const BoneTransform& pw = w[(size_t)par];
        Vec3 scaled{l.position.x * pw.scale.x, l.position.y * pw.scale.y, l.position.z * pw.scale.z};
        w[i].position = pw.position + pw.rotation.Rotate(scaled);
        w[i].rotation = (pw.rotation * l.rotation).Normalized();
        w[i].scale = {l.scale.x * pw.scale.x, l.scale.y * pw.scale.y, l.scale.z * pw.scale.z};
    }
    return w;
}

// Two-bone IK on root->mid->end (e.g. hip, knee, ankle). Rotates the root and mid bones so `end` reaches `target`
// (clamped to reach), bending toward `pole`. weight in [0,1] blends from the animated pose. Bone lengths are kept.
// Returns false (pose untouched) when indices are not a parent->child->grandchild chain or inputs are not finite.
inline bool SolveTwoBoneIK(const Skeleton& s, Pose& pose, int root, int mid, int end, const Vec3& target, const Vec3& pole, float weight = 1.0f) {
    auto ok = [&](int i) { return i >= 0 && i < (int)s.Size(); };
    if (!ok(root) || !ok(mid) || !ok(end) || s[(size_t)mid].parent != root || s[(size_t)end].parent != mid) return false;
    if (!core::IsFinite(target) || !core::IsFinite(pole) || !std::isfinite(weight) || pose.local.size() != s.Size()) return false;
    weight = std::min(std::max(weight, 0.0f), 1.0f);
    if (weight == 0.0f) return true;
    auto w = ComputeWorld(s, pose);
    Vec3 pr = w[(size_t)root].position, pm = w[(size_t)mid].position, pe = w[(size_t)end].position;
    float a = (pm - pr).Length(), b = (pe - pm).Length();
    if (a < 1e-6f || b < 1e-6f) return false;
    Vec3 goal = pa::Lerp(pe, target, weight);
    pa::IKResult ik = pa::TwoBoneIK(pr, goal, a, b, pole);
    auto rotateBone = [&](int bone, const Vec3& curDir, const Vec3& newDir) {
        Quat dq = Quat::FromTo(curDir.Normalized(), newDir.Normalized());
        Quat newWorld = (dq * w[(size_t)bone].rotation).Normalized();
        int par = s[(size_t)bone].parent;
        Quat parentRot = par >= 0 ? w[(size_t)par].rotation : Quat{};
        pose.local[(size_t)bone].rotation = (parentRot.Conjugate() * newWorld).Normalized();
        w = ComputeWorld(s, pose);
    };
    rotateBone(root, pm - pr, ik.knee - pr);
    pm = w[(size_t)mid].position; pe = w[(size_t)end].position;
    rotateBone(mid, pe - pm, ik.end - pm);
    return true;
}

}  // namespace ue::anim
