// Unreal-style demo: one World, four Actors, each a bundle of components, rendered to viewport.gif.
#include <cstdio>
#include "eng/eng.hpp"
using namespace eng;

int main(int argc, char** argv) {
    const std::string out = argc > 1 ? argv[1] : "viewport.gif";
    RenderSettings rs;  // 800x480, 90 frames
    const int top = 30, pw = 400, ph = 225;

    std::vector<View> views(4);
    for (int i = 0; i < 4; ++i) {
        views[i].x = (i % 2) * pw; views[i].y = top + (i / 2) * ph; views[i].w = pw; views[i].h = ph; views[i].ppu = 34;
    }
    views[0].cy = 2.8f;   // ball
    views[3].cy = 0.5f;   // walker

    World world;

    Actor& ball = world.Spawn("Ball", {-3, 5.2f, 0}, 0);
    auto& bc = ball.AddComponent<BallComponent>();
    auto& bh = ball.AddComponent<HudComponent>();
    bh.title = "SQUASH & STRETCH BALL";
    bh.lines = {[&] { return "DEFORMATION: " + Fmt("%.2f", bc.deform) + "X"; },
                [&] { return "VELOCITY: " + Fmt("%.1f", bc.speed) + " M/S"; },
                [&] { return "RESTITUTION: " + Fmt("%.2f", bc.restitution); }};

    Actor& tail = world.Spawn("Tail", {}, 1);
    auto& mv = tail.AddComponent<LissajousMover>();
    mv.ax = 2.0f; mv.ay = 1.4f; mv.fx = 0.3f; mv.fy = 0.6f;
    auto& tc = tail.AddComponent<TailComponent>();
    auto& th = tail.AddComponent<HudComponent>();
    th.title = "VERLET TAIL CHAIN";
    th.lines = {[&] { return "SEGMENTS: " + Fmt("%.0f", (double)tc.segments); },
                [&] { return "ITERATIONS: " + Fmt("%.0f", (double)tc.iterations); },
                [&] { return "DAMPING: " + Fmt("%.3f", tc.damping); }};

    Actor& flock = world.Spawn("Flock", {}, 2);
    auto& fc = flock.AddComponent<FlockComponent>();
    auto& fh = flock.AddComponent<HudComponent>();
    fh.title = "FLOCKING BOID SWARM";
    fh.lines = {[&] { return "AGENTS: " + Fmt("%.0f", (double)fc.boids.size()); },
                [&] { return "SEPARATION / ALIGNMENT / COHESION"; },
                [&] { return "AVG SPEED: " + Fmt("%.2f", fc.avgSpeed); }};

    Actor& walker = world.Spawn("Walker", {}, 3);
    auto& wc = walker.AddComponent<WalkerComponent>();
    auto& wh = walker.AddComponent<HudComponent>();
    wh.title = "FOOT IK + PELVIS SOLVER";
    wh.lines = {[&] { return "TWO-BONE IK, POLE VECTOR"; },
                [&] { return "PELVIS: " + Fmt("%+.2f", wc.PelvisOffset()) + " M"; },
                [&] { return "FOOT TILT: " + Fmt("%.1f", wc.footTiltDeg) + " DEG"; }};

    bool ok = RenderGif(world, views, rs, out, [&](Canvas& cv, World& w) {
        cv.FillRect(0, 0, cv.Width(), top, RGB(18, 21, 26));
        cv.Text(10, 10, "PROCEDURAL ENGINE // PURE C++17 // SOLVER VIEWPORT", 2, col::Text());
        std::string r = "T=" + Fmt("%.2f", w.Time()) + "S  FRAME " + Fmt("%.0f", (double)w.Frame()) + "  60 HZ";
        cv.Text(cv.Width() - 10 - Canvas::TextWidth(r, 2), 10, r, 2, col::Dim());
    });
    std::printf("%s %s (%d frames, %dx%d)\n", ok ? "wrote" : "FAILED to write", out.c_str(), rs.frames, rs.width, rs.height);
    return ok ? 0 : 1;
}
