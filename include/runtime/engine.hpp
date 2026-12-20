#pragma once
// Engine: owns the World, drives it with a fixed timestep, enforces the lifecycle state machine and
// turns hook failures / exceptions into an Error state instead of undefined behaviour.
#include <algorithm>
#include <cstdint>
#include <exception>
#include <string>
#include "core/configuration.hpp"
#include "core/logging.hpp"
#include "core/math.hpp"
#include "core/result.hpp"
#include "core/time.hpp"
#include "core/types.hpp"
#include "eng/core.hpp"
#include "runtime/lifecycle.hpp"
#include "runtime/scheduler.hpp"

namespace ue::runtime {

class Engine;

// Application hooks. Every hook is optional. Hooks returning Status may fail the engine (-> Error state).
class IApplication {
public:
    virtual ~IApplication() = default;
    virtual core::Status OnInitialize(Engine&) { return core::Status::Ok(); }
    virtual core::Status OnStart(Engine&) { return core::Status::Ok(); }
    virtual void OnUpdate(Engine&, double /*realDt*/) {}                      // once per Update(), variable rate
    virtual core::Status OnFixedUpdate(Engine&, double /*fixedDt*/) { return core::Status::Ok(); }  // before each World::Step
    virtual void OnRender(Engine&, double /*alpha*/) {}                      // Render(), alpha = step interpolation
    virtual core::Status OnShutdown(Engine&) { return core::Status::Ok(); }
};

class Engine {
public:
    Engine() = default;
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;
    ~Engine() { if (state_ != EngineState::Uninitialized && state_ != EngineState::Stopped) Shutdown(); }

    // Uninitialized|Stopped -> Initializing. Validates config, seeds the RNG, runs IApplication::OnInitialize.
    core::Status Initialize(const core::EngineConfig& cfg = {}, IApplication* app = nullptr) {
        if (state_ != EngineState::Uninitialized && state_ != EngineState::Stopped) return Bad("Initialize");
        core::Status v = cfg.Validate();
        if (!v) return v;  // state unchanged: nothing was started
        cfg_ = cfg; app_ = app;
        stepper_.fixedDt = cfg.fixedDt; stepper_.maxCatchUpSteps = cfg.maxCatchUpSteps; stepper_.maxFrameTime = cfg.maxFrameTime;
        stepper_.Reset();
        world_.Clear();
        world_.fixedDt = (float)cfg.fixedDt;
        world_.maxSubSteps = cfg.maxCatchUpSteps;
        scheduler_.Clear();
        rng_.Seed(cfg.seed);
        steps_ = 0; stopRequested_ = false; lastError_ = core::Error{};
        state_ = EngineState::Initializing;
        if (app_) { core::Status s = Guard([&] { return app_->OnInitialize(*this); }); if (!s) return Fail(s); }
        return core::Status::Ok();
    }
    // Initializing -> Running.
    core::Status Start() {
        if (state_ != EngineState::Initializing) return Bad("Start");
        state_ = EngineState::Running;
        if (app_) { core::Status s = Guard([&] { return app_->OnStart(*this); }); if (!s) return Fail(s); }
        return core::Status::Ok();
    }
    core::Status Pause() { if (state_ != EngineState::Running) return Bad("Pause"); state_ = EngineState::Paused; return core::Status::Ok(); }
    core::Status Resume() { if (state_ != EngineState::Paused) return Bad("Resume"); state_ = EngineState::Running; return core::Status::Ok(); }

