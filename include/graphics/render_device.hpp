#pragma once
// Renderer backend interface. SoftwareRenderDevice is the working reference backend.
// IGpuRenderDevice only DECLARES what a future GPU backend must implement; no GPU backend exists in this
// repository and CreateRenderDevice(Backend::Gpu) returns nullptr.
#include <memory>
#include <vector>
#include "core/result.hpp"
#include "graphics/camera.hpp"
#include "graphics/framebuffer.hpp"
#include "graphics/primitives.hpp"
#include "graphics/render_queue.hpp"

namespace ue::graphics {

struct ViewportCamera { Viewport viewport; Camera2D camera; };

struct RenderStats { size_t drawn = 0, culled = 0, rejected = 0; };

struct DeviceCaps { const char* name = ""; bool hardware = false; bool depthBuffer = false; bool floatTargets = false; };

class IRenderDevice {
public:
    virtual ~IRenderDevice() = default;
    virtual DeviceCaps Caps() const = 0;
    // Executes an already-sorted queue into `target`. Commands naming a missing viewport are counted as rejected.
    virtual core::Result<RenderStats> Execute(Framebuffer& target, const std::vector<ViewportCamera>& views, const RenderQueue& queue) = 0;
};

class IGpuRenderDevice : public IRenderDevice {  // interface only
public:
    virtual core::Status Initialize(void* nativeSurface) = 0;
    virtual void Shutdown() = 0;
};

class SoftwareRenderDevice final : public IRenderDevice {
public:
    DeviceCaps Caps() const override { return DeviceCaps{"software", false, true, true}; }

    core::Result<RenderStats> Execute(Framebuffer& fb, const std::vector<ViewportCamera>& views, const RenderQueue& q) override {
        if (!fb.Valid()) return core::Result<RenderStats>(core::ErrorCode::InvalidState, "framebuffer is empty");
        RenderStats st;
        for (const DrawCommand& c : q.Commands()) {
            if (c.viewport < 0 || (size_t)c.viewport >= views.size() || !views[(size_t)c.viewport].viewport.Valid() || !views[(size_t)c.viewport].camera.Valid()) { ++st.rejected; continue; }
            const ViewportCamera& vc = views[(size_t)c.viewport];
            raster::Target t = raster::Target::Make(fb, vc.viewport.ClipTo(fb.Width(), fb.Height()));
            if (!t.Ok()) { ++st.culled; continue; }
            if (Draw(t, vc, c)) ++st.drawn; else ++st.culled;
        }
        return st;
    }

private:
    // Returns false when the command was culled (entirely off-screen or degenerate).
    static bool Draw(raster::Target& t, const ViewportCamera& vc, const DrawCommand& c) {
        using core::Vec2;
        core::Mat3 m = c.screenSpace ? core::Mat3::Translation({(float)vc.viewport.x, (float)vc.viewport.y}) : vc.camera.WorldToScreen(vc.viewport);
        float scale = c.screenSpace ? 1.0f : vc.camera.zoom;
        auto visible = [&](Vec2 lo, Vec2 hi) {  // screen-space bounds vs clip
            return hi.x >= (float)t.clip.x0 && lo.x <= (float)t.clip.x1 && hi.y >= (float)t.clip.y0 && lo.y <= (float)t.clip.y1;
        };
        switch (c.type) {
            case PrimType::Line: {
                Vec2 a = m.Apply(c.a), b = m.Apply(c.b); float w = c.thickness * scale, pad = w * 0.5f + 1;
                if (!visible({std::min(a.x, b.x) - pad, std::min(a.y, b.y) - pad}, {std::max(a.x, b.x) + pad, std::max(a.y, b.y) + pad})) return false;
                raster::Line(t, a, b, w, c.z, c.material); return true;
            }
            case PrimType::Rect: {
                Vec2 p[4] = {m.Apply({c.a.x, c.a.y}), m.Apply({c.b.x, c.a.y}), m.Apply({c.b.x, c.b.y}), m.Apply({c.a.x, c.b.y})};
                Vec2 lo = p[0], hi = p[0];
                for (auto& q : p) { lo = {std::min(lo.x, q.x), std::min(lo.y, q.y)}; hi = {std::max(hi.x, q.x), std::max(hi.y, q.y)}; }
                if (!visible(lo, hi)) return false;
                if (c.screenSpace || vc.camera.rotation == 0.0f) raster::FillRect(t, lo.x, lo.y, hi.x, hi.y, c.z, c.material);
                else raster::FillPolygon(t, std::vector<Vec2>(p, p + 4), c.z, c.material);
                return true;
            }
            case PrimType::Circle: case PrimType::Ring: {
                Vec2 o = m.Apply(c.a); float r = c.radius * scale;
                if (!visible({o.x - r, o.y - r}, {o.x + r, o.y + r})) return false;
                if (c.type == PrimType::Circle) raster::FillCircle(t, o.x, o.y, r, c.z, c.material);
                else raster::FillRing(t, o.x, o.y, std::max(0.0f, r - c.thickness * scale), r, c.z, c.material);
                return true;
            }
            case PrimType::Triangle: {
                Vec2 a = m.Apply(c.a), b = m.Apply(c.b), cc = m.Apply(c.c);
                if (!visible({std::min({a.x, b.x, cc.x}), std::min({a.y, b.y, cc.y})}, {std::max({a.x, b.x, cc.x}), std::max({a.y, b.y, cc.y})})) return false;
                raster::FillTriangle(t, a, b, cc, c.z, c.material); return true;
            }
            case PrimType::Polygon: {
                if (c.poly.size() < 3) return false;
                std::vector<Vec2> p; p.reserve(c.poly.size());
                for (auto& v : c.poly) p.push_back(m.Apply(v));
                Vec2 lo = p[0], hi = p[0];
                for (auto& q : p) { lo = {std::min(lo.x, q.x), std::min(lo.y, q.y)}; hi = {std::max(hi.x, q.x), std::max(hi.y, q.y)}; }
                if (!visible(lo, hi)) return false;
                raster::FillPolygon(t, p, c.z, c.material); return true;
            }
        }
        return false;
    }
};

enum class Backend { Software, Gpu };
inline std::unique_ptr<IRenderDevice> CreateRenderDevice(Backend b) {
    if (b == Backend::Software) return std::make_unique<SoftwareRenderDevice>();
    return nullptr;  // Backend::Gpu: NOT IMPLEMENTED
}

}  // namespace ue::graphics
