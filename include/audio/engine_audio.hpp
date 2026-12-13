// audio/engine_audio.hpp - connects the synth to the engine. Link the ue_audio target.
//
// The engine opens no audio device. A platform host calls AudioSystem::render() from
// its audio callback; headless runs use WavRecorder. Everything else here belongs to
// the game thread.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "audio/synth.hpp"
#include "core/logging.hpp"
#include "core/result.hpp"
#include "eng/scene.hpp"
#include "physics/components.hpp"
#include "resources/resource_manager.hpp"
#include "runtime/engine.hpp"

namespace ue::audio {

struct Sound {
    int program = 115;      // General MIDI program (115 = woodblock); ignored for drums
    int key = 72;           // note, or drum number when `drum` is set
    int velocity = 100;
    float duration = 0.15f; // seconds of simulation time
    float pan = 0.0f;       // -1 left .. 1 right
    bool drum = false;
};

// Music and sound effects, on separate synths so that changing songs never cuts
// effects and each has its own volume.
class AudioSystem {
public:
    explicit AudioSystem(std::shared_ptr<resources::IAssetSource> assets) : assets_(std::move(assets)) {}

    // Call once, before the audio callback starts.
    core::Status init(const std::string& soundFontPath, int sampleRate) {
        using core::ErrorCode;
        if (rate_) return core::Status(ErrorCode::InvalidState, "audio already initialised");
        if (!music_.load(soundFontPath.c_str(), sampleRate, -9.0f, 192) || !sfx_.loadShared(music_, -9.0f, 64))
            return core::Status(ErrorCode::IoError, "cannot load SoundFont '" + soundFontPath + "'");
        rate_ = sampleRate;
        return core::Status::Ok();
    }
    int sampleRate() const { return rate_; }

    // Reads and parses a .mid through the asset source; cached. Call it during loading
    // to avoid a hitch in playMusic().
    core::Status loadMusic(const std::string& path, bool loop) {
        using core::ErrorCode;
        if (!rate_) return core::Status(ErrorCode::InvalidState, "audio not initialised");
        if (songs_.count({path, loop})) return core::Status::Ok();
        if (!assets_) return core::Status(ErrorCode::InvalidState, "no asset source");
        auto bytes = assets_->Read(path);
        if (!bytes) return bytes.status();
        auto song = std::make_unique<gsynth::Song>();
        if (!gsynth::loadSmf(bytes.value().data(), bytes.value().size(), rate_, *song))
            return core::Status(ErrorCode::ParseError, "not a playable MIDI file: '" + path + "'");
        song->loop = loop;
        songs_[{path, loop}] = std::move(song);
        return core::Status::Ok();
    }
    core::Status playMusic(const std::string& path, bool loop = true) {
        core::Status s = loadMusic(path, loop);
        if (!s) return s;
        music_.play(*songs_[{path, loop}]);
        return s;
    }
    void stopMusic() { if (rate_) music_.stop(); }

    void playSound(const Sound& s) {
        if (!rate_) return;
        int channel = 9;
        if (!s.drum) {
            // Rotate channels so each effect keeps its own instrument and position.
            channel = next_;
            next_ = (next_ + 1) % 16;
            if (next_ == 9) next_ = 10;
            release(channel);
            send(0xC0 | channel, s.program, 0);
        }
        send(0xB0 | channel, 10, static_cast<int>(std::lround((std::max(-1.0f, std::min(1.0f, s.pan)) + 1.0f) * 63.5f)));
        const int key = std::max(0, std::min(127, s.key));
        send(0x90 | channel, key, std::max(1, std::min(127, s.velocity)));
        pending_.push_back({channel, key, s.duration});
    }

    void stopSounds() {
        for (int ch = 0; ch < 16; ++ch) release(ch);
    }

    // Ends effects whose duration has passed. AudioComponent calls this every step.
    void update(float dt) {
        for (auto& p : pending_) {
            p.left -= dt;
            if (p.left <= 0) send(0x80 | p.channel, p.key, 0);
        }
        pending_.erase(std::remove_if(pending_.begin(), pending_.end(), [](const Pending& p) { return p.left <= 0; }), pending_.end());
    }

