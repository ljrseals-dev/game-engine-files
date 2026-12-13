// Balls dropping into a box, with collision sounds over looping music. Writes
// demo_audio.gif and demo_audio.wav, in step with each other.
//   usage: demo_audio <out_dir> <soundfont.sf2>
#include <cstdio>
#include <memory>
#include <string>

#include "audio/engine_audio.hpp"
#include "eng/gif.hpp"
#include "runtime/application.hpp"

using namespace ue;

int main(int argc, char** argv) {
    if (argc != 3) { std::fprintf(stderr, "usage: %s <out_dir> <soundfont.sf2>\n", argv[0]); return 2; }
    const std::string out = argv[1];
    auto fail = [](const core::Status& s) { std::fprintf(stderr, "FAILED: %s\n", s.ToString().c_str()); return 1; };

    auto audio = std::make_shared<audio::AudioSystem>(std::make_shared<resources::FileSource>(std::string(UE_SOURCE_DIR) + "/assets"));
    if (auto s = audio->init(argv[2], 48000); !s) return fail(s);
    audio->setMusicVolume(0.6f);

    runtime::HeadlessHost host;
    if (auto s = host.Init(); !s) return fail(s);
    eng::World& w = host.GetEngine().GetWorld();

    eng::Actor& phys = w.Spawn("physics");
    phys.AddComponent<physics::PhysicsWorldComponent>();
    auto& hit = phys.AddComponent<audio::CollisionSoundComponent>();
    hit.audio = audio;
    auto& music = phys.AddComponent<audio::AudioComponent>();
    music.audio = audio;
    music.music = "demo.mid";

    auto wall = [&](const char* name, float x, float y, float hx, float hy) {
        auto& c = w.Spawn(name, {x, y, 0}).AddComponent<physics::RigidBodyComponent>();
        c.desc.mass = 0;
        c.desc.shape = physics::Shape::Box(hx, hy);
        c.desc.restitution = 0.5f;
    };
    wall("floor", 0, -0.5f, 8, 0.5f);
    wall("left", -8.5f, 5, 0.5f, 6);
    wall("right", 8.5f, 5, 0.5f, 6);

    core::Rng rng;
    rng.Seed(7);
    const eng::Color colors[] = {eng::col::Coral(), eng::col::Gold()};
    int balls = 0;
    host.GetEngine().GetScheduler().Every(0.0, 0.45, [&] {
        if (balls >= 22) return;
        auto& c = w.Spawn("ball" + std::to_string(balls), {rng.Range(-7, 7), rng.Range(6, 9), 0}).AddComponent<physics::RigidBodyComponent>();
        c.desc.shape = physics::Shape::Circle(rng.Range(0.22f, 0.55f));
        c.desc.restitution = 0.7f;
        c.desc.velocity = {rng.Range(-3, 3), 0};
        c.color = colors[balls % 2];
        ++balls;
    });

    eng::View view;
    view.w = 640; view.h = 400; view.cy = 4.2f; view.ppu = 36;
    audio::WavRecorder rec(*audio);
    eng::Canvas cv(view.w, view.h);
    eng::GifEncoder gif;
    gif.Begin(view.w, view.h);
    // 3 steps per frame at 60 Hz with a 5 cs delay: 20 fps, exactly in real time.
    for (int step = 0; step < 720; ++step) {
        if (auto s = host.RunSteps(1); !s) return fail(s);
        rec.capture(host.GetEngine().SimTime());
        if (step % 3 == 2) {
            host.RenderTo(cv, {view});
            gif.AddFrame(cv.Data(), 5);
        }
    }
    gif.End();
    if (!music.status) return fail(music.status);
    if (!gif.WriteFile(out + "/demo_audio.gif")) return fail({core::ErrorCode::IoError, "cannot write GIF"});
    if (auto s = rec.write(out + "/demo_audio.wav"); !s) return fail(s);
    std::printf("demo_audio: %d balls, 12 s -> %s\n", balls, out.c_str());
    return host.Shutdown().ok() ? 0 : 1;
}
