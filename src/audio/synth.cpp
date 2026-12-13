// audio/synth.cpp
#include "audio/synth.hpp"

#include <algorithm>
#include <cmath>

#include "tsf.h"

namespace gsynth {

namespace {
constexpr int kChannels = 16;
constexpr int kDrums = 9;  // MIDI channel 10

void softLimit(float* samples, int count) {
    constexpr float knee = 0.8f, room = 1.0f - knee;
    for (int i = 0; i < count; ++i) {
        const float a = std::fabs(samples[i]);
        if (a > knee)
            samples[i] = std::copysign(knee + room * std::tanh((a - knee) / room), samples[i]);
    }
}
}  // namespace

Synth::~Synth() {
    if (synth_) tsf_close(synth_);
}

bool Synth::load(const char* sf2Path, int sampleRate, float gainDb, int maxVoices) {
    if (sampleRate <= 0 || maxVoices <= 0) return false;
    return install(tsf_load_filename(sf2Path), sampleRate, gainDb, maxVoices);
}

bool Synth::loadShared(const Synth& other, float gainDb, int maxVoices) {
    if (&other == this || !other.synth_ || maxVoices <= 0) return false;
    return install(tsf_copy(other.synth_), other.sampleRate_, gainDb, maxVoices);
}

bool Synth::install(tsf* s, int sampleRate, float gainDb, int maxVoices) {
    if (!s) return false;
    tsf_set_output(s, TSF_STEREO_INTERLEAVED, sampleRate, gainDb);
    // Allocate every voice and channel now, so nothing allocates during playback.
    if (!tsf_set_max_voices(s, maxVoices) || !tsf_channel_set_bank(s, kChannels - 1, 0)) {
        tsf_close(s);
        return false;
    }
    if (synth_) tsf_close(synth_);
    synth_ = s;
    sampleRate_ = sampleRate;
    song_ = nullptr;
    resetChannels();
    return true;
}

bool Synth::send(const MidiEvent& e) {
    const uint32_t w = write_.load(std::memory_order_relaxed);
    const uint32_t r = read_.load(std::memory_order_acquire);
    if (w - r >= kQueue) {
        overflow_.store(true, std::memory_order_release);
        return false;
    }
    queue_[w % kQueue] = e;
    write_.store(w + 1, std::memory_order_release);
    return true;
}

bool Synth::play(const Song& song) {
    if (song.sampleRate != sampleRate_) return false;
    request_.store(&song, std::memory_order_relaxed);
    requested_.store(true, std::memory_order_release);
    return true;
}

void Synth::stop() {
    request_.store(nullptr, std::memory_order_relaxed);
    requested_.store(true, std::memory_order_release);
}

void Synth::takeCommands() {
    if (requested_.exchange(false, std::memory_order_acquire)) {
        song_ = request_.load(std::memory_order_relaxed);
        next_ = 0;
        position_ = 0;
        resetChannels();
    }

    uint32_t r = read_.load(std::memory_order_relaxed);
    const uint32_t w = write_.load(std::memory_order_acquire);
    for (; r != w; ++r) apply(queue_[r % kQueue]);
    read_.store(r, std::memory_order_release);

    if (overflow_.exchange(false, std::memory_order_acquire)) releaseAll();
}

// End notes normally, so their release tails still sound.
void Synth::releaseAll() {
    for (int ch = 0; ch < kChannels; ++ch) {
        tsf_channel_set_sustain(synth_, ch, 0);
        tsf_channel_note_off_all(synth_, ch);
    }
}

// Not tsf_reset(): that frees the channel array, which would then be reallocated.
void Synth::resetChannels(bool cutSound) {
    for (int ch = 0; ch < kChannels; ++ch) {
        tsf_channel_set_sustain(synth_, ch, 0);
        if (cutSound) tsf_channel_sounds_off_all(synth_, ch);
        tsf_channel_midi_control(synth_, ch, 7, 100);  // GM default volume
        tsf_channel_midi_control(synth_, ch, 39, 0);
        tsf_channel_midi_control(synth_, ch, 11, 127);
        tsf_channel_midi_control(synth_, ch, 43, 127);
        tsf_channel_midi_control(synth_, ch, 10, 64);
        tsf_channel_midi_control(synth_, ch, 42, 0);
        tsf_channel_midi_control(synth_, ch, 101, 127);  // no RPN selected
        tsf_channel_midi_control(synth_, ch, 100, 127);
        tsf_channel_set_pitchwheel(synth_, ch, 8192);
        tsf_channel_set_pitchrange(synth_, ch, 2.0f);
        tsf_channel_set_tuning(synth_, ch, 0.0f);
        tsf_channel_set_bank(synth_, ch, 0);
        tsf_channel_set_presetnumber(synth_, ch, 0, ch == kDrums);
    }
}

void Synth::controlChange(int ch, int cc, int value) {
    switch (cc) {
    // GS: CC0 is the variation bank. CC32 picks a Sound Canvas map, which a
    // SoundFont does not have. TinySoundFont's own handling combines the two as
    // MSB*128+LSB, which misses GS variations, so both are handled here.
    case 0: tsf_channel_set_bank(synth_, ch, value); break;
    case 32: break;
    // Reset All Controllers must keep bank, volume and pan (MIDI RP-015);
    // TinySoundFont's built-in version clears them.
    case 121:
        tsf_channel_set_sustain(synth_, ch, 0);
        tsf_channel_set_pitchwheel(synth_, ch, 8192);
        tsf_channel_midi_control(synth_, ch, 11, 127);
        tsf_channel_midi_control(synth_, ch, 43, 127);
        tsf_channel_midi_control(synth_, ch, 101, 127);
        tsf_channel_midi_control(synth_, ch, 100, 127);
        break;
    default: tsf_channel_midi_control(synth_, ch, cc, value); break;
    }
}

void Synth::apply(const MidiEvent& e) {
    if (e.status == kReset) {
        resetChannels();
        return;
    }
    const int ch = e.status & 0x0F;
    const int d1 = e.d1 & 0x7F, d2 = e.d2 & 0x7F;
    switch (e.status & 0xF0) {
    case 0x80: tsf_channel_note_off(synth_, ch, d1); break;
    case 0x90:
        if (d2) tsf_channel_note_on(synth_, ch, d1, d2 / 127.0f);
        else tsf_channel_note_off(synth_, ch, d1);
        break;
    case 0xB0: controlChange(ch, d1, d2); break;
    case 0xC0: tsf_channel_set_presetnumber(synth_, ch, d1, ch == kDrums); break;
    case 0xE0: tsf_channel_set_pitchwheel(synth_, ch, d1 | (d2 << 7)); break;
    default: break;  // aftertouch is not supported by the backend
    }
}

void Synth::render(float* out, int frames) {
    if (frames <= 0) return;
    if (!synth_) {
        std::fill(out, out + frames * 2, 0.0f);
        return;
    }
    const bool paused = paused_.load(std::memory_order_relaxed);
    const float target = paused ? 0.0f : volume_.load(std::memory_order_relaxed);
    if (paused && gain_ == 0.0f) {
        std::fill(out, out + frames * 2, 0.0f);
        return;
    }
    takeCommands();

    float* const block = out;
    const int blockFrames = frames;

    // Split the block at each song event so timing is sample accurate.
    while (frames > 0) {
        int n = frames;
        if (song_) {
            const auto& ev = song_->events;
            while (next_ < ev.size() && ev[next_].frame <= position_)
                apply(ev[next_++].event);
            const uint64_t until = next_ < ev.size() ? ev[next_].frame : song_->lengthFrames;
            if (until > position_) {
                n = static_cast<int>(std::min<uint64_t>(n, until - position_));
            } else if (next_ >= ev.size()) {  // end of song
                const bool again = song_->loop && song_->lengthFrames > 0;
                if (!again) song_ = nullptr;
                next_ = 0;
                position_ = 0;
                releaseAll();
                if (again) {
                    resetChannels(false);
                    continue;
                }
            }
        }
        tsf_render_float(synth_, out, n, 0);
        out += n * 2;
        frames -= n;
        if (song_) position_ += n;
    }

    const float step = (target - gain_) / static_cast<float>(blockFrames);
    for (int i = 0; i < blockFrames; ++i) {
        const float g = gain_ + step * static_cast<float>(i + 1);
        block[i * 2] *= g;
        block[i * 2 + 1] *= g;
    }
    gain_ = target;
    softLimit(block, blockFrames * 2);
}

int Synth::activeVoices() const { return synth_ ? tsf_active_voice_count(synth_) : 0; }

int Synth::presetBank(int channel) const {
    return synth_ ? tsf_channel_get_preset_bank(synth_, channel) : -1;
}

}  // namespace gsynth