    void setMusicVolume(float v) { music_.setVolume(v); }
    void setSoundVolume(float v) { sfx_.setVolume(v); }
    void setPaused(bool p) { music_.setPaused(p); sfx_.setPaused(p); }
    // Engine::Pause() stops the simulation but not an audio device. Call this from
    // IApplication::OnRender, which still runs while paused.
    void syncPause(const runtime::Engine& e) { setPaused(e.State() == runtime::EngineState::Paused); }

    // Audio thread. Writes `frames` interleaved stereo frames. Never allocates.
    void render(float* out, int frames) {
        while (frames > 0) {
            const int n = std::min(frames, kBlock);
            music_.render(out, n);
            sfx_.render(scratch_, n);
            for (int i = 0; i < n * 2; ++i) out[i] = std::max(-1.0f, std::min(1.0f, out[i] + scratch_[i]));
            out += n * 2;
            frames -= n;
        }
    }

private:
    static constexpr int kBlock = 512;
    struct Pending { int channel, key; float left; };

    void send(int status, int d1, int d2) {
        sfx_.send({static_cast<std::uint8_t>(status), static_cast<std::uint8_t>(d1), static_cast<std::uint8_t>(d2)});
    }
    void release(int channel) {
        send(0xB0 | channel, 123, 0);
        pending_.erase(std::remove_if(pending_.begin(), pending_.end(), [&](const Pending& p) { return p.channel == channel; }), pending_.end());
    }

    std::shared_ptr<resources::IAssetSource> assets_;
    // Declared before the synths: a Song must outlive the Synth playing it.
    std::map<std::pair<std::string, bool>, std::unique_ptr<gsynth::Song>> songs_;
    gsynth::Synth music_, sfx_;
    std::vector<Pending> pending_;
    float scratch_[kBlock * 2] = {};
    int rate_ = 0, next_ = 0;
};

// Starts music at BeginPlay, stops it at EndPlay, and times sound effects. Use one per World.
class AudioComponent : public eng::Component {
public:
    std::shared_ptr<AudioSystem> audio;
    std::string music;  // asset path; empty for sound effects only
    bool loop = true;
    core::Status status;  // why the music did not start, if it did not

    AudioComponent() { tickGroup = eng::TickGroup::PostPhysics; }
    void BeginPlay() override {
        if (!audio || music.empty()) return;
        status = audio->playMusic(music, loop);
        if (!status) core::GlobalLogger().Error("audio", status.ToString());
    }
    void Tick(float dt) override { if (audio) audio->update(dt); }
    void EndPlay() override {
        if (!audio) return;
        audio->stopMusic();
        audio->stopSounds();
    }
};

// Plays a sound when bodies start touching. Add it to the actor that has the
// PhysicsWorldComponent. Harder hits are louder, smaller bodies higher, and the
// pan follows the horizontal position.
class CollisionSoundComponent : public eng::Component {
public:
    std::shared_ptr<AudioSystem> audio;
    Sound sound;
    float minSpeed = 1.5f;    // closing speed below this is silent (resting contact)
    float fullSpeed = 12.0f;  // closing speed that plays at sound.velocity
    float cooldown = 0.08f;   // per body, seconds
    float panWidth = 8.0f;    // world x at which the sound is fully to one side

    CollisionSoundComponent() { tickGroup = eng::TickGroup::PrePhysics; }

