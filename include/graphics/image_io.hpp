#pragma once
// Image export/import limited to what is actually implemented:
//   PPM (P6)  : encode + decode
//   PNG       : encode (8-bit RGB, uncompressed "stored" deflate) + decode of that same subset only
//   GIF89a    : decode of images produced by eng::GifEncoder-style files (LZW, global palette), for verification
// Any other variant is reported as ErrorCode::Unsupported, never guessed.
#include <cstdint>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "core/result.hpp"

namespace ue::graphics {

struct Image8 {
    int width = 0, height = 0;
    std::vector<std::uint8_t> rgb;  // packed RGB, row-major
    bool Valid() const { return width > 0 && height > 0 && rgb.size() == (size_t)width * (size_t)height * 3; }
};

inline core::Status WriteFile(const std::string& path, const std::vector<std::uint8_t>& bytes) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return core::Status(core::ErrorCode::IoError, "cannot open '" + path + "' for writing");
    size_t n = bytes.empty() ? 0 : std::fwrite(bytes.data(), 1, bytes.size(), f);
    bool closed = std::fclose(f) == 0;
    if (n != bytes.size() || !closed) return core::Status(core::ErrorCode::IoError, "short write to '" + path + "'");
    return core::Status::Ok();
}
inline core::Result<std::vector<std::uint8_t>> ReadFile(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return core::Result<std::vector<std::uint8_t>>(core::ErrorCode::IoError, "cannot open '" + path + "'");
    std::vector<std::uint8_t> b; std::uint8_t buf[65536]; size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) b.insert(b.end(), buf, buf + n);
    std::fclose(f);
    return b;
}

// ---- PPM ----
inline core::Result<std::vector<std::uint8_t>> EncodePpm(const Image8& im) {
    if (!im.Valid()) return core::Result<std::vector<std::uint8_t>>(core::ErrorCode::InvalidArgument, "invalid image");
    std::string h = "P6\n" + std::to_string(im.width) + " " + std::to_string(im.height) + "\n255\n";
    std::vector<std::uint8_t> b(h.begin(), h.end());
    b.insert(b.end(), im.rgb.begin(), im.rgb.end());
    return b;
}
inline core::Result<Image8> DecodePpm(const std::vector<std::uint8_t>& b) {
    size_t pos = 0;
    auto token = [&](std::string& t) {
        t.clear();
        while (pos < b.size()) {
            if (b[pos] == '#') { while (pos < b.size() && b[pos] != '\n') ++pos; }
            else if (b[pos] == ' ' || b[pos] == '\n' || b[pos] == '\t' || b[pos] == '\r') ++pos;
            else break;
        }
        while (pos < b.size() && !(b[pos] == ' ' || b[pos] == '\n' || b[pos] == '\t' || b[pos] == '\r')) t += (char)b[pos++];
        return !t.empty();
    };
    std::string magic, ws, hs, ms;
    if (!token(magic) || magic != "P6") return core::Result<Image8>(core::ErrorCode::Unsupported, "only binary P6 PPM is supported");
    if (!token(ws) || !token(hs) || !token(ms)) return core::Result<Image8>(core::ErrorCode::ParseError, "truncated PPM header");
    long w = std::atol(ws.c_str()), h = std::atol(hs.c_str()), mx = std::atol(ms.c_str());
    if (w < 1 || h < 1 || w > 16384 || h > 16384) return core::Result<Image8>(core::ErrorCode::OutOfRange, "bad PPM dimensions");
    if (mx != 255) return core::Result<Image8>(core::ErrorCode::Unsupported, "only maxval 255 is supported");
    ++pos;  // single whitespace after maxval
    size_t need = (size_t)w * (size_t)h * 3;
    if (b.size() < pos || b.size() - pos < need) return core::Result<Image8>(core::ErrorCode::ParseError, "PPM pixel data truncated");
    Image8 im; im.width = (int)w; im.height = (int)h; im.rgb.assign(b.begin() + (long)pos, b.begin() + (long)(pos + need));
    return im;
}

