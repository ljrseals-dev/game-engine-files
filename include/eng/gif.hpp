#pragma once
// Pure C++17 animated GIF89a encoder (fixed 256-color palette + LZW). No dependencies.
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace eng {

// Palette: 0..215 = 6x6x6 color cube, 216..255 = 40-step dark slate ramp (keeps the dark canvas smooth).
inline void GifPalette(uint8_t pal[768]) {
    for (int i = 0; i < 216; ++i) { pal[i * 3] = (uint8_t)((i / 36) * 51); pal[i * 3 + 1] = (uint8_t)(((i / 6) % 6) * 51); pal[i * 3 + 2] = (uint8_t)((i % 6) * 51); }
    for (int k = 0; k < 40; ++k) {
        pal[(216 + k) * 3] = (uint8_t)(10 + k * 1.1f + 0.5f);
        pal[(216 + k) * 3 + 1] = (uint8_t)(12 + k * 1.2f + 0.5f);
        pal[(216 + k) * 3 + 2] = (uint8_t)(16 + k * 1.4f + 0.5f);
    }
}
inline uint8_t GifQuantize(int r, int g, int b) {
    int cr = (r * 5 + 127) / 255, cg = (g * 5 + 127) / 255, cb = (b * 5 + 127) / 255;
    int dr = cr * 51 - r, dg = cg * 51 - g, db = cb * 51 - b;
    int bestIdx = cr * 36 + cg * 6 + cb, bestD = dr * dr + dg * dg + db * db;
    float kf = ((r - 10) / 1.1f + (g - 12) / 1.2f + (b - 16) / 1.4f) / 3.0f;
    int k = kf < 0 ? 0 : kf > 39 ? 39 : (int)(kf + 0.5f);
    int rr = (int)(10 + k * 1.1f + 0.5f) - r, rg = (int)(12 + k * 1.2f + 0.5f) - g, rb = (int)(16 + k * 1.4f + 0.5f) - b;
    if (rr * rr + rg * rg + rb * rb < bestD) bestIdx = 216 + k;
    return (uint8_t)bestIdx;
}

class GifEncoder {
public:
    std::vector<uint8_t> bytes;

    void Begin(int w, int h, int loops = 0) {
        w_ = w; h_ = h;
        for (char c : std::string("GIF89a")) bytes.push_back((uint8_t)c);
        U16(w); U16(h);
        bytes.push_back(0xF7); bytes.push_back(0); bytes.push_back(0);
        uint8_t pal[768]; GifPalette(pal);
        bytes.insert(bytes.end(), pal, pal + 768);
        bytes.push_back(0x21); bytes.push_back(0xFF); bytes.push_back(0x0B);
        for (char c : std::string("NETSCAPE2.0")) bytes.push_back((uint8_t)c);
        bytes.push_back(3); bytes.push_back(1); U16(loops); bytes.push_back(0);
    }
    void AddFrame(const uint8_t* rgb, int delayCs) {
        std::vector<uint8_t> idx((size_t)w_ * h_);
        for (size_t i = 0; i < idx.size(); ++i) idx[i] = GifQuantize(rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2]);
        bytes.push_back(0x21); bytes.push_back(0xF9); bytes.push_back(4); bytes.push_back(0x04);
        U16(delayCs); bytes.push_back(0); bytes.push_back(0);
        bytes.push_back(0x2C); U16(0); U16(0); U16(w_); U16(h_); bytes.push_back(0);
        bytes.push_back(8);
        std::vector<uint8_t> data;
        Lzw(idx, data);
        for (size_t p = 0; p < data.size(); p += 255) {
            size_t n = std::min<size_t>(255, data.size() - p);
            bytes.push_back((uint8_t)n);
            bytes.insert(bytes.end(), data.begin() + (long)p, data.begin() + (long)(p + n));
        }
        bytes.push_back(0);
        ++frames_;
    }
    void End() { bytes.push_back(0x3B); }
    int Frames() const { return frames_; }
    bool WriteFile(const std::string& path) const {
        FILE* f = std::fopen(path.c_str(), "wb");
        if (!f) return false;
        size_t n = std::fwrite(bytes.data(), 1, bytes.size(), f);
        std::fclose(f);
        return n == bytes.size();
    }

private:
    void U16(int v) { bytes.push_back((uint8_t)(v & 255)); bytes.push_back((uint8_t)((v >> 8) & 255)); }

    struct Bits {
        std::vector<uint8_t>& out; uint32_t acc = 0; int n = 0;
        void Put(uint32_t code, int size) { acc |= code << n; n += size; while (n >= 8) { out.push_back((uint8_t)(acc & 255)); acc >>= 8; n -= 8; } }
        void Flush() { if (n > 0) { out.push_back((uint8_t)(acc & 255)); acc = 0; n = 0; } }
    };
    static void Lzw(const std::vector<uint8_t>& idx, std::vector<uint8_t>& out) {
        const int kClear = 256, kEoi = 257, kSlots = 8192;
        std::vector<uint32_t> keys(kSlots, 0xFFFFFFFFu);
        std::vector<int> vals(kSlots, 0);
        int next = 258, size = 9;
        Bits bp{out};
        auto reset = [&] { std::fill(keys.begin(), keys.end(), 0xFFFFFFFFu); next = 258; size = 9; };
        auto slot = [&](uint32_t key) { uint32_t h = (key * 2654435761u) >> 19; while (keys[h] != 0xFFFFFFFFu && keys[h] != key) h = (h + 1) & (kSlots - 1); return h; };
        bp.Put(kClear, size);
        if (idx.empty()) { bp.Put(kEoi, size); bp.Flush(); return; }
        int prefix = idx[0];
        for (size_t i = 1; i < idx.size(); ++i) {
            int c = idx[i];
            uint32_t key = ((uint32_t)prefix << 8) | (uint32_t)c;
            uint32_t s = slot(key);
            if (keys[s] == key) { prefix = vals[s]; continue; }
            bp.Put((uint32_t)prefix, size);
            if (next < 4096) {
                keys[s] = key; vals[s] = next++;
                if (next - 1 == (1 << size) && size < 12) ++size;
            } else {
                bp.Put(kClear, size);
                reset();
            }
            prefix = c;
        }
        bp.Put((uint32_t)prefix, size);
        if (next == (1 << size) && size < 12) ++size;  // decoder will have grown by the time it reads EOI
        bp.Put(kEoi, size);
        bp.Flush();
    }
    int w_ = 0, h_ = 0, frames_ = 0;
};

}  // namespace eng
