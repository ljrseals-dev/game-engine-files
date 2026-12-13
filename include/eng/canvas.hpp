#pragma once
// Tiny software renderer: RGB canvas, anti-aliased primitives, 3x5 bitmap font. No dependencies.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace eng {

struct Color { float r = 0, g = 0, b = 0; };  // 0..1
inline Color RGB(int r, int g, int b) { return {r / 255.0f, g / 255.0f, b / 255.0f}; }
inline Color Mix(const Color& a, const Color& b, float t) {
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

namespace col {  // dark-viewport palette: slate canvas, coral heroes, gold joints, teal trails
inline Color Bg()    { return RGB(24, 28, 34); }
inline Color Grid()  { return RGB(120, 140, 160); }
inline Color Coral() { return RGB(255, 94, 66); }
inline Color Gold()  { return RGB(255, 200, 48); }
inline Color Teal()  { return RGB(52, 196, 208); }
inline Color Text()  { return RGB(228, 233, 240); }
inline Color Dim()   { return RGB(128, 140, 154); }
inline Color Black() { return RGB(0, 0, 0); }
}  // namespace col

// A viewport: pixel rect on the canvas + a 2D camera (world point at center, pixels per world unit).
struct View {
    int x = 0, y = 0, w = 0, h = 0;
    float cx = 0, cy = 0, ppu = 30;
    Color bg = col::Bg();
    bool grid = true;
    float SX(float wx) const { return x + w * 0.5f + (wx - cx) * ppu; }
    float SY(float wy) const { return y + h * 0.5f - (wy - cy) * ppu; }
};

struct IRect { int x0, y0, x1, y1; };

class Canvas {
public:
    Canvas(int w, int h) : w_(w), h_(h), px_((size_t)w * (size_t)h * 3, 0) { clip_ = {0, 0, w, h}; }
    int Width() const { return w_; }
    int Height() const { return h_; }
    const uint8_t* Data() const { return px_.data(); }

    void SetClip(IRect r) { clip_ = {std::max(0, r.x0), std::max(0, r.y0), std::min(w_, r.x1), std::min(h_, r.y1)}; }
    void ResetClip() { clip_ = {0, 0, w_, h_}; }

    void Clear(const Color& c) {
        for (size_t i = 0; i < px_.size(); i += 3) { px_[i] = Q(c.r * 255); px_[i + 1] = Q(c.g * 255); px_[i + 2] = Q(c.b * 255); }
    }
    void Pixel(int x, int y, uint8_t& r, uint8_t& g, uint8_t& b) const {
        const uint8_t* p = &px_[((size_t)y * w_ + x) * 3]; r = p[0]; g = p[1]; b = p[2];
    }
    void Blend(int x, int y, const Color& c, float a) {
        if (x < clip_.x0 || x >= clip_.x1 || y < clip_.y0 || y >= clip_.y1 || a <= 0) return;
        if (a > 1) a = 1;
        uint8_t* p = &px_[((size_t)y * w_ + x) * 3];
        p[0] = Q(p[0] + (c.r * 255 - p[0]) * a);
        p[1] = Q(p[1] + (c.g * 255 - p[1]) * a);
        p[2] = Q(p[2] + (c.b * 255 - p[2]) * a);
    }

    void FillRect(int x, int y, int w, int h, const Color& c, float a = 1) {
        int x0 = std::max(x, clip_.x0), y0 = std::max(y, clip_.y0), x1 = std::min(x + w, clip_.x1), y1 = std::min(y + h, clip_.y1);
        for (int yy = y0; yy < y1; ++yy) for (int xx = x0; xx < x1; ++xx) Blend(xx, yy, c, a);
    }
    void StrokeRect(int x, int y, int w, int h, const Color& c, float a = 1) {
        FillRect(x, y, w, 1, c, a); FillRect(x, y + h - 1, w, 1, c, a);
        FillRect(x, y, 1, h, c, a); FillRect(x + w - 1, y, 1, h, c, a);
    }
    void FillCircle(float cx, float cy, float r, const Color& c, float a = 1) {
        for (int y = Lo(cy - r - 1, clip_.y0); y < Hi(cy + r + 1, clip_.y1); ++y)
            for (int x = Lo(cx - r - 1, clip_.x0); x < Hi(cx + r + 1, clip_.x1); ++x) {
                float d = std::hypot(x + 0.5f - cx, y + 0.5f - cy);
                Blend(x, y, c, a * Cov(r + 0.5f - d));
            }
    }
    void RingCircle(float cx, float cy, float r, float thickness, const Color& c, float a = 1) {
        for (int y = Lo(cy - r - thickness - 1, clip_.y0); y < Hi(cy + r + thickness + 1, clip_.y1); ++y)
            for (int x = Lo(cx - r - thickness - 1, clip_.x0); x < Hi(cx + r + thickness + 1, clip_.x1); ++x) {
                float d = std::fabs(std::hypot(x + 0.5f - cx, y + 0.5f - cy) - r);
                Blend(x, y, c, a * Cov(thickness * 0.5f + 0.5f - d));
            }
    }
    // rx is the radius along the ellipse's local x axis, rotated by `angle` radians (screen space).
    void FillEllipse(float cx, float cy, float rx, float ry, float angle, const Color& c, float a = 1) {
        if (rx < 0.25f || ry < 0.25f) return;
        float R = std::max(rx, ry) + 2, ca = std::cos(angle), sa = std::sin(angle), m = std::min(rx, ry);
        for (int y = Lo(cy - R, clip_.y0); y < Hi(cy + R, clip_.y1); ++y)
            for (int x = Lo(cx - R, clip_.x0); x < Hi(cx + R, clip_.x1); ++x) {
                float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
                float lx = dx * ca + dy * sa, ly = -dx * sa + dy * ca;
                float k = std::sqrt((lx / rx) * (lx / rx) + (ly / ry) * (ly / ry));
                Blend(x, y, c, a * Cov(0.5f - (k - 1) * m));
            }
    }
    void Line(float x0, float y0, float x1, float y1, float width, const Color& c, float a = 1) {
        float pad = width * 0.5f + 1, dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
        for (int y = Lo(std::min(y0, y1) - pad, clip_.y0); y < Hi(std::max(y0, y1) + pad, clip_.y1); ++y)
            for (int x = Lo(std::min(x0, x1) - pad, clip_.x0); x < Hi(std::max(x0, x1) + pad, clip_.x1); ++x) {
                float px = x + 0.5f - x0, py = y + 0.5f - y0;
                float t = l2 > 1e-9f ? std::min(1.0f, std::max(0.0f, (px * dx + py * dy) / l2)) : 0.0f;
                float d = std::hypot(px - dx * t, py - dy * t);
                Blend(x, y, c, a * Cov(width * 0.5f + 0.5f - d));
            }
    }
    void Triangle(float ax, float ay, float bx, float by, float cx, float cy, const Color& c, float a = 1) {
        float area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
        if (std::fabs(area) < 1e-6f) return;
        float s = area > 0 ? 1.0f : -1.0f;
        float px[3] = {ax, bx, cx}, py[3] = {ay, by, cy};
        for (int y = Lo(std::min({ay, by, cy}) - 1, clip_.y0); y < Hi(std::max({ay, by, cy}) + 1, clip_.y1); ++y)
            for (int x = Lo(std::min({ax, bx, cx}) - 1, clip_.x0); x < Hi(std::max({ax, bx, cx}) + 1, clip_.x1); ++x) {
                float d = 1e9f;
                for (int i = 0; i < 3; ++i) {
                    int j = (i + 1) % 3;
                    float ex = px[j] - px[i], ey = py[j] - py[i];
                    float len = std::sqrt(ex * ex + ey * ey);
                    d = std::min(d, s * (ex * (y + 0.5f - py[i]) - ey * (x + 0.5f - px[i])) / std::max(len, 1e-6f));
                }
                Blend(x, y, c, a * Cov(0.5f + d));
            }
    }

    void Text(int x, int y, const std::string& s, int scale, const Color& c, float a = 1) {
        int cx = x;
        for (char ch : s) {
            const char* b = Glyph(ch);
            if (b) for (int r = 0; r < 5; ++r) for (int q = 0; q < 3; ++q)
                if (b[r * 3 + q] == '1') FillRect(cx + q * scale, y + r * scale, scale, scale, c, a);
            cx += 4 * scale;
        }
    }
    static int TextWidth(const std::string& s, int scale) { return s.empty() ? 0 : (int)s.size() * 4 * scale - scale; }

private:
    static uint8_t Q(float v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v + 0.5f); }
    static float Cov(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
    static int Lo(float v, int lim) { return std::max(lim, (int)std::floor(v)); }
    static int Hi(float v, int lim) { return std::min(lim, (int)std::ceil(v)); }
    static const char* Glyph(char c) {
        static const struct { char c; const char* b; } T[] = {
            {'A', "010101111101101"}, {'B', "110101110101110"}, {'C', "011100100100011"}, {'D', "110101101101110"},
            {'E', "111100110100111"}, {'F', "111100110100100"}, {'G', "011100101101011"}, {'H', "101101111101101"},
            {'I', "111010010010111"}, {'J', "001001001101010"}, {'K', "101101110101101"}, {'L', "100100100100111"},
            {'M', "101111111101101"}, {'N', "110101101101101"}, {'O', "010101101101010"}, {'P', "110101110100100"},
            {'Q', "010101101111011"}, {'R', "110101110101101"}, {'S', "011100010001110"}, {'T', "111010010010010"},
            {'U', "101101101101111"}, {'V', "101101101101010"}, {'W', "101101111111101"}, {'X', "101101010101101"},
            {'Y', "101101010010010"}, {'Z', "111001010100111"},
            {'0', "111101101101111"}, {'1', "010110010010111"}, {'2', "110001010100111"}, {'3', "110001010001110"},
            {'4', "101101111001001"}, {'5', "111100110001110"}, {'6', "011100111101111"}, {'7', "111001010010010"},
            {'8', "111101111101111"}, {'9', "111101111001110"},
            {'.', "000000000000010"}, {'=', "000111000111000"}, {'/', "001001010100100"}, {'-', "000000111000000"},
            {'&', "010101010101011"}, {':', "000010000010000"}, {',', "000000000010100"}, {'(', "010100100100010"},
            {')', "010001001001010"}, {'+', "000010111010000"}, {'%', "101001010100101"}};
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        for (auto& g : T) if (g.c == c) return g.b;
        return nullptr;
    }
    int w_, h_;
    std::vector<uint8_t> px_;
    IRect clip_;
};

inline void DrawGrid(Canvas& cv, const View& v) {
    float left = v.cx - v.w * 0.5f / v.ppu, right = v.cx + v.w * 0.5f / v.ppu;
    float bottom = v.cy - v.h * 0.5f / v.ppu, top = v.cy + v.h * 0.5f / v.ppu;
    for (int wx = (int)std::floor(left); wx <= (int)std::ceil(right); ++wx)
        cv.FillRect((int)v.SX((float)wx), v.y, 1, v.h, col::Grid(), wx == 0 ? 0.20f : 0.07f);
    for (int wy = (int)std::floor(bottom); wy <= (int)std::ceil(top); ++wy)
        cv.FillRect(v.x, (int)v.SY((float)wy), v.w, 1, col::Grid(), wy == 0 ? 0.20f : 0.07f);
}

}  // namespace eng
