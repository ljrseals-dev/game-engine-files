#pragma once
// Renderer: framebuffer + viewports/cameras + render queue + a backend device, with HDR post-processing and export.
#include <memory>
#include <string>
#include <vector>
#include "core/result.hpp"
#include "graphics/image_io.hpp"
#include "graphics/render_device.hpp"

namespace ue::graphics {

class Renderer {
public:
    static core::Result<Renderer> Create(int width, int height, Backend backend = Backend::Software) {
        auto fb = Framebuffer::Create(width, height);
        if (!fb) return fb.status();
        auto dev = CreateRenderDevice(backend);
        if (!dev) return core::Result<Renderer>(core::ErrorCode::Unsupported, "render backend is not implemented");
        Renderer r; r.fb_ = std::move(fb.value()); r.device_ = std::move(dev);
        r.views_.push_back({Viewport{0, 0, width, height}, Camera2D{}});
        return r;
    }
    Framebuffer& Target() { return fb_; }
    const Framebuffer& Target() const { return fb_; }
    std::vector<ViewportCamera>& Views() { return views_; }
    RenderQueue& Queue() { return queue_; }
    const IRenderDevice& Device() const { return *device_; }

    // Replaces the viewport list. Rejects empty lists and viewports that do not intersect the framebuffer.
    core::Status SetViews(std::vector<ViewportCamera> v) {
        if (v.empty()) return core::Status(core::ErrorCode::InvalidArgument, "need at least one viewport");
        for (auto& x : v) {
            if (x.viewport.ClipTo(fb_.Width(), fb_.Height()).Empty()) return core::Status(core::ErrorCode::OutOfRange, "viewport lies outside the framebuffer");
            if (!x.camera.Valid()) return core::Status(core::ErrorCode::InvalidArgument, "invalid camera");
        }
        views_ = std::move(v);
        return core::Status::Ok();
    }

    void BeginFrame(float r = 0.02f, float g = 0.025f, float b = 0.03f) { fb_.Clear(r, g, b, 1.0f); queue_.Clear(); }

    bool Submit(DrawCommand c) { return queue_.Submit(std::move(c)); }
    bool DrawCircle(int vp, core::Vec2 c, float radius, const Material& m, float z = 0.5f, int layer = 0) {
        DrawCommand d; d.type = PrimType::Circle; d.viewport = vp; d.a = c; d.radius = radius; d.material = m; d.z = z; d.layer = layer; return Submit(std::move(d));
    }
    bool DrawRect(int vp, core::Vec2 mn, core::Vec2 mx, const Material& m, float z = 0.5f, int layer = 0) {
        DrawCommand d; d.type = PrimType::Rect; d.viewport = vp; d.a = mn; d.b = mx; d.material = m; d.z = z; d.layer = layer; return Submit(std::move(d));
    }
    bool DrawLine(int vp, core::Vec2 a, core::Vec2 b, float width, const Material& m, float z = 0.5f, int layer = 0) {
        DrawCommand d; d.type = PrimType::Line; d.viewport = vp; d.a = a; d.b = b; d.thickness = width; d.material = m; d.z = z; d.layer = layer; return Submit(std::move(d));
    }
    bool DrawTriangle(int vp, core::Vec2 a, core::Vec2 b, core::Vec2 c, const Material& m, float z = 0.5f, int layer = 0) {
        DrawCommand d; d.type = PrimType::Triangle; d.viewport = vp; d.a = a; d.b = b; d.c = c; d.material = m; d.z = z; d.layer = layer; return Submit(std::move(d));
    }
    bool DrawPolygon(int vp, std::vector<core::Vec2> pts, const Material& m, float z = 0.5f, int layer = 0) {
        DrawCommand d; d.type = PrimType::Polygon; d.viewport = vp; d.poly = std::move(pts); d.material = m; d.z = z; d.layer = layer; return Submit(std::move(d));
    }
    // Screen-space rectangle in pixels relative to the viewport origin (HUD / UI).
    bool DrawScreenRect(int vp, float x0, float y0, float x1, float y1, const Material& m, float z = 0.0f, int layer = 100) {
        DrawCommand d; d.type = PrimType::Rect; d.viewport = vp; d.screenSpace = true; d.a = {x0, y0}; d.b = {x1, y1}; d.material = m; d.z = z; d.layer = layer; return Submit(std::move(d));
    }

    core::Result<RenderStats> EndFrame() {
        queue_.Sort();
        auto r = device_->Execute(fb_, views_, queue_);
        if (r) r.value().rejected += queue_.Rejected();
        return r;
    }

    // Runs the HDR post-process pipeline on a copy of the colour buffer and quantises to 8-bit RGB.
    core::Result<Image8> Resolve(const ue::RenderSettingsEx& settings) const {
        pipeline::HdrImage im = fb_.ToHdrImage();
        core::Status s = pipeline::Process(im, settings);
        if (!s) return s;
        Image8 out; out.width = im.width; out.height = im.height; out.rgb = pipeline::ToRgb8(im);
        return out;
    }
    // No tonemapping: linear -> sRGB encode with clamping.
    Image8 ResolveRaw() const {
        pipeline::HdrImage im = fb_.ToHdrImage();
        Image8 out; out.width = im.width; out.height = im.height; out.rgb = pipeline::LinearToRgb8Srgb(im);
        return out;
    }
    core::Status SavePng(const std::string& path, const Image8& im) const {
        auto b = EncodePng(im); if (!b) return b.status();
        return WriteFile(path, b.value());
    }
    core::Status SavePpm(const std::string& path, const Image8& im) const {
        auto b = EncodePpm(im); if (!b) return b.status();
        return WriteFile(path, b.value());
    }

    Renderer() = default;  // empty renderer; use Create() for a usable one

private:
    Framebuffer fb_;
    std::unique_ptr<IRenderDevice> device_;
    std::vector<ViewportCamera> views_;
    RenderQueue queue_;
};

}  // namespace ue::graphics
