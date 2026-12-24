#pragma once
// Software rasterisation primitives. Everything samples at pixel centres (x+0.5, y+0.5) with half-open coverage
// rules, so adjacent shapes tile without gaps or double-blending. All functions clip to the target rectangle, ignore
// non-finite geometry and bound their work by the clipped area.
#include <algorithm>
#include <cmath>
#include <vector>
#include "core/math.hpp"
#include "graphics/procedural_texture.hpp"
#include "graphics/framebuffer.hpp"

namespace ue::graphics::raster {

using core::Vec2;

struct Target {
    Framebuffer* fb = nullptr;
    IRect clip;  // already intersected with the framebuffer bounds
    static Target Make(Framebuffer& fb, const IRect& wanted) { return Target{&fb, wanted.Intersect(fb.Bounds())}; }
    bool Ok() const { return fb && !clip.Empty(); }
};

namespace detail {
inline bool Finite(Vec2 p) { return std::isfinite(p.x) && std::isfinite(p.y); }
// Float -> int that cannot overflow (UB-free) for any finite input.
inline int ToInt(float v) { return (int)std::min(std::max(v, -2.0e9f), 2.0e9f); }
inline int FloorI(float v) { return ToInt(std::floor(v)); }
inline int CeilI(float v) { return ToInt(std::ceil(v)); }
}  // namespace detail

inline void Pixel(Target& t, int x, int y, float z, const Material& m) {
    if (!t.Ok() || !t.clip.Contains(x, y)) return;
    t.fb->WriteFragment(x, y, z, m);
}

// Covers pixels whose centres lie in [x0,x1) x [y0,y1).
inline void FillRect(Target& t, float x0, float y0, float x1, float y1, float z, const Material& m) {
    if (!t.Ok() || !std::isfinite(x0) || !std::isfinite(y0) || !std::isfinite(x1) || !std::isfinite(y1)) return;
    if (x1 < x0) std::swap(x0, x1);
    if (y1 < y0) std::swap(y0, y1);
    // smallest integer pixel whose centre >= x0, and first pixel whose centre >= x1
    int ix0 = std::max(t.clip.x0, detail::CeilI(x0 - 0.5f)), ix1 = std::min(t.clip.x1, detail::CeilI(x1 - 0.5f));
    int iy0 = std::max(t.clip.y0, detail::CeilI(y0 - 0.5f)), iy1 = std::min(t.clip.y1, detail::CeilI(y1 - 0.5f));
    for (int y = iy0; y < iy1; ++y) for (int x = ix0; x < ix1; ++x) t.fb->WriteFragment(x, y, z, m);
}

// Pixels whose centre is within `r` of (cx,cy).
// Textured axis-aligned rectangle. UVs are interpolated at pixel centres; texture addressing is explicit.
// Tint RGB multiplies sampled RGB, while tint alpha/intensity/blend/depth settings retain Material semantics.
inline void FillTexturedRect(Target& t, float x0, float y0, float x1, float y1, float z,
                             const Image8& texture, float u0 = 0.0f, float v0 = 0.0f,
                             float u1 = 1.0f, float v1 = 1.0f,
                             const Material& tint = Material{},
                             TextureAddressMode address = TextureAddressMode::Repeat) {
    if (!t.Ok() || !texture.Valid() || !tint.Valid() ||
        !std::isfinite(x0) || !std::isfinite(y0) || !std::isfinite(x1) || !std::isfinite(y1) ||
        !std::isfinite(u0) || !std::isfinite(v0) || !std::isfinite(u1) || !std::isfinite(v1) ||
        !std::isfinite(z) || z < 0.0f || z > 1.0f) return;
    if (x1 < x0) { std::swap(x0, x1); std::swap(u0, u1); }
    if (y1 < y0) { std::swap(y0, y1); std::swap(v0, v1); }
    if (x1 <= x0 || y1 <= y0) return;
    const int ix0 = std::max(t.clip.x0, detail::CeilI(x0 - 0.5f));
    const int ix1 = std::min(t.clip.x1, detail::CeilI(x1 - 0.5f));
    const int iy0 = std::max(t.clip.y0, detail::CeilI(y0 - 0.5f));
    const int iy1 = std::min(t.clip.y1, detail::CeilI(y1 - 0.5f));
    for (int y = iy0; y < iy1; ++y) for (int x = ix0; x < ix1; ++x) {
        const float fx = ((x + 0.5f) - x0) / (x1 - x0);
        const float fy = ((y + 0.5f) - y0) / (y1 - y0);
        const auto texel = SampleTexture(texture, u0 + (u1 - u0) * fx, v0 + (v1 - v0) * fy, address);
        Material shaded = tint;
        shaded.r *= texel[0]; shaded.g *= texel[1]; shaded.b *= texel[2];
        if (shaded.Valid()) t.fb->WriteFragment(x, y, z, shaded);
    }
}

inline void FillCircle(Target& t, float cx, float cy, float r, float z, const Material& m) {
    if (!t.Ok() || !std::isfinite(cx) || !std::isfinite(cy) || !std::isfinite(r) || r < 0) return;
    int x0 = std::max(t.clip.x0, detail::FloorI(cx - r - 0.5f)), x1 = std::min(t.clip.x1, detail::CeilI(cx + r + 0.5f));
    int y0 = std::max(t.clip.y0, detail::FloorI(cy - r - 0.5f)), y1 = std::min(t.clip.y1, detail::CeilI(cy + r + 0.5f));
    float r2 = r * r;
    for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) {
        float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
        if (dx * dx + dy * dy <= r2) t.fb->WriteFragment(x, y, z, m);
    }
}

