// Synth, parser and real-time safety tests.
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <new>
#include <string>
#include <thread>
#include <vector>

#include "audio/synth.hpp"
#include "test_audio_soundfont.hpp"

using namespace gsynth;

static std::atomic<bool> gCount{false};
static std::atomic<int> gAllocs{0};
#ifdef GSYNTH_WRAP_MALLOC
extern "C" {
void* __real_malloc(size_t);
void* __real_realloc(void*, size_t);
void __real_free(void*);
void* __wrap_malloc(size_t n) { if (gCount) ++gAllocs; return __real_malloc(n); }
void* __wrap_realloc(void* p, size_t n) { if (gCount) ++gAllocs; return __real_realloc(p, n); }
void __wrap_free(void* p) { if (gCount && p) ++gAllocs; __real_free(p); }
}
#endif

static int gFailures = 0;
#define CHECK(x) do { if (!(x)) { ++gFailures; std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

// ---- helpers ------------------------------------------------------------
static std::vector<float> run(Synth& s, int frames) {
    std::vector<float> b(frames * 2, 9.0f);  // dirty on purpose
    s.render(b.data(), frames);
    return b;
}
static int crossings(const std::vector<float>& b) {  // upward, left channel
    int n = 0;
    for (size_t i = 2; i < b.size(); i += 2) n += b[i - 2] < 0 && b[i] >= 0;
    return n;
}
static float peak(const std::vector<float>& b) {
    float p = 0;
    for (float v : b) p = std::max(p, std::fabs(v));
    return p;
}
static std::vector<MidiEvent> parse(const Bytes& in) {
    MidiParser p;
    std::vector<MidiEvent> out;
    MidiEvent e;
    for (uint8_t b : in) if (p.feed(b, e)) out.push_back(e);
    return out;
}
static Bytes smf(const Bytes& track, int division = 480) {
    Bytes f;
    auto be = [&](uint32_t v, int n) { while (n--) f.push_back((v >> (8 * n)) & 0xFF); };
    tag(f, "MThd"); be(6, 4); be(0, 2); be(1, 2); be(division, 2);
    tag(f, "MTrk"); be(track.size(), 4);
    f.insert(f.end(), track.begin(), track.end());
    return f;
}

