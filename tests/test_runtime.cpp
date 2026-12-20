// Runtime: lifecycle transitions, pause/resume, fixed-step accuracy, safe shutdown, scheduler, headless + interactive hosts.
#include <stdexcept>
#include "test_util.hpp"
#include "eng/eng.hpp"
#include "runtime/application.hpp"
#include "runtime/engine.hpp"
using namespace ue;
using namespace ue::runtime;
using ue::core::ErrorCode;

struct Counter : eng::Component {
    int ticks = 0, begins = 0, ends = 0;
    void BeginPlay() override { ++begins; }
    void Tick(float) override { ++ticks; }
    void EndPlay() override { ++ends; }
};
struct Thrower : eng::Component { void Tick(float) override { throw std::runtime_error("boom"); } };
struct EndCounter : eng::Component { int* p = nullptr; void EndPlay() override { if (p) ++*p; } };

struct App : IApplication {
    int inits = 0, starts = 0, updates = 0, fixeds = 0, renders = 0, shutdowns = 0;
    double lastRealDt = 0.0;
    bool failInit = false, failFixedAt = false, failShutdown = false;
    std::vector<std::string> order;
    core::Status OnInitialize(Engine&) override { ++inits; order.push_back("init"); return failInit ? core::Status(ErrorCode::Internal, "init failed") : core::Status::Ok(); }
    core::Status OnStart(Engine&) override { ++starts; order.push_back("start"); return core::Status::Ok(); }
    void OnUpdate(Engine&, double realDt) override { ++updates; lastRealDt = realDt; }
    core::Status OnFixedUpdate(Engine&, double) override { ++fixeds; return failFixedAt && fixeds == 3 ? core::Status(ErrorCode::Internal, "fixed failed") : core::Status::Ok(); }
    void OnRender(Engine&, double) override { ++renders; }
    core::Status OnShutdown(Engine&) override { ++shutdowns; order.push_back("shutdown"); return failShutdown ? core::Status(ErrorCode::Internal, "shutdown failed") : core::Status::Ok(); }
};