// ---- PNG (stored deflate) ----
namespace detail {
inline std::uint32_t Crc32(const std::uint8_t* d, size_t n, std::uint32_t crc = 0) {
    static std::uint32_t table[256]; static bool init = false;
    if (!init) { for (std::uint32_t i = 0; i < 256; ++i) { std::uint32_t c = i; for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1; table[i] = c; } init = true; }
    crc = ~crc;
    for (size_t i = 0; i < n; ++i) crc = table[(crc ^ d[i]) & 0xFF] ^ (crc >> 8);
    return ~crc;
}
inline std::uint32_t Adler32(const std::uint8_t* d, size_t n) {
    std::uint32_t a = 1, b = 0;
    for (size_t i = 0; i < n; ++i) { a = (a + d[i]) % 65521u; b = (b + a) % 65521u; }
    return (b << 16) | a;
}
inline void Be32(std::vector<std::uint8_t>& v, std::uint32_t x) { v.push_back((std::uint8_t)(x >> 24)); v.push_back((std::uint8_t)(x >> 16)); v.push_back((std::uint8_t)(x >> 8)); v.push_back((std::uint8_t)x); }
inline void Chunk(std::vector<std::uint8_t>& out, const char type[4], const std::vector<std::uint8_t>& data) {
    Be32(out, (std::uint32_t)data.size());
    std::vector<std::uint8_t> td(type, type + 4); td.insert(td.end(), data.begin(), data.end());
    out.insert(out.end(), td.begin(), td.end());
    Be32(out, Crc32(td.data(), td.size()));
}
inline std::uint32_t ReadBe32(const std::uint8_t* p) { return ((std::uint32_t)p[0] << 24) | ((std::uint32_t)p[1] << 16) | ((std::uint32_t)p[2] << 8) | p[3]; }
}  // namespace detail

inline core::Result<std::vector<std::uint8_t>> EncodePng(const Image8& im) {
    using namespace detail;
    if (!im.Valid()) return core::Result<std::vector<std::uint8_t>>(core::ErrorCode::InvalidArgument, "invalid image");
    std::vector<std::uint8_t> raw;  // scanlines with filter byte 0
    raw.reserve((size_t)im.height * ((size_t)im.width * 3 + 1));
    for (int y = 0; y < im.height; ++y) { raw.push_back(0); raw.insert(raw.end(), im.rgb.begin() + (long)((size_t)y * im.width * 3), im.rgb.begin() + (long)((size_t)(y + 1) * im.width * 3)); }
    std::vector<std::uint8_t> z = {0x78, 0x01};
    size_t pos = 0;
    do {
        size_t n = std::min<size_t>(65535, raw.size() - pos);
        bool last = pos + n == raw.size();
        z.push_back(last ? 1 : 0);
        z.push_back((std::uint8_t)(n & 255)); z.push_back((std::uint8_t)(n >> 8));
        z.push_back((std::uint8_t)(~n & 255)); z.push_back((std::uint8_t)((~n >> 8) & 255));
        z.insert(z.end(), raw.begin() + (long)pos, raw.begin() + (long)(pos + n));
        pos += n;
    } while (pos < raw.size());
    Be32(z, Adler32(raw.data(), raw.size()));
    std::vector<std::uint8_t> out = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    std::vector<std::uint8_t> ihdr; Be32(ihdr, (std::uint32_t)im.width); Be32(ihdr, (std::uint32_t)im.height);
    ihdr.push_back(8); ihdr.push_back(2); ihdr.push_back(0); ihdr.push_back(0); ihdr.push_back(0);
    Chunk(out, "IHDR", ihdr); Chunk(out, "IDAT", z); Chunk(out, "IEND", {});
    return out;
}

