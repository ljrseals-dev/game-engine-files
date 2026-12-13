// audio/midi.cpp
#include "audio/midi.hpp"

#include <algorithm>
#include <cstring>

namespace gsynth {

namespace {
int dataBytes(uint8_t status) {
    const uint8_t hi = status & 0xF0;
    return (hi == 0xC0 || hi == 0xD0) ? 1 : 2;
}
}  // namespace

bool isResetSysEx(const uint8_t* p, size_t n) {
    // Universal non-realtime, any device: 7E dd 09 01 (GM) or 09 03 (GM2)
    if (n == 4 && p[0] == 0x7E && p[2] == 0x09 && (p[3] == 0x01 || p[3] == 0x03))
        return true;
    // Roland GS reset, any device: 41 dd 42 12 40 00 7F 00 41
    static const uint8_t tail[] = {0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41};
    return n == 9 && p[0] == 0x41 && std::memcmp(p + 2, tail, sizeof tail) == 0;
}

bool MidiParser::feed(uint8_t b, MidiEvent& out) {
    if (b >= 0xF8) return false;  // real-time: may appear anywhere, changes nothing

    if (b & 0x80) {
        const bool endsSysex = inSysex_ && b == 0xF7;
        inSysex_ = (b == 0xF0);
        count_ = 0;
        status_ = (b < 0xF0) ? b : 0;  // system messages cancel running status
        if (b == 0xF0) sysexLen_ = 0;
        if (endsSysex && sysexLen_ <= sizeof sysex_ && isResetSysEx(sysex_, sysexLen_)) {
            out = {kReset, 0, 0};
            return true;
        }
        return false;
    }

    if (inSysex_) {
        if (sysexLen_ < sizeof sysex_) sysex_[sysexLen_] = b;
        if (sysexLen_ <= sizeof sysex_) ++sysexLen_;  // size + 1 marks "too long"
        return false;
    }
    if (!status_) return false;

    if (dataBytes(status_) == 2 && count_ == 0) {
        first_ = b;
        count_ = 1;
        return false;
    }
    out = (dataBytes(status_) == 2) ? MidiEvent{status_, first_, b}
                                    : MidiEvent{status_, b, 0};
    count_ = 0;
    return true;
}

namespace {

struct Reader {
    const uint8_t* p;
    const uint8_t* end;
    bool ok = true;

    size_t left() const { return static_cast<size_t>(end - p); }
    uint8_t u8() {
        if (p >= end) { ok = false; return 0; }
        return *p++;
    }
    uint32_t be(int n) {
        uint32_t v = 0;
        while (n--) v = (v << 8) | u8();
        return v;
    }
    uint32_t varlen() {
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) {
            const uint8_t b = u8();
            v = (v << 7) | (b & 0x7F);
            if (!(b & 0x80)) return v;
        }
        ok = false;
        return 0;
    }
    const uint8_t* take(size_t n) {
        if (n > left()) { ok = false; return nullptr; }
        const uint8_t* r = p;
        p += n;
        return r;
    }
};

struct TickEvent {
    uint64_t tick;
    uint32_t tempo;  // microseconds per quarter note; 0 if this is not a tempo change
    MidiEvent event;
};

bool readTrack(Reader r, std::vector<TickEvent>& out, uint64_t& lastTick) {
    uint64_t tick = 0;
    uint8_t running = 0;
    while (r.ok && r.left() > 0) {
        tick += r.varlen();
        uint8_t b = r.u8();
        if (b == 0xFF) {  // meta
            const uint8_t type = r.u8();
            const uint32_t len = r.varlen();
            const uint8_t* d = r.take(len);
            if (!r.ok) return false;
            running = 0;
            if (type == 0x2F) break;  // end of track
            if (type == 0x51 && len == 3) {
                const uint32_t t = (d[0] << 16) | (d[1] << 8) | d[2];
                if (t) out.push_back({tick, t, {}});
            }
        } else if (b == 0xF0 || b == 0xF7) {
            const uint32_t len = r.varlen();
            const uint8_t* d = r.take(len);
            if (!r.ok) return false;
            running = 0;
            if (b == 0xF0 && len > 1 && d[len - 1] == 0xF7 && isResetSysEx(d, len - 1))
                out.push_back({tick, 0, {kReset, 0, 0}});
        } else {
            uint8_t d1;
            if (b & 0x80) {
                if (b >= 0xF0) return false;
                running = b;
                d1 = r.u8();
            } else {
                if (!running) return false;
                d1 = b;
            }
            const uint8_t d2 = dataBytes(running) == 2 ? r.u8() : 0;
            if (!r.ok || (d1 | d2) & 0x80) return false;
            out.push_back({tick, 0, {running, d1, d2}});
        }
    }
    lastTick = std::max(lastTick, tick);
    return r.ok;
}

}  // namespace

bool loadSmf(const uint8_t* data, size_t size, int sampleRate, Song& out) {
    if (!data || sampleRate <= 0) return false;
    Reader r{data, data + size};
    const uint8_t* id = r.take(4);
    if (!id || std::memcmp(id, "MThd", 4) != 0) return false;
    const uint32_t headerLen = r.be(4);
    if (!r.ok || headerLen < 6) return false;
    const uint32_t format = r.be(2), tracks = r.be(2), division = r.be(2);
    r.take(headerLen - 6);
    if (!r.ok || format > 1 || division == 0) return false;

    std::vector<TickEvent> ticks;
    uint64_t lastTick = 0;
    for (uint32_t found = 0; found < tracks;) {
        const uint8_t* chunk = r.take(4);
        const uint32_t len = r.be(4);
        const uint8_t* body = r.take(len);
        if (!r.ok) return false;
        if (std::memcmp(chunk, "MTrk", 4) != 0) continue;  // skip unknown chunks
        if (!readTrack(Reader{body, body + len}, ticks, lastTick)) return false;
        ++found;
    }
    std::stable_sort(ticks.begin(), ticks.end(),
                     [](const TickEvent& a, const TickEvent& b) { return a.tick < b.tick; });

    const bool smpte = (division & 0x8000) != 0;
    double secondsPerTick;
    if (smpte) {
        const int fps = 256 - static_cast<int>(division >> 8);
        const int sub = division & 0xFF;
        if (fps <= 0 || sub == 0) return false;
        secondsPerTick = 1.0 / ((fps == 29 ? 30000.0 / 1001.0 : fps) * sub);
    } else {
        secondsPerTick = 500000e-6 / division;  // default 120 BPM
    }

    Song song;
    song.sampleRate = sampleRate;
    double seconds = 0;
    uint64_t prev = 0;
    auto frameAt = [&](uint64_t tick) {
        seconds += static_cast<double>(tick - prev) * secondsPerTick;
        prev = tick;
        return static_cast<uint64_t>(seconds * sampleRate + 0.5);
    };
    for (const TickEvent& t : ticks) {
        const uint64_t frame = frameAt(t.tick);
        if (t.tempo) {
            if (!smpte) secondsPerTick = t.tempo * 1e-6 / division;
        } else {
            song.events.push_back({frame, t.event});
        }
    }
    song.lengthFrames = frameAt(lastTick);
    out = std::move(song);
    return true;
}

}  // namespace gsynth
