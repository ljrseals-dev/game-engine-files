#pragma once
// Character controller interface, animation state machine with crossfades, and locomotion clips.
#include <functional>
#include <map>
#include <set>
#include "animation/animation.hpp"
#include "eng/components.hpp"

namespace ue::anim {

enum class LocomotionState { Idle, Run, Jump, Land };

class ICharacterController {
public:
    virtual ~ICharacterController() = default;
    virtual void SetMoveInput(float x) = 0;        // -1..1
    virtual void RequestJump() = 0;                // one-shot
    virtual LocomotionState State() const = 0;
    virtual bool Grounded() const = 0;
    virtual Vec3 Velocity() const = 0;
};

// Adapts the existing eng::CharacterComponent (unchanged) to the interface.
class CharacterComponentController : public ICharacterController {
public:
    explicit CharacterComponentController(eng::CharacterComponent& c) : c_(c) {}
    void SetMoveInput(float x) override { c_.inputX = std::isfinite(x) ? std::min(std::max(x, -1.0f), 1.0f) : 0.0f; }
    void RequestJump() override { c_.wantJump = true; }
    LocomotionState State() const override {
        switch (c_.state) { case eng::AnimState::Run: return LocomotionState::Run; case eng::AnimState::Jump: return LocomotionState::Jump; case eng::AnimState::Land: return LocomotionState::Land; default: return LocomotionState::Idle; }
    }
    bool Grounded() const override { return c_.grounded; }
    Vec3 Velocity() const override { return c_.vel; }
private:
    eng::CharacterComponent& c_;
};

struct AnimParams {
    std::map<std::string, float> floats;
    std::map<std::string, bool> bools;
    std::set<std::string> triggers;  // consumed when a transition using them fires
    float Float(const std::string& k) const { auto it = floats.find(k); return it == floats.end() ? 0.0f : it->second; }
    bool Bool(const std::string& k) const { auto it = bools.find(k); return it != bools.end() && it->second; }
    bool Trigger(const std::string& k) const { return triggers.count(k) != 0; }
};

// States play clips; transitions are evaluated in insertion order (state-specific first, then "*" any-state).
// A transition may require an exit time (normalised clip time) and crossfades over `duration` seconds.
// Transitions are only evaluated while not already crossfading, so a fade always completes.
class AnimStateMachine {
public:
    using Condition = std::function<bool(const AnimParams&)>;
    struct Transition { std::string from, to; Condition when; float duration = 0.15f; float exitTime = -1.0f; std::string trigger; };

    core::Status AddState(const std::string& name, AnimationPlayer::Clip clip, float speed = 1.0f) {
        if (name.empty() || name == "*" || !clip) return core::Status(core::ErrorCode::InvalidArgument, "state needs a name and a clip");
        if (states_.count(name)) return core::Status(core::ErrorCode::AlreadyExists, "duplicate state '" + name + "'");
        if (!clip->Validate()) return clip->Validate();
        states_[name] = {std::move(clip), speed};
        if (initial_.empty()) initial_ = name;
        return core::Status::Ok();
    }
    core::Status AddTransition(Transition t) {
        if (t.from != "*" && !states_.count(t.from)) return core::Status(core::ErrorCode::NotFound, "unknown source state '" + t.from + "'");
        if (!states_.count(t.to)) return core::Status(core::ErrorCode::NotFound, "unknown target state '" + t.to + "'");
        if (!(t.duration >= 0) || !std::isfinite(t.duration)) return core::Status(core::ErrorCode::OutOfRange, "bad crossfade duration");
        if (!t.when && t.trigger.empty() && t.exitTime < 0) return core::Status(core::ErrorCode::InvalidArgument, "transition has no condition, trigger or exit time");
        transitions_.push_back(std::move(t));
        return core::Status::Ok();
    }
    core::Status Start(const std::string& state = "") {
        std::string s = state.empty() ? initial_ : state;
        if (!states_.count(s)) return core::Status(core::ErrorCode::NotFound, "unknown state");
        current_ = s; target_.clear(); fade_ = fadeLen_ = 0; Enter(cur_, s); started_ = true; return core::Status::Ok();
    }

    AnimParams params;
    void SetFloat(const std::string& k, float v) { if (std::isfinite(v)) params.floats[k] = v; }
    void SetBool(const std::string& k, bool v) { params.bools[k] = v; }
    void SetTrigger(const std::string& k) { params.triggers.insert(k); }