// Decodes only PNGs shaped like EncodePng's output (RGB8, filter 0, stored deflate). CRC and Adler are verified.
inline core::Result<Image8> DecodePng(const std::vector<std::uint8_t>& b) {
    using namespace detail;
    using R = core::Result<Image8>;
    static const std::uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    if (b.size() < 8 || !std::equal(sig, sig + 8, b.begin())) return R(core::ErrorCode::ParseError, "not a PNG");
    size_t pos = 8; int w = 0, h = 0; std::vector<std::uint8_t> idat; bool gotEnd = false;
    while (pos + 12 <= b.size()) {
        std::uint32_t len = ReadBe32(&b[pos]);
        if (len > b.size() || pos + 12 + len > b.size()) return R(core::ErrorCode::ParseError, "truncated chunk");
        const std::uint8_t* type = &b[pos + 4];
        if (Crc32(type, 4 + len) != ReadBe32(&b[pos + 8 + len])) return R(core::ErrorCode::ParseError, "chunk CRC mismatch");
        const std::uint8_t* d = &b[pos + 8];
        if (std::equal(type, type + 4, "IHDR")) {
            if (len != 13) return R(core::ErrorCode::ParseError, "bad IHDR");
            w = (int)ReadBe32(d); h = (int)ReadBe32(d + 4);
            if (d[8] != 8 || d[9] != 2 || d[10] != 0 || d[11] != 0 || d[12] != 0) return R(core::ErrorCode::Unsupported, "only 8-bit RGB, non-interlaced PNG is supported");
        } else if (std::equal(type, type + 4, "IDAT")) idat.insert(idat.end(), d, d + len);
        else if (std::equal(type, type + 4, "IEND")) { gotEnd = true; break; }
        pos += 12 + len;
    }
    if (!gotEnd || w < 1 || h < 1 || w > 16384 || h > 16384) return R(core::ErrorCode::ParseError, "missing or invalid IHDR/IEND");
    if (idat.size() < 6 || idat[0] != 0x78) return R(core::ErrorCode::Unsupported, "unsupported zlib header");
    std::vector<std::uint8_t> raw; size_t p = 2;
    for (;;) {
        if (p + 5 > idat.size()) return R(core::ErrorCode::ParseError, "truncated deflate stream");
        std::uint8_t hdr = idat[p]; if ((hdr & 6) != 0) return R(core::ErrorCode::Unsupported, "compressed deflate blocks are not supported");
        size_t n = idat[p + 1] | ((size_t)idat[p + 2] << 8), nn = idat[p + 3] | ((size_t)idat[p + 4] << 8);
        if ((n ^ 0xFFFF) != nn || p + 5 + n > idat.size()) return R(core::ErrorCode::ParseError, "bad stored block");
        raw.insert(raw.end(), idat.begin() + (long)(p + 5), idat.begin() + (long)(p + 5 + n));
        p += 5 + n;
        if (hdr & 1) break;
    }
    if (p + 4 != idat.size() || Adler32(raw.data(), raw.size()) != ReadBe32(&idat[p])) return R(core::ErrorCode::ParseError, "Adler-32 mismatch");
    size_t stride = (size_t)w * 3 + 1;
    if (raw.size() != stride * (size_t)h) return R(core::ErrorCode::ParseError, "wrong decompressed size");
    Image8 im; im.width = w; im.height = h; im.rgb.reserve((size_t)w * h * 3);
    for (int y = 0; y < h; ++y) {
        if (raw[(size_t)y * stride] != 0) return R(core::ErrorCode::Unsupported, "PNG row filters other than None are not supported");
        im.rgb.insert(im.rgb.end(), raw.begin() + (long)((size_t)y * stride + 1), raw.begin() + (long)((size_t)(y + 1) * stride));
    }
    return im;
}