    void BeginPlay() override {
        auto* pw = GetOwner()->GetComponent<physics::PhysicsWorldComponent>();
        if (!pw || !audio) {
            core::GlobalLogger().Error("audio", "CollisionSoundComponent needs audio and a PhysicsWorldComponent");
            return;
        }
        world_ = pw->world;
        previous_ = pw->world->onContact;
        state_ = std::make_shared<State>();
        std::weak_ptr<physics::PhysicsWorld> weakWorld = pw->world;
        pw->world->onContact = [weakWorld, state = state_, previous = previous_, audio = audio, base = sound,
                                lo = minSpeed, hi = fullSpeed, wait = cooldown, width = panWidth](const physics::ContactEvent& e) {
            if (previous) previous(e);
            auto w = weakWorld.lock();
            if (!w) return;
            const physics::RigidBody *a = w->Get(e.a), *b = w->Get(e.b);
            if (!a || !b) return;
            const float speed = -(b->velocity - a->velocity).Dot(e.normal);
            if (!(speed >= lo)) return;
            // The moving body (the smaller, if both move) gives the sound its pitch and place.
            const bool useB = a->isStatic() || (!b->isStatic() && b->Bounds().max.x - b->Bounds().min.x < a->Bounds().max.x - a->Bounds().min.x);
            const physics::RigidBody* src = useB ? b : a;
            const std::uint32_t slot = useB ? e.b.index : e.a.index;
            auto last = state->last.find(slot);
            if (last != state->last.end() && state->time - last->second < wait) return;
            state->last[slot] = state->time;
            Sound s = base;
            const float size = src->Bounds().max.x - src->Bounds().min.x;
            s.key = base.key + static_cast<int>(std::lround(std::max(-12.0f, std::min(12.0f, (0.7f - size) * 24.0f))));
            s.velocity = static_cast<int>(base.velocity * std::min(1.0f, 0.3f + 0.7f * speed / std::max(hi, 0.001f)));
            s.pan = src->position.x / std::max(width, 0.001f);
            audio->playSound(s);
        };
    }
    void Tick(float dt) override { if (state_) state_->time += dt; }
    void EndPlay() override {
        if (auto w = world_.lock()) w->onContact = previous_;
        world_.reset();
    }

private:
    struct State { double time = 0; std::map<std::uint32_t, double> last; };
    std::shared_ptr<State> state_;
    std::weak_ptr<physics::PhysicsWorld> world_;
    std::function<void(const physics::ContactEvent&)> previous_;
};

// Adds `component Music file=... loop=0|1` to the scene format. Collision sounds are
// code-only, because the scene format has no physics world component.
inline void RegisterAudioComponents(eng::SceneLoader& loader, std::shared_ptr<AudioSystem> audio) {
    loader.Register("Music", [audio](eng::Actor& a, eng::Props& p) {
        auto& c = a.AddComponent<AudioComponent>();
        c.audio = audio;
        int loop = 1;
        p.Str("file", c.music);
        p.Int("loop", loop);
        p.Check(loop == 0 || loop == 1, "loop must be 0 or 1");
        c.loop = loop == 1;
    });
}

// Offline output in step with the simulation. After each fixed step, call
// capture(engine.SimTime()).
class WavRecorder {
public:
    explicit WavRecorder(AudioSystem& audio) : audio_(audio) {}

    void capture(double simTime) {
        const std::size_t want = static_cast<std::size_t>(std::llround(simTime * audio_.sampleRate()));
        if (want * 2 <= samples_.size()) return;
        const std::size_t old = samples_.size();
        samples_.resize(want * 2);
        audio_.render(samples_.data() + old, static_cast<int>(want - old / 2));
    }
    const std::vector<float>& samples() const { return samples_; }

    core::Status write(const std::string& path) const {
        std::ofstream f(path, std::ios::binary);
        auto put = [&f](std::uint32_t v, int bytes) { while (bytes--) { f.put(static_cast<char>(v & 0xFF)); v >>= 8; } };
        const std::uint32_t rate = static_cast<std::uint32_t>(audio_.sampleRate()), size = static_cast<std::uint32_t>(samples_.size() * 2);
        f << "RIFF"; put(36 + size, 4); f << "WAVEfmt "; put(16, 4); put(1, 2); put(2, 2); put(rate, 4); put(rate * 4, 4);
        put(4, 2); put(16, 2); f << "data"; put(size, 4);
        for (float v : samples_) put(static_cast<std::uint16_t>(static_cast<std::int16_t>(v * 32767)), 2);
        f.close();
        return f ? core::Status::Ok() : core::Status(core::ErrorCode::IoError, "cannot write '" + path + "'");
    }

private:
    AudioSystem& audio_;
    std::vector<float> samples_;
};

}  // namespace ue::audio