    void Update(float dt) {
        if (!started_ || !(dt > 0) || !std::isfinite(dt)) return;
        cur_.Update(dt * speedOf(current_), &events_);
        if (!target_.empty()) {
            tgt_.Update(dt * speedOf(target_), &events_);
            fade_ += dt;
            if (fade_ >= fadeLen_) { current_ = target_; cur_ = tgt_; target_.clear(); fade_ = fadeLen_ = 0; }
        } else TryTransitions();
    }
    ClipSample Sample() const {
        if (!started_) return {};
        ClipSample a = cur_.Sample();
        if (target_.empty()) return a;
        return BlendSamples(a, tgt_.Sample(), fadeLen_ > 0 ? fade_ / fadeLen_ : 1.0f);
    }
    std::vector<AnimEvent> TakeEvents() { auto e = std::move(events_); events_.clear(); return e; }
    const std::string& Current() const { return current_; }
    const std::string& Target() const { return target_; }
    bool Blending() const { return !target_.empty(); }
    float BlendProgress() const { return target_.empty() ? 1.0f : (fadeLen_ > 0 ? fade_ / fadeLen_ : 1.0f); }
    float CurrentNormalizedTime() const { return cur_.Normalized(); }

private:
    struct State { AnimationPlayer::Clip clip; float speed; };
    float speedOf(const std::string& s) const { auto it = states_.find(s); return it == states_.end() ? 1.0f : it->second.speed; }
    void Enter(AnimationPlayer& p, const std::string& s) { p.Play(states_.at(s).clip); }
    void TryTransitions() {
        for (int pass = 0; pass < 2; ++pass)
            for (auto& t : transitions_) {
                if ((pass == 0) != (t.from != "*")) continue;
                if (pass == 0 && t.from != current_) continue;
                if (t.to == current_) continue;
                if (t.exitTime >= 0 && cur_.Normalized() < t.exitTime && !cur_.Finished()) continue;
                if (!t.trigger.empty() && !params.Trigger(t.trigger)) continue;
                if (t.when && !t.when(params)) continue;
                if (!t.trigger.empty()) params.triggers.erase(t.trigger);
                target_ = t.to; Enter(tgt_, t.to); fade_ = 0; fadeLen_ = t.duration;
                if (fadeLen_ <= 0) { current_ = target_; cur_ = tgt_; target_.clear(); }
                return;
            }
    }
    std::map<std::string, State> states_;
    std::vector<Transition> transitions_;
    std::string initial_, current_, target_;
    AnimationPlayer cur_, tgt_;
    std::vector<AnimEvent> events_;
    float fade_ = 0, fadeLen_ = 0;
    bool started_ = false;
};

// Procedurally-authored locomotion clips (no art assets needed): channels "bob" (float), "squash" (float, 1 = neutral)
// and events "footstep" in the run cycle.
inline AnimationPlayer::Clip MakeClip(const std::string& name, bool loop, float dur, const std::vector<std::pair<float, float>>& bob, const std::vector<std::pair<float, float>>& squash, const std::vector<float>& footsteps = {}) {
    auto c = std::make_shared<AnimationClip>(); c->name = name; c->loop = loop; c->SetDuration(dur);
    for (auto& k : bob) c->floatTracks["bob"].AddKey(k.first, k.second, Interp::Smooth);
    for (auto& k : squash) c->floatTracks["squash"].AddKey(k.first, k.second, Interp::Smooth);
    for (float f : footsteps) c->AddEvent(f, "footstep");
    return c;
}

// Idle / Run / Jump / Land machine driven by params: "speed" (float), "grounded" (bool), trigger "jump".
inline core::Result<std::shared_ptr<AnimStateMachine>> MakeLocomotionMachine() {
    auto m = std::make_shared<AnimStateMachine>();
    core::Status s;
    s = m->AddState("Idle", MakeClip("Idle", true, 2.0f, {{0, 0}, {1.0f, 0.02f}, {2.0f, 0}}, {{0, 1}, {2.0f, 1}})); if (!s) return s;
    s = m->AddState("Run", MakeClip("Run", true, 0.5f, {{0, 0}, {0.125f, 0.06f}, {0.25f, 0}, {0.375f, 0.06f}, {0.5f, 0}}, {{0, 1}, {0.5f, 1}}, {0.0f, 0.25f}), 1.0f); if (!s) return s;
    s = m->AddState("Jump", MakeClip("Jump", false, 0.4f, {{0, 0}, {0.4f, 0.1f}}, {{0, 0.8f}, {0.2f, 1.2f}, {0.4f, 1.1f}})); if (!s) return s;
    s = m->AddState("Land", MakeClip("Land", false, 0.2f, {{0, -0.05f}, {0.2f, 0}}, {{0, 0.7f}, {0.2f, 1.0f}})); if (!s) return s;
    auto add = [&](const std::string& from, const std::string& to, AnimStateMachine::Condition c, float d, float exit = -1.0f, const std::string& trig = "") {
        AnimStateMachine::Transition t; t.from = from; t.to = to; t.when = std::move(c); t.duration = d; t.exitTime = exit; t.trigger = trig; return m->AddTransition(std::move(t)); };
    if (!(s = add("*", "Jump", nullptr, 0.05f, -1, "jump"))) return s;
    if (!(s = add("Jump", "Land", [](const AnimParams& p) { return p.Bool("grounded"); }, 0.05f))) return s;
    if (!(s = add("Land", "Idle", nullptr, 0.1f, 1.0f))) return s;
    if (!(s = add("Idle", "Run", [](const AnimParams& p) { return p.Float("speed") > 0.5f; }, 0.12f))) return s;
    if (!(s = add("Run", "Idle", [](const AnimParams& p) { return p.Float("speed") <= 0.5f; }, 0.15f))) return s;
    if (!(s = m->Start("Idle"))) return s;
    return m;
}

// Drives a locomotion machine from any ICharacterController each tick.
class CharacterAnimator {
public:
    CharacterAnimator(ICharacterController& c, std::shared_ptr<AnimStateMachine> m) : ctrl_(c), machine_(std::move(m)) {}
    void Update(float dt) {
        bool grounded = ctrl_.Grounded();
        machine_->SetFloat("speed", std::fabs(ctrl_.Velocity().x));
        machine_->SetBool("grounded", grounded);
        if (wasGrounded_ && !grounded) machine_->SetTrigger("jump");
        wasGrounded_ = grounded;
        machine_->Update(dt);
        for (auto& e : machine_->TakeEvents()) if (e.name == "footstep") ++footsteps;
    }
    AnimStateMachine& Machine() { return *machine_; }
    int footsteps = 0;
private:
    ICharacterController& ctrl_;
    std::shared_ptr<AnimStateMachine> machine_;
    bool wasGrounded_ = true;
};

}  // namespace ue::anim
