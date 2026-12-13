#pragma once
// Blendable procedural motion layers applied on top of a base pose, plus secondary-motion helpers.
#include <memory>
#include <vector>
#include "animation/skeletal_model.hpp"
#include "pa/pa.hpp"

namespace ue::anim {

class ProceduralLayer {
public:
    virtual ~ProceduralLayer() = default;
    virtual void Update(float dt) = 0;
    // Adds this layer's motion to `pose`, scaled by `weight` in [0,1].
    virtual void Apply(const Skeleton& s, Pose& pose, float weight) const = 0;
};

// Idle breathing: scales a chest bone along Y using pa::Breathing.
class BreathingLayer : public ProceduralLayer {
public:
    std::string bone = "chest"; float rate = 0.25f, depth = 0.03f; std::uint32_t seed = 0;
    void Update(float dt) override { t_ += dt; }
    void Apply(const Skeleton& s, Pose& pose, float weight) const override {
        int i = s.Find(bone); if (i < 0 || pose.local.size() != s.Size()) return;
        pose.local[(size_t)i].scale.y += pa::Breathing(t_, rate, depth, seed) * weight;
    }
private:
    float t_ = 0;
};

// Procedural sway: low-frequency noise rotation about Z (hair, foliage, idle weight shift).
class SwayLayer : public ProceduralLayer {
public:
    std::string bone = "chest"; float amplitude = 0.08f, frequency = 0.7f; std::uint32_t seed = 1;
    void Update(float dt) override { t_ += dt; }
    void Apply(const Skeleton& s, Pose& pose, float weight) const override {
        int i = s.Find(bone); if (i < 0 || pose.local.size() != s.Size()) return;
        float ang = pa::Fbm1D(t_ * frequency, 3, seed) * amplitude * weight;
        pose.local[(size_t)i].rotation = (Quat::FromAxisAngle({0, 0, 1}, ang) * pose.local[(size_t)i].rotation).Normalized();
    }
private:
    float t_ = 0;
};

// Secondary motion: a bone that lags behind its driver and overshoots (spring follow-through).
// Feed the driver's world position every frame with SetDriver(); the bone's local position is displaced opposite to
// the lag, scaled by `gain`.
class SpringFollowLayer : public ProceduralLayer {
public:
    std::string bone = "tip"; float gain = 1.0f;
    SpringFollowLayer() { spring_.SetDamping(120.0f, 0.3f); }
    void SetStiffness(float k, float zeta) { spring_.SetDamping(std::max(k, 1.0f), std::min(std::max(zeta, 0.05f), 2.0f)); }
    void SetDriver(const Vec3& p) { if (!core::IsFinite(p)) return; if (!init_) { spring_.x = p; init_ = true; } driver_ = p; }
    void Update(float dt) override { if (init_ && dt > 0 && std::isfinite(dt)) spring_.Step(driver_, dt); }
    Vec3 Lag() const { return init_ ? spring_.x - driver_ : Vec3{}; }
    void Apply(const Skeleton& s, Pose& pose, float weight) const override {
        int i = s.Find(bone); if (i < 0 || pose.local.size() != s.Size()) return;
        pose.local[(size_t)i].position += Lag() * (-gain * weight);
    }
private:
    pa::Spring<Vec3> spring_; Vec3 driver_; bool init_ = false;
};

// Ordered stack of layers with per-layer weights; Evaluate() = base pose + all layers.
class ProceduralStack {
public:
    void Add(std::shared_ptr<ProceduralLayer> layer, float weight = 1.0f) { if (layer) layers_.push_back({std::move(layer), std::min(std::max(std::isfinite(weight) ? weight : 0.0f, 0.0f), 1.0f)}); }
    size_t Size() const { return layers_.size(); }
    bool SetWeight(size_t i, float w) { if (i >= layers_.size() || !std::isfinite(w)) return false; layers_[i].weight = std::min(std::max(w, 0.0f), 1.0f); return true; }
    void Update(float dt) { for (auto& l : layers_) l.layer->Update(dt); }
    Pose Evaluate(const Skeleton& s, const Pose& base, float masterWeight = 1.0f) const {
        Pose p = base; masterWeight = std::min(std::max(std::isfinite(masterWeight) ? masterWeight : 0.0f, 0.0f), 1.0f);
        for (auto& l : layers_) l.layer->Apply(s, p, l.weight * masterWeight);
        return p;
    }
private:
    struct Entry { std::shared_ptr<ProceduralLayer> layer; float weight; };
    std::vector<Entry> layers_;
};

}  // namespace ue::anim