int main() {
    const char* sf = "test_audio_synth.sf2";
    writeSoundFont(sf);

    // parser: running status, real-time byte mid-message, one-byte messages
    auto e = parse({0x90, 60, 0xF8, 100, 62, 100, 0xC1, 5, 6});
    CHECK(e.size() == 4);
    CHECK(e.size() == 4 && e[0].d1 == 60 && e[0].d2 == 100 && e[1].d1 == 62 && e[3].d1 == 6);
    // resets; other SysEx ignored; system messages cancel running status
    e = parse({0xF0, 0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0xF7});
    CHECK(e.size() == 1 && e[0].status == kReset);
    e = parse({0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7});
    CHECK(e.size() == 1 && e[0].status == kReset);
    CHECK(parse({0xF0, 1, 2, 3, 0xF7, 60, 100}).empty());
    CHECK(parse({0x90, 60, 100, 0xF2, 1, 2}).size() == 1);

    // SMF: tempo change and exact frame times
    Song song;
    Bytes file = smf({0, 0x90, 69, 100,  0x83, 0x60, 0xFF, 0x51, 3, 0x0F, 0x42, 0x40,
                      0x83, 0x60, 0x80, 69, 0,  0, 0xFF, 0x2F, 0});
    CHECK(loadSmf(file.data(), file.size(), 48000, song));
    CHECK(song.events.size() == 2 && song.events[0].frame == 0);
    CHECK(song.events.size() == 2 && song.events[1].frame == 24000 + 48000);
    CHECK(song.lengthFrames == 72000);
    for (size_t n = 0; n + 1 < file.size(); ++n) {  // every truncation is rejected
        Song t;
        CHECK(!loadSmf(file.data(), n, 48000, t));
    }

    Synth s;
    CHECK(!s.load("missing.sf2", 48000));
    CHECK(peak(run(s, 64)) == 0);  // silent, not garbage, before load
    CHECK(s.load(sf, 48000, 0.0f, 8));
    CHECK(peak(run(s, 512)) == 0);  // overwrites the dirty buffer

    // bank select: CC0 is the variation, CC32 must not change it
    auto tone = [&](std::initializer_list<MidiEvent> setup, int ch) {
        s.send({kReset});
        run(s, 4800);
        for (auto& m : setup) s.send(m);
        s.send({uint8_t(0x90 | ch), 71, 127});
        return crossings(run(s, 4800));  // 0.1 s: 48 cycles at 480 Hz
    };
    const int base = tone({}, 0);
    const int var = tone({{0xB0, 0, 8}, {0xB0, 32, 2}, {0xC0, 0, 0}}, 0);
    const int drum = tone({}, 9);
    CHECK(std::abs(base - 48) <= 1);
    CHECK(std::abs(var - 96) <= 2);
    CHECK(s.presetBank(0) == 0);  // after the reset inside tone(9)
    CHECK(std::abs(drum - 192) <= 3);
    CHECK(std::abs(tone({{0xB0, 0, 99}, {0xC0, 0, 0}}, 0) - 48) <= 1);  // missing bank

    // Reset All Controllers keeps the bank
    s.send({0xB0, 0, 8});
    s.send({0xB0, 121, 0});
    run(s, 64);
    CHECK(s.presetBank(0) == 8);

    // sample-accurate start in the middle of a block
    Song late;
    late.sampleRate = 48000;
    late.events = {{300, {0x90, 71, 127}}};
    late.lengthFrames = 2000;
    s.send({kReset});
    run(s, 4800);
    CHECK(s.play(late));
    auto b = run(s, 1024);
    CHECK(peak(std::vector<float>(b.begin(), b.begin() + 600)) == 0);
    CHECK(peak(std::vector<float>(b.begin() + 600, b.begin() + 800)) > 0);
    run(s, 4800);
    CHECK(s.activeVoices() == 0);  // song end releases everything

    Song other = late;
    other.sampleRate = 44100;
    CHECK(!s.play(other));

    // looping restarts
    Song loop = late;
    loop.loop = true;
    s.play(loop);
    run(s, 10000);
    CHECK(peak(run(s, 2000)) > 0);
    s.stop();
    run(s, 4800);
    CHECK(s.activeVoices() == 0);

    // voice limit holds
    for (int k = 40; k < 60; ++k) s.send({0x90, uint8_t(k), 100});
    run(s, 64);
    CHECK(s.activeVoices() == 8);

    // a loud chord stays inside full scale
    Synth loud;
    CHECK(loud.load(sf, 48000, 12.0f));
    for (int k = 60; k < 80; ++k) loud.send({0x90, uint8_t(k), 127});
    const float top = peak(run(loud, 4800));
    CHECK(top > 0.8f && top <= 1.0f);

    // shared samples, volume and pause
    {
        auto owner = std::make_unique<Synth>();
        CHECK(owner->load(sf, 48000));
        Synth shared;
        CHECK(shared.loadShared(*owner));
        owner.reset();  // the copy keeps the samples alive
        shared.send({0x90, 71, 127});
        CHECK(peak(run(shared, 4800)) > 0);
        shared.setPaused(true);
        run(shared, 512);
        CHECK(peak(run(shared, 512)) == 0);
        shared.setPaused(false);
        CHECK(peak(run(shared, 4800)) > 0);
        shared.setVolume(0);
        run(shared, 512);
        CHECK(peak(run(shared, 512)) == 0);
    }

    // queue overflow releases notes rather than leaving them stuck
    for (int i = 0; i < 2000; ++i) s.send({0x90, 60, 100});
    run(s, 4800);
    run(s, 4800);
    CHECK(s.activeVoices() == 0);

    // no heap use while rendering, including notes, controllers, resets and songs
    // A fresh instance, so earlier tests cannot have grown anything already.
    std::vector<float> buf(1024);
    Synth fresh;
    CHECK(fresh.load(sf, 48000));
    fresh.play(loop);
    gCount = true;
    for (int i = 0; i < 500; ++i) {
        fresh.send({uint8_t(0x90 | (i % 16)), uint8_t(i % 128), 100});
        fresh.send({uint8_t(0xB0 | (i % 16)), uint8_t(i % 128), 64});
        fresh.send({uint8_t(0xC0 | (i % 16)), uint8_t(i % 128), 0});
        fresh.send({uint8_t(0xE0 | (i % 16)), 0, uint8_t(i % 128)});
        if (i % 97 == 0) fresh.send({kReset});
        fresh.render(buf.data(), 512);
    }
    gCount = false;
    CHECK(gAllocs == 0);

    // producer and audio threads together
    std::atomic<bool> done{false};
    std::thread producer([&] {
        for (int i = 0; i < 100000; ++i) s.send({0x90, uint8_t(i % 128), uint8_t(i % 2 ? 100 : 0)});
        done = true;
    });
    while (!done) s.render(buf.data(), 128);
    producer.join();

    std::remove(sf);
    std::printf("%s (%d failures)\n", gFailures ? "FAILED" : "PASSED", gFailures);
    return gFailures ? 1 : 0;
}
