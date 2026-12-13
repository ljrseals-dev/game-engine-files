#pragma once
// Application hosts.
//  * HeadlessHost  : no window, no real time. Steps the engine deterministically, optionally rendering frames
//                    to a Canvas / animated GIF. Used by tests, CI and offline rendering. IMPLEMENTED + TESTED.
//  * IPlatformHost : interface a future windowing backend (SDL, Win32, ...) would implement. The engine ships no
//                    implementation; RunInteractive() is the loop such a backend would use and is exercised in
//                    tests with a scripted mock host.
#include <functional>
#include <string>
#include <vector>
#include "eng/engine.hpp"
#include "input/input.hpp"
#include "runtime/engine.hpp"

namespace ue::runtime {

class HeadlessHost {
public:
    using FrameFn = std::function<void(int frameIndex)>;
    using OverlayFn = std::function<void(eng::Canvas&, eng::World&)>;

    // Initialize + Start in one call. `app` may be null.
    core::Status Init(const core::EngineConfig& cfg = {}, IApplication* app = nullptr) {
        input_.Reset();
        core::Status s = engine_.Initialize(cfg, app);
        if (!s) return s;
        return engine_.Start();
    }
    // Runs exactly `n` fixed steps (no wall clock). Each step: input.BeginStep(), then Engine::FixedUpdate().
    // Stops early (returning Ok) if a component/task called RequestShutdown(); stops with an error if the engine fails.
    core::Status RunSteps(std::uint64_t n) {
        for (std::uint64_t i = 0; i < n; ++i) {
            if (engine_.StopRequested()) break;
            input_.BeginStep();
            core::Status s = engine_.FixedUpdate();
            if (!s) return s;
        }
        return core::Status::Ok();
    }
    // Frame loop for offline rendering: `stepsPerFrame` steps, then onFrame(frame).
    core::Status RunFrames(int frames, int stepsPerFrame, const FrameFn& onFrame = {}) {
        if (frames < 0 || stepsPerFrame < 1) return core::Status(core::ErrorCode::InvalidArgument, "frames >= 0 and stepsPerFrame >= 1 required");
        for (int f = 0; f < frames; ++f) {
            core::Status s = RunSteps((std::uint64_t)stepsPerFrame);
            if (!s) return s;
            if (onFrame) onFrame(f);
            if (engine_.StopRequested()) break;
        }
        return core::Status::Ok();
    }
    // Draws the world's views into `cv` (clears first).
    void RenderTo(eng::Canvas& cv, const std::vector<eng::View>& views, const OverlayFn& overlay = {}) {
        cv.ResetClip();
        cv.Clear(eng::col::Bg());
        engine_.GetWorld().Draw(cv, views);
        if (overlay) overlay(cv, engine_.GetWorld());
    }
    // Simulates and records an animated GIF through the engine (so lifecycle, input and scheduler all apply).
    core::Status RecordGif(int width, int height, int frames, int stepsPerFrame, int delayCs, const std::vector<eng::View>& views,
                           const std::string& path, const OverlayFn& overlay = {}) {
        if (width < 1 || height < 1 || width > 65535 || height > 65535) return core::Status(core::ErrorCode::InvalidArgument, "bad GIF size");
        if (delayCs < 0 || delayCs > 65535) return core::Status(core::ErrorCode::InvalidArgument, "bad GIF delay");
        eng::Canvas cv(width, height);
        eng::GifEncoder gif;
        gif.Begin(width, height);
        core::Status s = RunFrames(frames, stepsPerFrame, [&](int) { RenderTo(cv, views, overlay); gif.AddFrame(cv.Data(), delayCs); });
        if (!s) return s;
        gif.End();
        if (!gif.WriteFile(path)) return core::Status(core::ErrorCode::IoError, "cannot write '" + path + "'");
        return core::Status::Ok();
    }
    core::Status Shutdown() { return engine_.Shutdown(); }

    Engine& GetEngine() { return engine_; }
    input::InputSystem& Input() { return input_; }

private:
    Engine engine_;
    input::InputSystem input_;
};

// Optional interactive host. NOT IMPLEMENTED by the engine: no native windowing is provided.
class IPlatformHost {
public:
    virtual ~IPlatformHost() = default;
    virtual core::Status Open(int width, int height, const std::string& title) = 0;
    virtual void PumpEvents(input::InputSystem& input) = 0;  // translate OS events into InputSystem::Inject()
    virtual void Present(const std::uint8_t* rgb, int width, int height) = 0;
    virtual bool ShouldClose() const = 0;
    virtual void Close() = 0;
};

// Real-time loop for an IPlatformHost: pump events -> Engine::Update(real dt) -> render -> present.
// Input is latched once per rendered frame (InputSystem::BeginStep); HeadlessHost latches it per fixed step.
// Runs until the host asks to close, the engine requests shutdown, an error occurs, or maxFrames frames ran
// (maxFrames < 0 = unlimited). Always shuts the engine down on exit.
inline core::Status RunInteractive(Engine& engine, IPlatformHost& host, input::InputSystem& input, core::IClock& clock,
                                   const std::vector<eng::View>& views, int width, int height, long maxFrames = -1) {
    core::Status s = host.Open(width, height, "Unrealistic Engine");
    if (!s) return s;
    eng::Canvas cv(width, height);
    double last = clock.Now();
    core::Status result;
    for (long frame = 0; maxFrames < 0 || frame < maxFrames; ++frame) {
        if (host.ShouldClose() || engine.StopRequested()) break;
        host.PumpEvents(input);
        double now = clock.Now(), dt = now - last;
        last = now;
        // Input edges (pressed/released) are latched once per rendered frame in this loop.
        input.BeginStep();
        engine.Update(dt);
        if (engine.State() == EngineState::Error) { result = core::Status(engine.LastError().code, engine.LastError().message); break; }
        cv.ResetClip(); cv.Clear(eng::col::Bg());
        engine.GetWorld().Draw(cv, views);
        engine.Render();
        host.Present(cv.Data(), width, height);
    }
    host.Close();
    core::Status sd = engine.Shutdown();
    return result.ok() ? sd : result;
}

}  // namespace ue::runtime
