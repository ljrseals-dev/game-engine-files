#pragma once
// 2D camera. World space is y-up; screen space is y-down pixels. zoom = pixels per world unit.
#include <cmath>
#include "core/math.hpp"
#include "graphics/viewport.hpp"

namespace ue::graphics {

struct Camera2D {
    core::Vec2 position;   // world point shown at the viewport centre
    float zoom = 32.0f;    // pixels per world unit, must be > 0
    float rotation = 0.0f; // radians, counter-clockwise rotation of the view

    bool Valid() const { return zoom > 0 && std::isfinite(zoom) && std::isfinite(rotation) && std::isfinite(position.x) && std::isfinite(position.y); }

    // screen = C + S(zoom,-zoom) * R(-rotation) * (world - position)
    core::Mat3 WorldToScreen(const Viewport& vp) const {
        using core::Mat3;
        return Mat3::Translation(vp.Center()) * Mat3::Scale({zoom, -zoom}) * Mat3::Rotation(-rotation) * Mat3::Translation(-position);
    }
    // Inverse mapping; returns false for an invalid camera.
    bool ScreenToWorld(const Viewport& vp, core::Vec2 screen, core::Vec2& world) const {
        if (!Valid()) return false;
        core::Mat3 inv;
        if (!WorldToScreen(vp).Inverse(inv)) return false;
        world = inv.Apply(screen);
        return true;
    }
    // World-space rectangle (axis aligned bounds) visible through `vp`.
    core::AABB VisibleBounds(const Viewport& vp) const {
        core::Mat3 inv;
        if (!Valid() || !WorldToScreen(vp).Inverse(inv)) return core::AABB{{0, 0}, {0, 0}};
        core::Vec2 c[4] = {inv.Apply({(float)vp.x, (float)vp.y}), inv.Apply({(float)(vp.x + vp.w), (float)vp.y}),
                           inv.Apply({(float)vp.x, (float)(vp.y + vp.h)}), inv.Apply({(float)(vp.x + vp.w), (float)(vp.y + vp.h)})};
        core::AABB b{c[0], c[0]};
        for (int i = 1; i < 4; ++i) b = b.Union(core::AABB{c[i], c[i]});
        return b;
    }
    // Centres on `bounds` and picks the largest zoom that fits it (with `margin` pixels).
    void Fit(const core::AABB& bounds, const Viewport& vp, float margin = 8.0f) {
        if (!bounds.Valid() || !vp.Valid()) return;
        core::Vec2 half = bounds.HalfSize();
        position = bounds.Center(); rotation = 0;
        float zx = half.x > 1e-6f ? (vp.w * 0.5f - margin) / half.x : 1e6f, zy = half.y > 1e-6f ? (vp.h * 0.5f - margin) / half.y : 1e6f;
        zoom = std::max(1e-3f, std::min(std::min(zx, zy), 1e6f));
    }
};

}  // namespace ue::graphics
