#pragma once
// Pixel-space rectangles and viewports (sub-rectangles of a framebuffer with their own camera).
#include <algorithm>
#include <vector>
#include "core/math.hpp"

namespace ue::graphics {

// Half-open pixel rectangle [x0,x1) x [y0,y1).
struct IRect {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool Empty() const { return x1 <= x0 || y1 <= y0; }
    int Width() const { return Empty() ? 0 : x1 - x0; }
    int Height() const { return Empty() ? 0 : y1 - y0; }
    bool Contains(int x, int y) const { return x >= x0 && x < x1 && y >= y0 && y < y1; }
    IRect Intersect(const IRect& o) const {
        IRect r{std::max(x0, o.x0), std::max(y0, o.y0), std::min(x1, o.x1), std::min(y1, o.y1)};
        if (r.Empty()) return IRect{};
        return r;
    }
    bool operator==(const IRect& o) const { return x0 == o.x0 && y0 == o.y0 && x1 == o.x1 && y1 == o.y1; }
};

struct Viewport {
    int x = 0, y = 0, w = 0, h = 0;  // top-left origin, pixels
    bool Valid() const { return w > 0 && h > 0; }
    IRect Rect() const { return Valid() ? IRect{x, y, x + w, y + h} : IRect{}; }
    // The part of the viewport that lies inside a framebuffer of the given size (empty if fully outside).
    IRect ClipTo(int fbW, int fbH) const { return Rect().Intersect(IRect{0, 0, fbW, fbH}); }
    core::Vec2 Center() const { return {x + w * 0.5f, y + h * 0.5f}; }
    bool Contains(float px, float py) const { return Valid() && px >= (float)x && px < (float)(x + w) && py >= (float)y && py < (float)(y + h); }

    // cols x rows equal tiles covering the framebuffer (remainder pixels go to the last column/row).
    static std::vector<Viewport> Grid(int fbW, int fbH, int cols, int rows) {
        std::vector<Viewport> v;
        if (fbW < 1 || fbH < 1 || cols < 1 || rows < 1 || cols > fbW || rows > fbH) return v;
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols; ++c) {
                int x0 = fbW * c / cols, x1 = fbW * (c + 1) / cols, y0 = fbH * r / rows, y1 = fbH * (r + 1) / rows;
                v.push_back({x0, y0, x1 - x0, y1 - y0});
            }
        return v;
    }
};

}  // namespace ue::graphics