    // Variable-rate frame: runs OnUpdate once, then as many fixed steps as the accumulator allows (bounded by
    // maxCatchUpSteps). While Paused nothing is simulated and no time accumulates (no burst on Resume).
    // Returns the number of fixed steps executed (0 when not Running).
    int Update(double realDt) {
        if (state_ != EngineState::Running || !std::isfinite(realDt) || realDt <= 0.0) return 0;
        if (app_) { core::Status s = Guard([&] { app_->OnUpdate(*this, realDt); return core::Status::Ok(); }); if (!s) { Fail(s); return 0; } }
        int n = stepper_.Advance(realDt), done = 0;
        for (int i = 0; i < n && state_ == EngineState::Running; ++i) { if (!FixedUpdate()) break; ++done; }
        return done;
    }
    // One fixed step: due scheduler tasks -> OnFixedUpdate -> World::Step. Only valid while Running.
    core::Status FixedUpdate() {
        if (state_ != EngineState::Running) return Bad("FixedUpdate");
        if (inStep_) return core::Status(core::ErrorCode::InvalidState, "FixedUpdate is not re-entrant");
        inStep_ = true;
        core::Status s = Guard([&] {
            scheduler_.RunDue((double)steps_ * cfg_.fixedDt);
            if (app_) { core::Status a = app_->OnFixedUpdate(*this, cfg_.fixedDt); if (!a) return a; }
            world_.Step();
            return core::Status::Ok();
        });
        inStep_ = false;
        if (!s) return Fail(s);
        ++steps_;
        return core::Status::Ok();
    }
    // Allowed while Running or Paused (a paused editor still redraws).
    core::Status Render() {
        if (state_ != EngineState::Running && state_ != EngineState::Paused) return Bad("Render");
        if (!app_) return core::Status::Ok();
        core::Status s = Guard([&] { app_->OnRender(*this, stepper_.Alpha()); return core::Status::Ok(); });
        return s ? s : Fail(s);
    }
    // Orderly shutdown: OnShutdown, EndPlay for every component, pending tasks dropped. Idempotent for
    // Uninitialized/Stopped. Always ends Stopped; a failure in OnShutdown is still reported to the caller.
    core::Status Shutdown() {
        if (state_ == EngineState::Uninitialized || state_ == EngineState::Stopped) return core::Status::Ok();
        if (inStep_ || world_.IsStepping()) return core::Status(core::ErrorCode::InvalidState, "cannot shut down from inside a step; use RequestShutdown()");
        state_ = EngineState::Stopping;
        core::Status result;
        if (app_) { core::Status s = Guard([&] { return app_->OnShutdown(*this); }); if (!s) { result = s; lastError_ = s.error(); } }
        core::Status c = Guard([&] { world_.Clear(); return core::Status::Ok(); });
        if (!c && result.ok()) { result = c; lastError_ = c.error(); }
        scheduler_.Clear();
        state_ = EngineState::Stopped;
        return result;
    }
    // Safe from inside components/tasks: the host loop polls StopRequested() and calls Shutdown().
    void RequestShutdown() { stopRequested_ = true; }
    bool StopRequested() const { return stopRequested_; }

    EngineState State() const { return state_; }
    const core::Error& LastError() const { return lastError_; }
    eng::World& GetWorld() { return world_; }
    const eng::World& GetWorld() const { return world_; }
    Scheduler& GetScheduler() { return scheduler_; }
    core::Rng& Random() { return rng_; }
    const core::EngineConfig& Config() const { return cfg_; }
    const core::FixedStepper& Stepper() const { return stepper_; }
    std::uint64_t StepCount() const { return steps_; }
    double SimTime() const { return (double)steps_ * cfg_.fixedDt; }

    // Deterministic fingerprint of the simulation: step count, every actor's id/name/transform, and each
    // component's StateHash(). Equal seeds + equal inputs must give equal fingerprints.
    std::uint64_t StateHash() const {
        core::Hasher h;
        h.Value(steps_);
        for (const eng::Actor* a : world_.Actors()) {
            h.Value(a->Id());
            h.Bytes(a->name.data(), a->name.size());
            h.Value(a->transform.position); h.Value(a->transform.rotation); h.Value(a->transform.scale);
            for (const eng::Component* c : a->Components()) h.Value(c->StateHash());
        }
        return h.Digest();
    }

private:
    core::Status Bad(const char* op) const {
        return core::Status(core::ErrorCode::InvalidState, std::string(op) + " is not valid in state " + ToString(state_));
    }
    core::Status Fail(const core::Status& s) {
        lastError_ = s.error();
        state_ = EngineState::Error;
        core::GlobalLogger().Error("engine", s.ToString());
        return s;
    }
    template <class F>
    core::Status Guard(F&& f) {
        try { return f(); }
        catch (const std::exception& e) { return core::Status(core::ErrorCode::Internal, std::string("exception: ") + e.what()); }
        catch (...) { return core::Status(core::ErrorCode::Internal, "unknown exception"); }
    }

    core::EngineConfig cfg_;
    core::FixedStepper stepper_;
    core::Rng rng_;
    eng::World world_;
    Scheduler scheduler_;
    IApplication* app_ = nullptr;
    EngineState state_ = EngineState::Uninitialized;
    core::Error lastError_;
    std::uint64_t steps_ = 0;
    bool stopRequested_ = false, inStep_ = false;
};

}  // namespace ue::runtime
