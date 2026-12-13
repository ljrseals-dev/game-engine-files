// Character simulation demo — Idle / Run / Jump / Land + squash-stretch + scarf
// Writes <dir>/character_sim.gif (dir = argv[1], default "docs"); exits non-zero if the write fails.
#include <cstdio>
#include <string>
#include "eng/eng.hpp"
using namespace eng;

int main(int argc, char** argv) {
    const std::string outPath = (argc > 1 ? std::string(argv[1]) : std::string("docs")) + "/character_sim.gif";
    World world;
    world.fixedDt = 1.0f / 60.0f;

    // Single wide view
    View view;
    view.x = 0; view.y = 0; view.w = 640; view.h = 360;
    view.cx = 0; view.cy = 2.2f; view.ppu = 48; view.grid = true;

    Actor& hero = world.Spawn("Hero", { -4.0f, 0.45f, 0 }, 0);
    auto& ch = hero.AddComponent<CharacterComponent>();
    ch.attachTail = true;
    ch.tailSegments = 8;
    ch.radius = 0.42f;

    auto& hud = hero.AddComponent<HudComponent>();
    hud.title = "CHARACTER SIM  //  IDLE-RUN-JUMP-LAND";
    hud.lines.push_back([&]{ return std::string("STATE: ") + ch.StateName(); });
    hud.lines.push_back([&]{ return "FRAME: " + std::to_string(ch.frameIndex); });
    hud.lines.push_back([&]{ return "SCALE: " + Fmt("%.2f", ch.scaleX) + " x " + Fmt("%.2f", ch.scaleY); });
    hud.lines.push_back([&]{ return "GROUNDED: " + std::string(ch.grounded ? "YES" : "NO"); });

    // Drive the character with a scripted input sequence
    struct Driver : Component {
        CharacterComponent* ch = nullptr;
        float t = 0;
        void Tick(float dt) override {
            t += dt;
            if (!ch) return;
            // Run right, jump at ~1.2 s, land, run again, stop
            if (t < 0.4f)          ch->inputX = 0.0f;
            else if (t < 2.8f)     ch->inputX = 1.0f;
            else if (t < 3.4f)     ch->inputX = 0.0f;
            else if (t < 5.5f)     ch->inputX = -0.85f;
            else                   ch->inputX = 0.0f;

            if (t > 1.15f && t < 1.20f) ch->wantJump = true;
            if (t > 4.0f && t < 4.05f)  ch->wantJump = true;
        }
    };
    auto& drv = hero.AddComponent<Driver>();
    drv.ch = &ch;

    RenderSettings rs;
    rs.width = 640; rs.height = 360;
    rs.frames = 180;           // 3 seconds @ 60 Hz sim, 2 steps/frame → ~6 s wall
    rs.simStepsPerFrame = 2;
    rs.delayCs = 3;

    bool ok = RenderGif(world, {view}, rs, outPath);
    std::printf("%s %s (%d frames)\n", ok ? "wrote" : "FAILED", outPath.c_str(), rs.frames);
    return ok ? 0 : 1;
}
