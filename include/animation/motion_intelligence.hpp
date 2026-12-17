#pragma once
// Deterministic, model-free motion features and nearest-neighbour motion matching.
// C++17 / standard-library only. This is an additive subsystem: it does not replace
// AnimationPlayer, the skeletal model, procedural controllers, or the physics clock.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace ue::anim::motion {

struct Vec3 {
    double x = 0.0, y = 0.0, z = 0.0;
};
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
inline Vec3 operator*(Vec3 a, double s) { return {a.x*s, a.y*s, a.z*s}; }
inline double Dot(Vec3 a, Vec3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline double Length(Vec3 a) { return std::sqrt(Dot(a,a)); }
inline bool Finite(Vec3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
inline Vec3 Normalize(Vec3 v) {
    const double n = Length(v);
    return n > 1e-12 && std::isfinite(n) ? v*(1.0/n) : Vec3{};
}

struct JointPose {
    std::string name;
    Vec3 position; // model-space position
    Vec3 velocity;
};
struct Pose {
    Vec3 rootPosition;
    Vec3 rootVelocity;
    Vec3 facing{0.0, 0.0, 1.0};
    std::vector<JointPose> joints;
};
struct TrajectoryPoint {
    double time = 0.0;
    Vec3 position; // world-space prediction relative to the pose root
    Vec3 velocity;
};
struct MotionFeatures {
    std::vector<double> pose;
    std::vector<double> velocity;
    std::vector<double> trajectory;
    Vec3 direction;
    double speed = 0.0;
};
struct FeatureWeights {
    double pose = 1.0;
    double velocity = 0.65;
    double trajectory = 0.8;
    double direction = 0.35;
    double speed = 0.25;
};
struct MotionQuery {
    MotionFeatures features;
    std::size_t limit = 1;
};
struct MotionMatch {
    std::string id;
    std::string action;
    double distance = 0.0;
    double similarity = 0.0;
};

inline bool ExtractFeatures(const Pose& pose,
                            const std::vector<TrajectoryPoint>& trajectory,
                            MotionFeatures& out) {
    if (!Finite(pose.rootPosition) || !Finite(pose.rootVelocity) || !Finite(pose.facing))
        return false;
    std::vector<JointPose> joints = pose.joints;
    std::sort(joints.begin(), joints.end(), [](const JointPose& a, const JointPose& b) {
        return a.name < b.name;
    });
    for (std::size_t i=0; i<joints.size(); ++i) {
        if (joints[i].name.empty() || !Finite(joints[i].position) || !Finite(joints[i].velocity))
            return false;
        if (i && joints[i-1].name == joints[i].name) return false;
    }
    double previous = -1.0;
    MotionFeatures next;
    next.direction = Normalize(pose.facing);
    next.speed = Length(pose.rootVelocity);
    next.velocity = {pose.rootVelocity.x, pose.rootVelocity.y, pose.rootVelocity.z};
    for (const auto& joint : joints) {
        const Vec3 relative = joint.position - pose.rootPosition;
        next.pose.insert(next.pose.end(), {relative.x, relative.y, relative.z});
        next.velocity.insert(next.velocity.end(), {joint.velocity.x, joint.velocity.y, joint.velocity.z});
    }
    for (const auto& point : trajectory) {
        if (!std::isfinite(point.time) || point.time < 0.0 || point.time <= previous ||
            !Finite(point.position) || !Finite(point.velocity)) return false;
        previous = point.time;
        const Vec3 relative = point.position - pose.rootPosition;
        next.trajectory.insert(next.trajectory.end(),
            {point.time, relative.x, relative.y, relative.z,
             point.velocity.x, point.velocity.y, point.velocity.z});
    }
    out = std::move(next);
    return true;
}

inline double VectorDistance(const std::vector<double>& a, const std::vector<double>& b) {
    if (a.size() != b.size()) return std::numeric_limits<double>::infinity();
    if (a.empty()) return 0.0;
    double sum = 0.0;
    for (std::size_t i=0; i<a.size(); ++i) {
        if (!std::isfinite(a[i]) || !std::isfinite(b[i]))
            return std::numeric_limits<double>::infinity();
        const double d = a[i]-b[i];
        sum += d*d;
    }
    return std::sqrt(sum/static_cast<double>(a.size()));
}
inline double Similarity(const MotionFeatures& a, const MotionFeatures& b,
                         const FeatureWeights& w = {}) {
    const double total = w.pose+w.velocity+w.trajectory+w.direction+w.speed;
    if (!(w.pose >= 0.0) || !(w.velocity >= 0.0) || !(w.trajectory >= 0.0) ||
        !(w.direction >= 0.0) || !(w.speed >= 0.0) ||
        !std::isfinite(w.pose) || !std::isfinite(w.velocity) || !std::isfinite(w.trajectory) ||
        !std::isfinite(w.direction) || !std::isfinite(w.speed) ||
        !(total > 0.0) || !std::isfinite(total))
        return std::numeric_limits<double>::infinity();
    const double pose = VectorDistance(a.pose,b.pose);
    const double velocity = VectorDistance(a.velocity,b.velocity);
    const double trajectory = VectorDistance(a.trajectory,b.trajectory);
    if (!std::isfinite(pose) || !std::isfinite(velocity) || !std::isfinite(trajectory) ||
        !Finite(a.direction) || !Finite(b.direction) ||
        !std::isfinite(a.speed) || !std::isfinite(b.speed))
        return std::numeric_limits<double>::infinity();
    const double direction = 1.0-std::max(-1.0,std::min(1.0,Dot(Normalize(a.direction),Normalize(b.direction))));
    const double speed = std::fabs(a.speed-b.speed);
    return (w.pose*pose+w.velocity*velocity+w.trajectory*trajectory+
            w.direction*direction+w.speed*speed)/total;
}

struct MotionSample {
    std::string id;
    std::string action;
    MotionFeatures features;
};
inline bool ValidFeatures(const MotionFeatures& features) {
    const auto finiteValues = [](const std::vector<double>& values) {
        return std::all_of(values.begin(), values.end(), [](double value) { return std::isfinite(value); });
    };
    return finiteValues(features.pose) && finiteValues(features.velocity) &&
           finiteValues(features.trajectory) && Finite(features.direction) &&
           std::isfinite(features.speed) && features.speed >= 0.0;
}

class MotionDatabase {
public:
    bool Add(MotionSample sample) {
        if (sample.id.empty() || sample.action.empty() || !ValidFeatures(sample.features) ||
            Find(sample.id) != samples_.end())
            return false;
        samples_.push_back(std::move(sample));
        return true;
    }
    std::size_t Size() const { return samples_.size(); }
    const std::vector<MotionSample>& Samples() const { return samples_; }
    std::vector<MotionMatch> Query(const MotionFeatures& query, std::size_t limit = 1,
                                   const FeatureWeights& weights = {}) const {
        std::vector<MotionMatch> matches;
        if (limit == 0) return matches;
        for (const auto& sample : samples_) {
            const double d = Similarity(query, sample.features, weights);
            if (std::isfinite(d)) matches.push_back({sample.id,sample.action,d,1.0/(1.0+d)});
        }
        std::sort(matches.begin(), matches.end(), [](const MotionMatch& a, const MotionMatch& b) {
            return a.distance != b.distance ? a.distance < b.distance : a.id < b.id;
        });
        if (matches.size() > limit) matches.resize(limit);
        return matches;
    }
private:
    auto Find(const std::string& id) const -> std::vector<MotionSample>::const_iterator {
        return std::find_if(samples_.begin(), samples_.end(),
            [&](const MotionSample& sample) { return sample.id == id; });
    }
    std::vector<MotionSample> samples_;
};

// Learn transition frequencies from authored label sequences; prediction is deterministic.
class TransitionModel {
public:
    bool AddSequence(const std::vector<std::string>& actions) {
        if (actions.empty()) return false;
        for (const auto& action : actions) if (action.empty()) return false;
        for (std::size_t i=1; i<actions.size(); ++i) ++counts_[{actions[i-1],actions[i]}];
        return true;
    }
    std::string PredictNext(const std::string& current) const {
        std::string best;
        std::size_t count = 0;
        for (const auto& entry : counts_) {
            if (entry.first.first == current &&
                (entry.second > count || (entry.second == count && (best.empty() || entry.first.second < best)))) {
                best = entry.first.second; count = entry.second;
            }
        }
        return best;
    }
private:
    std::map<std::pair<std::string,std::string>,std::size_t> counts_;
};

inline double ContinuityScore(const Pose& end, const Pose& start,
                              double positionScale = 1.0, double velocityScale = 0.5) {
    if (!Finite(end.rootPosition) || !Finite(start.rootPosition) ||
        !Finite(end.rootVelocity) || !Finite(start.rootVelocity) ||
        !(positionScale >= 0.0) || !(velocityScale >= 0.0))
        return std::numeric_limits<double>::infinity();
    return positionScale*Length(end.rootPosition-start.rootPosition) +
           velocityScale*Length(end.rootVelocity-start.rootVelocity);
}

} // namespace ue::anim::motion
