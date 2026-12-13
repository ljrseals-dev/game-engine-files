// audio/midi.hpp - MIDI events, live byte-stream parser, Standard MIDI File loader.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace gsynth {

// status is a channel-voice status byte (0x80..0xEF), or kReset.
struct MidiEvent {
    uint8_t status = 0, d1 = 0, d2 = 0;
};
constexpr uint8_t kReset = 0xFF;  // produced by GM and GS reset SysEx

// True for GM System On or GS Reset. `p` is the message without F0 and F7.
bool isResetSysEx(const uint8_t* p, size_t n);

// Live input. Handles running status, real-time bytes and SysEx. Never allocates.
class MidiParser {
public:
    // Returns true when `byte` completes an event, written to `out`.
    bool feed(uint8_t byte, MidiEvent& out);

private:
    uint8_t status_ = 0, first_ = 0, count_ = 0;
    uint8_t sysex_[16] = {};
    size_t sysexLen_ = 0;
    bool inSysex_ = false;
};

struct TimedEvent {
    uint64_t frame;  // sample frame from the start of the song
    MidiEvent event;
};

struct Song {
    std::vector<TimedEvent> events;  // sorted by frame
    uint64_t lengthFrames = 0;
    int sampleRate = 0;
    bool loop = false;
};

// Parses SMF format 0 or 1. Allocates: do not call on the audio thread.
// Returns false on malformed or unsupported data, leaving `out` unchanged.
bool loadSmf(const uint8_t* data, size_t size, int sampleRate, Song& out);

}  // namespace gsynth
