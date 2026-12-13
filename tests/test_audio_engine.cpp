// Engine adapter: lifecycle, collision sounds, scene components, pause, determinism.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "audio/engine_audio.hpp"
#include "runtime/application.hpp"
#include "scene/scene.hpp"
#include "test_audio_soundfont.hpp"

using namespace ue;

static int gFailures = 0;
#define CHECK(x) do { if (!(x)) { ++gFailures; std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static const char* kSf = "test_audio_engine.sf2";

static std::shared_ptr<resources::MemorySource> assets() {
    auto m = std::make_shared<resources::MemorySource>();
    // one note, one second long at 120 BPM
    m->Put("song.mid", std::vector<std::uint8_t>{'M','T','h','d',0,0,0,6,0,0,0,1,1,0xE0,'M','T','r','k',0,0,0,13,
                                                 0,0x90,71,100, 0x87,0x40,0x80,71,0, 0,0xFF,0x2F,0});
    m->Put("bad.mid", std::string("nope"));
    return m;
}
static std::shared_ptr<audio::AudioSystem> system48k() {
    auto a = std::make_shared<audio::AudioSystem>(assets());
    CHECK(a->init(kSf, 48000).ok());
    return a;
}
static float peak(audio::AudioSystem& a, int frames) {
    std::vector<float> b((size_t)frames * 2, 9.0f);
    a.render(b.data(), frames);
    float p = 0;
    for (float v : b) p = std::max(p, std::fabs(v));
    return p;
}

// Drops a ball on a floor and records the audio in step with the simulation.
struct Drop {
    std::vector<float> samples;
    std::uint64_t hash = 0;
    int contacts = 0;
};
static Drop drop(std::shared_ptr<audio::AudioSystem> a) {
    runtime::HeadlessHost host;
    CHECK(host.Init().ok());
    eng::World& w = host.GetEngine().GetWorld();
    eng::Actor& phys = w.Spawn("physics");
    auto& pw = phys.AddComponent<physics::PhysicsWorldComponent>();
    Drop d;
    int* contacts = &d.contacts;
    pw.world->onContact = [contacts](const physics::ContactEvent&) { ++*contacts; };
    auto& cs = phys.AddComponent<audio::CollisionSoundComponent>();
    cs.audio = a;
    phys.AddComponent<audio::AudioComponent>().audio = a;
    auto& floor = w.Spawn("floor", {0, -0.5f, 0}).AddComponent<physics::RigidBodyComponent>();
    floor.desc.mass = 0;
    floor.desc.shape = physics::Shape::Box(8, 0.5f);
    auto& ball = w.Spawn("ball", {4, 3, 0}).AddComponent<physics::RigidBodyComponent>();
    ball.desc.shape = physics::Shape::Circle(0.3f);
    audio::WavRecorder rec(*a);
    for (int i = 0; i < 120; ++i) {
        CHECK(host.RunSteps(1).ok());
        rec.capture(host.GetEngine().SimTime());
    }
    d.samples = rec.samples();
    d.hash = host.GetEngine().StateHash();
    CHECK(host.Shutdown().ok());
    return d;
}

int main() {
    writeSoundFont(kSf);

    {
        audio::AudioSystem a(assets());
        CHECK(!a.playMusic("song.mid").ok());  // before init
        CHECK(peak(a, 64) == 0);
        CHECK(!a.init("missing.sf2", 48000).ok());
        CHECK(a.init(kSf, 48000).ok());
        CHECK(!a.init(kSf, 48000).ok());
        CHECK(a.playMusic("none.mid").error().code == core::ErrorCode::NotFound);
        CHECK(a.playMusic("bad.mid").error().code == core::ErrorCode::ParseError);
    }

    // collision sounds: silent until impact, deterministic, existing callback kept
    Drop one = drop(system48k()), two = drop(system48k());
    CHECK(one.contacts > 0);
    CHECK(one.samples.size() == 2 * 96000);
    CHECK(one.samples == two.samples);
    CHECK(one.hash == two.hash);
    size_t first = 0;
    while (first < one.samples.size() && one.samples[first] == 0) ++first;
    CHECK(first < one.samples.size());
    // the fall from 3 m onto a 0.3 m ball takes about 0.74 s
    CHECK(first / 2 > 48000 * 6 / 10 && first / 2 < 48000 * 9 / 10);
    float left = 0, right = 0;  // the ball is right of centre
    for (size_t i = 0; i + 1 < one.samples.size(); i += 2) { left += std::fabs(one.samples[i]); right += std::fabs(one.samples[i + 1]); }
    CHECK(right > left * 1.5f);

    // scene file -> BeginPlay starts music, pause silences it, EndPlay stops it
    {
        auto a = system48k();
        runtime::HeadlessHost host;
        CHECK(host.Init().ok());
        eng::SceneLoader loader;
        audio::RegisterAudioComponents(loader, a);
        eng::SceneDesc desc;
        eng::World& w = host.GetEngine().GetWorld();
        CHECK(scene::Load(w, loader, "view 0 w=64 h=64\nactor audio\ncomponent Music file=song.mid loop=1\n", desc).ok());
        CHECK(!scene::Load(w, loader, "actor x\ncomponent Music loop=7\n", desc).ok());
        CHECK(peak(*a, 4800) == 0);  // nothing before the first step
        CHECK(host.RunSteps(1).ok());
        CHECK(peak(*a, 4800) > 0);
        CHECK(host.GetEngine().Pause().ok());
        a->syncPause(host.GetEngine());
        peak(*a, 512);
        CHECK(peak(*a, 4800) == 0);
        CHECK(host.GetEngine().Resume().ok());
        a->syncPause(host.GetEngine());
        CHECK(peak(*a, 4800) > 0);
        CHECK(host.Shutdown().ok());
        peak(*a, 4800);
        CHECK(peak(*a, 4800) == 0);
    }

    // effects end after their duration and survive a music change
    {
        auto a = system48k();
        audio::Sound s;
        s.key = 71;
        s.duration = 0.1f;
        a->playSound(s);
        CHECK(a->playMusic("song.mid", false).ok());
        a->setMusicVolume(0);
        peak(*a, 512);
        CHECK(peak(*a, 4800) > 0);
        a->update(0.2f);
        peak(*a, 4800);
        CHECK(peak(*a, 4800) == 0);
    }

    // ending the level releases effects that are still sounding
    {
        auto a = system48k();
        runtime::HeadlessHost host;
        CHECK(host.Init().ok());
        host.GetEngine().GetWorld().Spawn("audio").AddComponent<audio::AudioComponent>().audio = a;
        CHECK(host.RunSteps(1).ok());
        audio::Sound s;
        s.duration = 100.0f;
        a->playSound(s);
        CHECK(peak(*a, 4800) > 0);
        CHECK(host.Shutdown().ok());
        peak(*a, 4800);
        CHECK(peak(*a, 4800) == 0);
    }

    std::remove(kSf);
    std::printf("%s (%d failures)\n", gFailures ? "FAILED" : "PASSED", gFailures);
    return gFailures ? 1 : 0;
}