int main() {
    core::GlobalLogger().SetLevel(core::LogLevel::Off);  // expected errors below are not noise

    // Transition table
    {
        using S = EngineState;
        CHECK(CanTransition(S::Uninitialized, S::Initializing) && !CanTransition(S::Uninitialized, S::Running));
        CHECK(CanTransition(S::Running, S::Paused) && CanTransition(S::Paused, S::Running) && !CanTransition(S::Stopped, S::Running));
        CHECK(CanTransition(S::Error, S::Stopping) && !CanTransition(S::Error, S::Running) && CanTransition(S::Stopped, S::Initializing));
        CHECK(std::string(ToString(S::Paused)) == "Paused" && std::string(ToString(S::Error)) == "Error");
    }
    // Full legal lifecycle, hook order, invalid operations rejected without changing state
    {
        Engine e; App app;
        CHECK(e.State() == EngineState::Uninitialized);
        CHECK(!e.Start() && !e.Pause() && !e.Resume() && !e.FixedUpdate() && !e.Render() && e.Update(1.0) == 0);
        CHECK(e.State() == EngineState::Uninitialized);
        CHECK(e.Shutdown().ok() && e.State() == EngineState::Uninitialized);  // nothing to shut down
        CHECK(e.Initialize({}, &app).ok() && e.State() == EngineState::Initializing);
        CHECK(!e.Initialize({}, &app) && !e.Pause() && !e.FixedUpdate() && e.Update(1.0) == 0);
        CHECK(e.Start().ok() && e.State() == EngineState::Running && !e.Start());
        CHECK(e.Pause().ok() && e.State() == EngineState::Paused && !e.Pause() && !e.FixedUpdate());
        CHECK(e.Render().ok() && app.renders == 1);  // paused editors still redraw
        CHECK(e.Resume().ok() && e.State() == EngineState::Running && !e.Resume());
        CHECK(e.Shutdown().ok() && e.State() == EngineState::Stopped && app.shutdowns == 1);
        CHECK(e.Shutdown().ok() && app.shutdowns == 1);  // idempotent
        CHECK(!e.Start() && !e.Render());
        CHECK(app.order == (std::vector<std::string>{"init", "start", "shutdown"}));
        // restartable
        CHECK(e.Initialize({}, &app).ok() && e.Start().ok() && e.FixedUpdate().ok() && e.Shutdown().ok() && app.inits == 2);
    }
    // Config validation blocks initialization
    {
        Engine e; core::EngineConfig bad; bad.fixedDt = -1;
        CHECK(!e.Initialize(bad) && e.State() == EngineState::Uninitialized);
    }
    // Invalid frame times are rejected before application hooks observe them.
    {
        Engine e; App app; CHECK(e.Initialize({}, &app).ok() && e.Start().ok());
        CHECK(e.Update(std::nan("")) == 0 && e.Update(INFINITY) == 0 && e.Update(-0.01) == 0 && e.Update(0.0) == 0);
        CHECK(app.updates == 0 && e.StepCount() == 0);
        CHECK(e.Update(0.01) == 0 && app.updates == 1 && app.lastRealDt == 0.01);
        CHECK(e.Shutdown().ok());
    }
    // Fixed-step accuracy: N real-time frames -> exactly the right number of steps, independent of frame pacing
    {
        Engine a, b; core::EngineConfig cfg; cfg.fixedDt = 0.01; cfg.maxCatchUpSteps = 50; cfg.maxFrameTime = 1;
        a.Initialize(cfg); a.Start(); b.Initialize(cfg); b.Start();
        auto& ca = a.GetWorld().Spawn("c").AddComponent<Counter>();
        auto& cb = b.GetWorld().Spawn("c").AddComponent<Counter>();
        for (int i = 0; i < 100; ++i) a.Update(0.01);                                  // 100 even frames
        const double pattern[] = {0.003, 0.017, 0.01, 0.025, 0.005};                    // uneven frames, sum 0.06
        double sum = 0; for (int i = 0; i < 100; ++i) { b.Update(pattern[i % 5]); sum += pattern[i % 5]; }
        CHECK(ca.ticks == 100 && a.StepCount() == 100);
        CHECK(cb.ticks == (int)(sum / 0.01 + 1e-6) && b.StepCount() == (std::uint64_t)cb.ticks);
        CHECK_NEAR(a.SimTime(), 1.0, 1e-9);
        CHECK(a.StateHash() != b.StateHash() || a.StepCount() == b.StepCount());
        // spiral guard: one gigantic frame never runs more than maxCatchUpSteps
        Engine g; core::EngineConfig gc; gc.fixedDt = 0.01; gc.maxCatchUpSteps = 4; gc.maxFrameTime = 10; g.Initialize(gc); g.Start();
        CHECK(g.Update(5.0) == 4 && g.StepCount() == 4 && g.Update(0.0) == 0 && g.Stepper().CapHits() == 1);
        CHECK(g.Update(std::nan("")) == 0 && g.Update(-5) == 0);
    }
    // Pause: no steps, no accumulated time; Resume does not burst
    {
        Engine e; core::EngineConfig cfg; cfg.fixedDt = 0.1; cfg.maxCatchUpSteps = 100; cfg.maxFrameTime = 10; e.Initialize(cfg); e.Start();
        auto& c = e.GetWorld().Spawn("c").AddComponent<Counter>();
        e.Update(0.25); CHECK(c.ticks == 2);
        e.Pause(); CHECK(e.Update(10.0) == 0 && c.ticks == 2 && !e.FixedUpdate());
        e.Resume(); CHECK(e.Update(0.05) == 1 && c.ticks == 3);  // 0.05 left over + 0.05 = one step, not 100
    }
    // Hook failure -> Error state, recorded error, Shutdown still works
    {
        Engine e; App app; app.failInit = true;
        auto s = e.Initialize({}, &app);
        CHECK(!s && e.State() == EngineState::Error && e.LastError().message == "init failed");
        CHECK(!e.Start() && e.Update(1) == 0);
        CHECK(e.Shutdown().ok() && e.State() == EngineState::Stopped);
        Engine f; App app2; app2.failFixedAt = true; f.Initialize({}, &app2); f.Start();
        CHECK(f.FixedUpdate().ok() && f.FixedUpdate().ok());
        auto bad = f.FixedUpdate();
        CHECK(!bad && f.State() == EngineState::Error && f.StepCount() == 2 && f.LastError().message == "fixed failed");
        CHECK(!f.FixedUpdate() && f.Update(1) == 0);
        CHECK(f.Shutdown().ok() && f.State() == EngineState::Stopped);
    }
    // Exceptions thrown by components are contained
    {
        Engine e; e.Initialize(); e.Start();
        e.GetWorld().Spawn("t").AddComponent<Thrower>();
        auto s = e.FixedUpdate();
        CHECK(!s && s.error().code == ErrorCode::Internal && e.State() == EngineState::Error);
        CHECK(e.LastError().message.find("boom") != std::string::npos);
        CHECK(e.Shutdown().ok() && e.State() == EngineState::Stopped);
    }
    // Safe shutdown: EndPlay exactly once for every begun component; failures reported but engine still stops
    {
        Engine e; App app; app.failShutdown = true; e.Initialize({}, &app); e.Start();
        auto& c1 = e.GetWorld().Spawn("a").AddComponent<Counter>();
        auto& c2 = e.GetWorld().Spawn("b").AddComponent<Counter>();
        e.FixedUpdate(); e.FixedUpdate();
        eng::World* w = &e.GetWorld();
        int begins = c1.begins + c2.begins; CHECK(begins == 2);
        int e1 = 0, e2 = 0;
        struct Obs : eng::Component { int* p; void EndPlay() override { ++*p; } };
        w->Spawn("o1").AddComponent<Obs>().p = &e1; w->Spawn("o2").AddComponent<Obs>().p = &e2;
        e.FixedUpdate();
        auto s = e.Shutdown();
        CHECK(!s && e.State() == EngineState::Stopped && e1 == 1 && e2 == 1 && w->ActorCount() == 0 && e.Shutdown().ok());
        CHECK(e.LastError().message == "shutdown failed");
        // scheduler cleared on shutdown
        Engine e2s; e2s.Initialize(); e2s.Start(); e2s.GetScheduler().At(100, [] {}); e2s.Shutdown(); CHECK(e2s.GetScheduler().Pending() == 0);
    }
    // Shutdown / FixedUpdate from inside a step are refused; RequestShutdown is the safe path
    {
        Engine e; e.Initialize(); e.Start();
        core::Status inner, inner2;
        e.GetScheduler().At(0, [&] { inner = e.Shutdown(); inner2 = e.FixedUpdate(); e.RequestShutdown(); });
        CHECK(e.FixedUpdate().ok());
        CHECK(!inner && inner.error().code == ErrorCode::InvalidState && !inner2 && e.StopRequested() && e.State() == EngineState::Running);
        CHECK(e.Shutdown().ok());
    }
    // Scheduler ordering, cancel, repeating, reentrancy
    {
        Scheduler s; std::vector<int> log;
        s.At(2.0, [&] { log.push_back(3); }); s.At(1.0, [&] { log.push_back(1); }); s.At(1.0, [&] { log.push_back(2); });
        CHECK(s.At(0, nullptr) == kInvalidTask && s.At(std::nan(""), [] {}) == kInvalidTask && s.Every(0, 0, [] {}) == kInvalidTask);
        TaskId c = s.At(1.5, [&] { log.push_back(99); }); CHECK(s.Cancel(c) && !s.Cancel(c) && !s.Cancel(12345));
        CHECK(s.RunDue(0.5) == 0 && s.RunDue(1.0) == 2 && s.RunDue(5.0) == 1);
        CHECK((log == std::vector<int>{1, 2, 3}) && s.Pending() == 0);
        int n = 0; TaskId rep = s.Every(0, 1.0, [&] { ++n; });
        s.RunDue(0.5); s.RunDue(1.0); s.RunDue(2.0); CHECK(n == 2);
        s.RunDue(10.0); CHECK(n == 3);  // no catch-up storm after a long gap
        s.Cancel(rep); s.RunDue(20); CHECK(n == 3);
        int chain = 0; s.At(1, [&] { ++chain; s.At(1, [&] { ++chain; }); });
        s.RunDue(1.0); CHECK(chain == 2);  // task added by a task and already due runs in the same pass
    }
    // Determinism: same seed + same input -> same fingerprint; different seed -> different random stream
    {
        auto run = [](std::uint64_t seed) {
            HeadlessHost h; core::EngineConfig cfg; cfg.seed = seed; h.Init(cfg);
            auto& w = h.GetEngine().GetWorld();
            w.Spawn("Ball", {0, 5, 0}).AddComponent<eng::BallComponent>();
            auto& f = w.Spawn("Flock").AddComponent<eng::FlockComponent>(); f.seed = (std::uint32_t)seed; f.count = 20;
            w.Spawn("Hero", {0, 0.45f, 0}).AddComponent<eng::CharacterComponent>().inputX = 1;
            h.RunSteps(300);
            return h.GetEngine().StateHash();
        };
        CHECK(run(1) == run(1) && run(1) != run(2));
    }
    // HeadlessHost: runs a scene with no rendering, input scripted per step, early stop on RequestShutdown
    {
        HeadlessHost h; CHECK(h.Init().ok());
        auto& w = h.GetEngine().GetWorld();
        auto& c = w.Spawn("c").AddComponent<Counter>();
        int endCalls = 0; w.Spawn("e").AddComponent<EndCounter>().p = &endCalls;
        CHECK(h.RunSteps(10).ok() && c.ticks == 10 && h.GetEngine().StepCount() == 10 && h.Input().Step() == 10);
        h.GetEngine().RequestShutdown(); CHECK(h.RunSteps(10).ok() && c.ticks == 10);
        CHECK(!h.RunFrames(1, 0).ok() && !h.RunFrames(-1, 1).ok());
        CHECK(h.Shutdown().ok() && endCalls == 1);
        HeadlessHost h2; h2.Init(); int frames = 0;
        CHECK(h2.RunFrames(5, 2, [&](int) { ++frames; }).ok() && frames == 5 && h2.GetEngine().StepCount() == 10);
        // stepping after the engine errored reports the error
        HeadlessHost h3; h3.Init(); h3.GetEngine().GetWorld().Spawn("t").AddComponent<Thrower>();
        CHECK(!h3.RunSteps(5).ok() && h3.GetEngine().StepCount() == 0);
    }
    // HeadlessHost GIF recording goes through the engine; bad parameters and bad paths reported
    {
        HeadlessHost h; h.Init();
        h.GetEngine().GetWorld().Spawn("Ball", {0, 3, 0}).AddComponent<eng::BallComponent>();
        std::vector<eng::View> views(1); views[0].w = 64; views[0].h = 48; views[0].ppu = 8;
        CHECK(h.RecordGif(64, 48, 3, 2, 3, views, "rt_test.gif").ok() && h.GetEngine().StepCount() == 6);
        FILE* f = std::fopen("rt_test.gif", "rb"); CHECK(f != nullptr);
        if (f) { char hdr[6]; CHECK(std::fread(hdr, 1, 6, f) == 6 && std::string(hdr, 6) == "GIF89a"); std::fclose(f); std::remove("rt_test.gif"); }
        CHECK(!h.RecordGif(0, 48, 1, 1, 3, views, "x.gif").ok());
        CHECK(!h.RecordGif(64, 48, 1, 1, 3, views, "/nonexistent_dir_ue/x.gif").ok());
    }
    // Interactive loop with a scripted mock platform host (no real window)
    {
        struct Mock : IPlatformHost {
            int pumps = 0, presented = 0, closeAfter = 5; bool opened = false, closed = false; int w = 0, h = 0;
            core::Status Open(int ww, int hh, const std::string&) override { opened = true; w = ww; h = hh; return core::Status::Ok(); }
            void PumpEvents(input::InputSystem& in) override { ++pumps; if (pumps == 2) in.Inject(input::InputEvent::KeyDown(input::Key::Space)); }
            void Present(const std::uint8_t* rgb, int ww, int hh) override { ++presented; last = rgb != nullptr && ww == w && hh == h; }
            bool ShouldClose() const override { return pumps >= closeAfter; }
            void Close() override { closed = true; }
            bool last = false;
        };
        Engine e; core::EngineConfig cfg; cfg.fixedDt = 0.1; e.Initialize(cfg); e.Start();
        struct TickProbe : eng::Component { int* p = nullptr; void Tick(float) override { ++*p; } };
        int ticksSeen = 0; e.GetWorld().Spawn("c").AddComponent<TickProbe>().p = &ticksSeen;
        Mock m; input::InputSystem in; core::ManualClock clk;
        std::vector<eng::View> views(1); views[0].w = 32; views[0].h = 24;
        // advance the manual clock from inside PumpEvents by wrapping
        struct Adv : Mock { core::ManualClock* c; void PumpEvents(input::InputSystem& i) override { c->Advance(0.1); Mock::PumpEvents(i); } };
        Adv a; a.c = &clk;
        auto s = RunInteractive(e, a, in, clk, views, 32, 24);
        CHECK(s.ok() && a.opened && a.closed && a.presented == 5 && ticksSeen == 5 && e.State() == EngineState::Stopped);
        CHECK(a.last && in.Keyboard().Down(input::Key::Space));
        // maxFrames bound + Open failure
        Engine e2; e2.Initialize(); e2.Start(); Adv b; b.c = &clk; b.closeAfter = 1000;
        CHECK(RunInteractive(e2, b, in, clk, views, 32, 24, 3).ok() && b.presented == 3);
        struct NoOpen : Mock { core::Status Open(int, int, const std::string&) override { return core::Status(ErrorCode::Unsupported, "no display"); } };
        Engine e3; e3.Initialize(); e3.Start(); NoOpen n;
        CHECK(!RunInteractive(e3, n, in, clk, views, 32, 24).ok() && e3.State() == EngineState::Running);
        // engine error mid-loop is surfaced and the engine is shut down
        Engine e4; e4.Initialize(); e4.Start(); e4.GetWorld().Spawn("t").AddComponent<Thrower>(); Adv d; d.c = &clk; d.closeAfter = 1000;
        auto es = RunInteractive(e4, d, in, clk, views, 32, 24);
        CHECK(!es.ok() && e4.State() == EngineState::Stopped);
    }
    return tu::Finish("runtime");
}
