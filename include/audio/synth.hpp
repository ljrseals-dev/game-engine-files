// audio/synth.hpp - engine-agnostic SoundFont synth.
//
// Threads:
//   audio thread   - render() only. No allocation, locks or I/O.
//   one producer   - send(). The queue is single-producer/single-consumer: if several
//                    threads produce MIDI, funnel them through one.
//   any thread     - play(), stop().
//   audio stopped  - load(), destructor.
#pragma once
#include <atomic>
#include <cstdint>

#include "audio/midi.hpp"

struct tsf;

namespace gsynth {

class Synth {
public:
    static constexpr int kMaxVoices = 256;

    Synth() = default;
    ~Synth();
    Synth(const Synth&) = delete;
    Synth& operator=(const Synth&) = delete;

    bool load(const char* sf2Path, int sampleRate, float gainDb = -9.0f,
              int maxVoices = kMaxVoices);

    // Like load(), but shares the SoundFont samples already loaded by `other`, so a
    // second instance (e.g. sound effects beside music) costs almost no memory.
    // Destroy both on the same thread.
    bool loadShared(const Synth& other, float gainDb = -9.0f, int maxVoices = kMaxVoices);

    // Safe from any thread. Volume (0..1) and pause are ramped over one render
    // block to avoid clicks. While paused, songs do not advance.
    void setVolume(float volume) { volume_.store(volume < 0 ? 0 : volume, std::memory_order_relaxed); }
    void setPaused(bool paused) { paused_.store(paused, std::memory_order_relaxed); }

    // Queues a live event for the next render() call. Returns false if the queue is
    // full; the audio thread then silences all notes so none is left stuck.
    bool send(const MidiEvent& e);

    // Starts a song from the beginning, resetting all channels (including live ones). The Song must outlive this Synth and must
    // not be modified while it exists. Returns false on a sample-rate mismatch.
    bool play(const Song& song);
    void stop();

    // Writes `frames` interleaved stereo frames (frames * 2 floats), always within
    // [-1, 1]: a soft limiter bends peaks above 0.8 instead of clipping them.
    void render(float* out, int frames);

    // Inspection, for tests and offline tools. Call from the audio thread.
    int activeVoices() const;
    int presetBank(int channel) const;

private:
    void apply(const MidiEvent& e);
    void controlChange(int ch, int cc, int value);
    void releaseAll();
    void resetChannels(bool cutSound = true);
    void takeCommands();
    bool install(tsf* s, int sampleRate, float gainDb, int maxVoices);

    static constexpr uint32_t kQueue = 1024;  // must be a power of two

    tsf* synth_ = nullptr;
    int sampleRate_ = 0;

    MidiEvent queue_[kQueue];
    std::atomic<uint32_t> write_{0}, read_{0};
    std::atomic<bool> overflow_{false};

    std::atomic<const Song*> request_{nullptr};
    std::atomic<bool> requested_{false};

    std::atomic<float> volume_{1.0f};
    std::atomic<bool> paused_{false};

    // audio thread only
    float gain_ = 1.0f;
    const Song* song_ = nullptr;
    size_t next_ = 0;
    uint64_t position_ = 0;
};

}  // namespace gsynth
