// Writes a tiny SoundFont so the audio tests need no external assets.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <vector>

using Bytes = std::vector<uint8_t>;
// ---- minimal SF2 writer -------------------------------------------------
inline void le(Bytes& b, uint32_t v, int n) { while (n--) { b.push_back(v & 0xFF); v >>= 8; } }
inline void tag(Bytes& b, const char* s) { b.insert(b.end(), s, s + 4); }
inline void name(Bytes& b, const char* s) {
    char n[20] = {};
    std::strncpy(n, s, 19);
    b.insert(b.end(), n, n + 20);
}
inline void chunk(Bytes& out, const char* id, const Bytes& body) {
    tag(out, id); le(out, body.size(), 4); out.insert(out.end(), body.begin(), body.end());
}

// Three presets playing one looped sine, told apart by pitch:
// bank 0 (as recorded), bank 8 (+12 semitones), bank 128 drums (+24).
inline void writeSoundFont(const char* path) {
    Bytes smpl, phdr, pbag, pmod(10, 0), pgen, inst, ibag, imod(10, 0), igen, shdr;
    const int len = 1000;  // 10 cycles of 480 Hz at 48 kHz
    for (int i = 0; i < len + 46; ++i)
        le(smpl, i < len ? uint16_t(int16_t(12000 * std::sin(2 * 3.14159265358979 * i / 100))) : 0, 2);
    const int banks[] = {0, 128, 8}, tune[] = {0, 24, 12};
    for (int i = 0; i < 3; ++i) {
        name(phdr, "p"); le(phdr, 0, 2); le(phdr, banks[i], 2); le(phdr, i, 2); le(phdr, 0, 12);
        le(pbag, i, 2); le(pbag, 0, 2);
        le(pgen, 41, 2); le(pgen, i, 2);                 // instrument
        name(inst, "i"); le(inst, i, 2);
        le(ibag, i * 3, 2); le(ibag, 0, 2);
        le(igen, 51, 2); le(igen, tune[i], 2);           // coarseTune
        le(igen, 54, 2); le(igen, 1, 2);                 // loop
        le(igen, 53, 2); le(igen, 0, 2);                 // sample
    }
    name(phdr, "EOP"); le(phdr, 0, 4); le(phdr, 3, 2); le(phdr, 0, 12);
    le(pbag, 3, 2); le(pbag, 0, 2); le(pgen, 0, 4);
    name(inst, "EOI"); le(inst, 3, 2);
    le(ibag, 9, 2); le(ibag, 0, 2); le(igen, 0, 4);
    name(shdr, "sine"); le(shdr, 0, 4); le(shdr, len, 4); le(shdr, 0, 4); le(shdr, len, 4);
    le(shdr, 48000, 4); le(shdr, 71, 1); le(shdr, 0, 1); le(shdr, 0, 2); le(shdr, 1, 2);
    name(shdr, "EOS"); le(shdr, 0, 26);

    Bytes sdta, pdta, riff, file;
    tag(sdta, "sdta"); chunk(sdta, "smpl", smpl);
    tag(pdta, "pdta");
    chunk(pdta, "phdr", phdr); chunk(pdta, "pbag", pbag); chunk(pdta, "pmod", pmod);
    chunk(pdta, "pgen", pgen); chunk(pdta, "inst", inst); chunk(pdta, "ibag", ibag);
    chunk(pdta, "imod", imod); chunk(pdta, "igen", igen); chunk(pdta, "shdr", shdr);
    tag(riff, "sfbk"); chunk(riff, "LIST", sdta); chunk(riff, "LIST", pdta);
    chunk(file, "RIFF", riff);
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(file.data()), file.size());
}