// Annulus: inner <= distance <= outer.
inline void FillRing(Target& t, float cx, float cy, float inner, float outer, float z, const Material& m) {
    if (!t.Ok() || !std::isfinite(cx) || !std::isfinite(cy) || !std::isfinite(inner) || !std::isfinite(outer) || inner < 0 || outer < inner) return;
    int x0 = std::max(t.clip.x0, detail::FloorI(cx - outer - 0.5f)), x1 = std::min(t.clip.x1, detail::CeilI(cx + outer + 0.5f));
    int y0 = std::max(t.clip.y0, detail::FloorI(cy - outer - 0.5f)), y1 = std::min(t.clip.y1, detail::CeilI(cy + outer + 0.5f));
    float i2 = inner * inner, o2 = outer * outer;
    for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) {
        float dx = x + 0.5f - cx, dy = y + 0.5f - cy, d2 = dx * dx + dy * dy;
        if (d2 >= i2 && d2 <= o2) t.fb->WriteFragment(x, y, z, m);
    }
}

// Capsule: pixels whose centre is within width/2 of the segment (round caps).
inline void Line(Target& t, Vec2 a, Vec2 b, float width, float z, const Material& m) {
    if (!t.Ok() || !detail::Finite(a) || !detail::Finite(b) || !std::isfinite(width) || width < 0) return;
    float hw = std::max(width * 0.5f, 0.5f);  // never thinner than one pixel
    int x0 = std::max(t.clip.x0, detail::FloorI(std::min(a.x, b.x) - hw - 0.5f)), x1 = std::min(t.clip.x1, detail::CeilI(std::max(a.x, b.x) + hw + 0.5f));
    int y0 = std::max(t.clip.y0, detail::FloorI(std::min(a.y, b.y) - hw - 0.5f)), y1 = std::min(t.clip.y1, detail::CeilI(std::max(a.y, b.y) + hw + 0.5f));
    Vec2 d = b - a; float l2 = d.LengthSq();
    for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) {
        Vec2 p{x + 0.5f - a.x, y + 0.5f - a.y};
        float u = l2 > 1e-12f ? std::min(1.0f, std::max(0.0f, p.Dot(d) / l2)) : 0.0f;
        Vec2 q = p - d * u;
        if (q.LengthSq() <= hw * hw) t.fb->WriteFragment(x, y, z, m);
    }
}

// Triangle with the top-left fill rule: a pixel on a shared edge belongs to exactly one of the two triangles.
inline void FillTriangle(Target& t, Vec2 a, Vec2 b, Vec2 c, float z, const Material& m) {
    if (!t.Ok() || !detail::Finite(a) || !detail::Finite(b) || !detail::Finite(c)) return;
    float area = (b - a).Cross(c - a);
    if (std::fabs(area) < 1e-9f) return;
    if (area < 0) { std::swap(b, c); area = -area; }  // make counter-clockwise (y-up maths on y-down pixels: just consistent)
    int x0 = std::max(t.clip.x0, detail::FloorI(std::min({a.x, b.x, c.x}) - 0.5f)), x1 = std::min(t.clip.x1, detail::CeilI(std::max({a.x, b.x, c.x}) + 0.5f));
    int y0 = std::max(t.clip.y0, detail::FloorI(std::min({a.y, b.y, c.y}) - 0.5f)), y1 = std::min(t.clip.y1, detail::CeilI(std::max({a.y, b.y, c.y}) + 0.5f));
    auto topLeft = [](Vec2 p, Vec2 q) { Vec2 e = q - p; return (e.y == 0 && e.x > 0) || e.y < 0; };  // for CCW winding
    bool tl0 = topLeft(a, b), tl1 = topLeft(b, c), tl2 = topLeft(c, a);
    for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) {
        Vec2 p{x + 0.5f, y + 0.5f};
        float w0 = (b - a).Cross(p - a), w1 = (c - b).Cross(p - b), w2 = (a - c).Cross(p - c);
        bool in0 = w0 > 0 || (w0 == 0 && tl0), in1 = w1 > 0 || (w1 == 0 && tl1), in2 = w2 > 0 || (w2 == 0 && tl2);
        if (in0 && in1 && in2) t.fb->WriteFragment(x, y, z, m);
    }
}

// Even-odd scanline fill; handles concave and self-intersecting polygons. Pixel centre x in [xa, xb) per span.
inline void FillPolygon(Target& t, const std::vector<Vec2>& pts, float z, const Material& m) {
    if (!t.Ok() || pts.size() < 3) return;
    float minY = pts[0].y, maxY = pts[0].y;
    for (auto& p : pts) { if (!detail::Finite(p)) return; minY = std::min(minY, p.y); maxY = std::max(maxY, p.y); }
    int y0 = std::max(t.clip.y0, detail::FloorI(minY)), y1 = std::min(t.clip.y1, detail::CeilI(maxY) + 1);
    std::vector<float> xs;
    for (int y = y0; y < y1; ++y) {
        float yc = y + 0.5f;
        xs.clear();
        for (size_t i = 0; i < pts.size(); ++i) {
            Vec2 p = pts[i], q = pts[(i + 1) % pts.size()];
            if (p.y == q.y) continue;
            if (p.y > q.y) std::swap(p, q);
            if (yc >= p.y && yc < q.y) xs.push_back(p.x + (yc - p.y) * (q.x - p.x) / (q.y - p.y));
        }
        std::sort(xs.begin(), xs.end());
        for (size_t k = 0; k + 1 < xs.size(); k += 2) {
            int xa = std::max(t.clip.x0, detail::CeilI(xs[k] - 0.5f)), xb = std::min(t.clip.x1, detail::CeilI(xs[k + 1] - 0.5f));
            for (int x = xa; x < xb; ++x) t.fb->WriteFragment(x, y, z, m);
        }
    }
}

}  // namespace ue::graphics::raster
