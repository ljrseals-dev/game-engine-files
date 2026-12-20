#pragma once
// Stable, engine-independent animation interchange model shared with web/animation/animation-bridge.js.
// Values use x/y/z/w slots: vec3 uses xyz, quaternion uses xyzw, scalar uses x.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <set>
#include <vector>
#include "core/result.hpp"

namespace ue::anim::bridge {

enum class ValueType { Scalar, Vec3, Quaternion, Color };
enum class Interpolation { Step, Linear, Smooth };
enum class Property { Position, Rotation, Scale, Opacity, Color, Custom };

struct Value {
    std::array<double, 4> data{{0.0, 0.0, 0.0, 0.0}};
};

struct Keyframe {
    double time = 0.0; // seconds, relative to clip start
    Value value{};
    Interpolation interpolation = Interpolation::Linear;
};

struct Track {
    std::string target;   // stable scene object / actor identifier
    Property property = Property::Position;
    ValueType type = ValueType::Vec3;
    std::string customProperty;
    std::vector<Keyframe> keyframes;
};

struct Clip {
    std::string id;
    std::string name;
    double duration = 0.0;
    double frameRate = 60.0;
    bool loop = false;
    std::vector<Track> tracks;
};

inline bool Finite(const Value& v) {
    for (double x : v.data) if (!std::isfinite(x)) return false;
    return true;
}

inline core::Status Validate(const Clip& clip) {
    std::set<std::string> trackIdentities;
    if (clip.id.empty() || clip.name.empty())
        return {core::ErrorCode::InvalidArgument, "clip id and name are required"};
    if (!std::isfinite(clip.duration) || clip.duration < 0.0 ||
        !std::isfinite(clip.frameRate) || clip.frameRate <= 0.0 || clip.frameRate > 1000.0)
        return {core::ErrorCode::OutOfRange, "clip duration or frameRate is invalid"};
    for (const auto& track : clip.tracks) {
        if (track.property != Property::Position && track.property != Property::Rotation &&
            track.property != Property::Scale && track.property != Property::Opacity &&
            track.property != Property::Color && track.property != Property::Custom)
            return {core::ErrorCode::InvalidArgument, "track property enum is invalid"};
        if (track.type != ValueType::Scalar && track.type != ValueType::Vec3 &&
            track.type != ValueType::Quaternion && track.type != ValueType::Color)
            return {core::ErrorCode::InvalidArgument, "track value type enum is invalid"};
        const std::string identity = track.target + "\x1f" + std::to_string(static_cast<int>(track.property)) + "\x1f" + track.customProperty;
        if (!trackIdentities.insert(identity).second)
            return {core::ErrorCode::AlreadyExists, "duplicate target/property track identifier"};
        if (track.target.empty()) return {core::ErrorCode::InvalidArgument, "track target is required"};
        if (track.property == Property::Custom && track.customProperty.empty())
            return {core::ErrorCode::InvalidArgument, "custom tracks require customProperty"};
        if (track.keyframes.empty()) return {core::ErrorCode::InvalidArgument, "tracks require at least one keyframe"};
        double previous = -1.0;
        for (const auto& key : track.keyframes) {
            if (key.interpolation != Interpolation::Step && key.interpolation != Interpolation::Linear &&
                key.interpolation != Interpolation::Smooth)
                return {core::ErrorCode::InvalidArgument, "keyframe interpolation enum is invalid"};
            if (!std::isfinite(key.time) || key.time < 0.0 || key.time > clip.duration || key.time <= previous)
                return {core::ErrorCode::OutOfRange, "keyframe times must be finite, increasing, and within clip duration"};
            if (!Finite(key.value)) return {core::ErrorCode::InvalidArgument, "keyframe values must be finite"};
            previous = key.time;
        }
    }
    return core::Status::Ok();
}

inline Value Sample(const Track& track, double time) {
    if (track.keyframes.empty()) return {};
    if (!(time > track.keyframes.front().time)) return track.keyframes.front().value;
    if (time >= track.keyframes.back().time) return track.keyframes.back().value;
    auto next = std::upper_bound(track.keyframes.begin(), track.keyframes.end(), time,
        [](double t, const Keyframe& key) { return t < key.time; });
    const auto& b = *next;
    const auto& a = *(next - 1);
    if (a.interpolation == Interpolation::Step) return a.value;
    double u = (time - a.time) / (b.time - a.time);
    if (a.interpolation == Interpolation::Smooth) u = u * u * (3.0 - 2.0 * u);
    Value out;
    for (std::size_t i = 0; i < out.data.size(); ++i)
        out.data[i] = a.value.data[i] + (b.value.data[i] - a.value.data[i]) * u;
    if (track.type == ValueType::Quaternion) {
        double n = 0.0;
        for (double x : out.data) n += x * x;
        if (n > 0.0) { n = std::sqrt(n); for (double& x : out.data) x /= n; }
    }
    return out;
}

} // namespace ue::anim::bridge