// ---- GIF (verification decoder) ----
struct GifDecoded {
    int width = 0, height = 0;
    std::vector<std::uint8_t> palette;                 // 768 bytes (global table)
    std::vector<std::vector<std::uint8_t>> frames;     // palette indices, width*height each
    std::vector<int> delaysCs;
};
inline core::Result<GifDecoded> DecodeGif(const std::vector<std::uint8_t>& b) {
    using R = core::Result<GifDecoded>;
    if (b.size() < 13 || std::string(b.begin(), b.begin() + 6) != "GIF89a") return R(core::ErrorCode::ParseError, "not a GIF89a");
    GifDecoded g; g.width = b[6] | (b[7] << 8); g.height = b[8] | (b[9] << 8);
    if (g.width < 1 || g.height < 1) return R(core::ErrorCode::ParseError, "bad GIF size");
    size_t p = 13;
    if (!(b[10] & 0x80)) return R(core::ErrorCode::Unsupported, "global colour table required");
    size_t ct = (size_t)3 << ((b[10] & 7) + 1);
    if (p + ct > b.size()) return R(core::ErrorCode::ParseError, "truncated palette");
    g.palette.assign(b.begin() + (long)p, b.begin() + (long)(p + ct)); p += ct;
    int delay = 0;
    while (p < b.size()) {
        std::uint8_t t = b[p++];
        if (t == 0x3B) return g;
        if (t == 0x21) {
            if (p >= b.size()) break;
            std::uint8_t label = b[p++];
            while (p < b.size() && b[p] != 0) {
                size_t n = b[p];
                if (label == 0xF9 && n >= 4 && p + 4 < b.size()) delay = b[p + 2] | (b[p + 3] << 8);
                p += 1 + n;
            }
            ++p; continue;
        }
        if (t != 0x2C) return R(core::ErrorCode::ParseError, "unexpected block");
        if (p + 9 > b.size()) break;
        int fw = b[p + 4] | (b[p + 5] << 8), fh = b[p + 6] | (b[p + 7] << 8);
        if (fw != g.width || fh != g.height || (b[p + 8] & 0x80)) return R(core::ErrorCode::Unsupported, "sub-image / local palette frames are not supported");
        p += 9;
        if (p >= b.size()) break;
        int minCode = b[p++]; if (minCode < 2 || minCode > 8) return R(core::ErrorCode::ParseError, "bad LZW code size");
        std::vector<std::uint8_t> data;
        while (p < b.size() && b[p] != 0) { size_t n = b[p]; if (p + 1 + n > b.size()) return R(core::ErrorCode::ParseError, "truncated sub-block"); data.insert(data.end(), b.begin() + (long)(p + 1), b.begin() + (long)(p + 1 + n)); p += 1 + n; }
        ++p;
        const int clear = 1 << minCode, eoi = clear + 1;
        std::vector<std::uint16_t> prefix(4096); std::vector<std::uint8_t> suffix(4096);
        std::vector<std::uint8_t> out; out.reserve((size_t)fw * fh);
        int size = minCode + 1, next = eoi + 1, prev = -1; std::uint32_t acc = 0; int nb = 0; size_t di = 0;
        for (;;) {
            while (nb < size && di < data.size()) { acc |= (std::uint32_t)data[di++] << nb; nb += 8; }
            if (nb < size) return R(core::ErrorCode::ParseError, "LZW stream ended before EOI");
            int code = (int)(acc & ((1u << size) - 1)); acc >>= size; nb -= size;
            if (code == clear) { size = minCode + 1; next = eoi + 1; prev = -1; continue; }
            if (code == eoi) break;
            int cur = code;
            if (code >= next && (prev < 0 || code > next)) return R(core::ErrorCode::ParseError, "bad LZW code");
            // standard decode: walk chain from `cur` (or prev for the KwKwK case)
            std::vector<std::uint8_t> str;
            int walk = code >= next ? prev : cur;
            while (walk >= clear) { str.push_back(suffix[(size_t)walk]); walk = prefix[(size_t)walk]; }
            str.push_back((std::uint8_t)walk);
            std::reverse(str.begin(), str.end());
            if (code >= next) str.push_back(str[0]);
            out.insert(out.end(), str.begin(), str.end());
            if (prev >= 0 && next < 4096) { prefix[(size_t)next] = (std::uint16_t)prev; suffix[(size_t)next] = str[0]; ++next; if (next == (1 << size) && size < 12) ++size; }
            prev = code;
            if (out.size() > (size_t)fw * fh) return R(core::ErrorCode::ParseError, "LZW output overruns the frame");
        }
        if (out.size() != (size_t)fw * fh) return R(core::ErrorCode::ParseError, "LZW output size mismatch");
        g.frames.push_back(std::move(out)); g.delaysCs.push_back(delay);
    }
    return R(core::ErrorCode::ParseError, "missing GIF trailer");
}

}  // namespace ue::graphics
