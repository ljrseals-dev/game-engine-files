#pragma once
// Explicit, validated source-to-destination skeleton retargeting.
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "animation/skeletal_model.hpp"

namespace ue::anim {

struct BoneRetarget {
    std::string sourceBone;
    std::string destinationBone;
    float translationScale = 1.0f;
};

class RetargetMap {
public:
    core::Status Add(const Skeleton& source, const Skeleton& destination, BoneRetarget mapping) {
        const int src = source.Find(mapping.sourceBone);
        const int dst = destination.Find(mapping.destinationBone);
        if (src < 0 || dst < 0)
            return {core::ErrorCode::NotFound, "retarget mapping references an unknown source or destination bone"};
        if (!std::isfinite(mapping.translationScale) || mapping.translationScale <= 0.0f)
            return {core::ErrorCode::InvalidArgument, "retarget translation scale must be finite and positive"};
        if (sourceToDestination_.count(src) || destinationBones_.count(dst))
            return {core::ErrorCode::AlreadyExists, "retarget mappings must be one-to-one"};
        sourceToDestination_[src] = {dst, mapping.translationScale};
        destinationBones_.insert(dst);
        return core::Status::Ok();
    }

    core::Status Validate(const Skeleton& source, const Skeleton& destination) const {
        if (sourceToDestination_.empty())
            return {core::ErrorCode::InvalidState, "retarget map requires at least one bone mapping"};
        for (const auto& entry : sourceToDestination_) {
            if (entry.first < 0 || entry.first >= static_cast<int>(source.Size()) ||
                entry.second.first < 0 || entry.second.first >= static_cast<int>(destination.Size()) ||
                !std::isfinite(entry.second.second) || entry.second.second <= 0.0f)
                return {core::ErrorCode::InvalidArgument, "retarget map contains an invalid bone index or scale"};
        }
        return core::Status::Ok();
    }

    core::Result<Pose> Apply(const Skeleton& source, const Pose& sourcePose,
                             const Skeleton& destination) const {
        const auto mapStatus = Validate(source, destination);
        if (!mapStatus) return core::Result<Pose>(mapStatus);
        if (sourcePose.local.size() != source.Size())
            return core::Result<Pose>(core::ErrorCode::InvalidArgument, "source pose does not match source skeleton");
        for (const auto& transform : sourcePose.local)
            if (!ValidTransform(transform))
                return core::Result<Pose>(core::ErrorCode::InvalidArgument, "source pose contains an invalid transform");

        Pose output = BindPose(destination);
        for (const auto& entry : sourceToDestination_) {
            const int si = entry.first, di = entry.second.first;
            const float translationScale = entry.second.second;
            const auto& sourceBind = source[static_cast<size_t>(si)].bind;
            const auto& destinationBind = destination[static_cast<size_t>(di)].bind;
            const auto& animated = sourcePose.local[static_cast<size_t>(si)];
            const Vec3 delta = animated.position - sourceBind.position;
            auto& target = output.local[static_cast<size_t>(di)];
            target.position = destinationBind.position + delta * translationScale;
            const Quat rotationDelta = (sourceBind.rotation.Conjugate() * animated.rotation).Normalized();
            target.rotation = (destinationBind.rotation * rotationDelta).Normalized();
            auto ratio = [](float value, float bind) { return std::fabs(bind) > 1e-8f ? value / bind : 1.0f; };
            target.scale = {destinationBind.scale.x * ratio(animated.scale.x, sourceBind.scale.x),
                            destinationBind.scale.y * ratio(animated.scale.y, sourceBind.scale.y),
                            destinationBind.scale.z * ratio(animated.scale.z, sourceBind.scale.z)};
            if (!ValidTransform(target))
                return core::Result<Pose>(core::ErrorCode::InvalidArgument, "retargeted destination transform is invalid");
        }
        return output;
    }

    size_t Size() const { return sourceToDestination_.size(); }
private:
    std::map<int, std::pair<int, float>> sourceToDestination_;
    std::set<int> destinationBones_;
};

} // namespace ue::anim
