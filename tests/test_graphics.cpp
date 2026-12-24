// Graphics: framebuffer, rasterisation exactness, clipping, viewports, camera, queue ordering, colour conversion, image IO, GIF.
#include <cmath>
#include <set>
#include "test_util.hpp"
#include "eng/eng.hpp"
#include "graphics/renderer.hpp"
using namespace ue;
using namespace ue::graphics;
using core::Vec2;

static int CountLit(const Framebuffer& fb, float minR = 0.5f) {
    int n = 0; float p[4];
    for (int y = 0; y < fb.Height(); ++y) for (int x = 0; x < fb.Width(); ++x) { fb.GetPixel(x, y, p); n += p[0] >= minR; }
    return n;
}

int main() {
    // Framebuffer allocation and bounds
    {
        CHECK(!Framebuffer::Create(0, 5).ok() && !Framebuffer::Create(5, -1).ok() && !Framebuffer::Create(20000, 2).ok() && !Framebuffer::Create(16384, 16384).ok());
        auto fb = Framebuffer::Create(7, 5); CHECK(fb.ok());
        Framebuffer& f = fb.value();
        CHECK(f.Width() == 7 && f.Height() == 5 && f.Color().size() == 7 * 5 * 4 && f.Depth().size() == 35 && f.Valid());
        f.Clear(0.1f, 0.2f, 0.3f); float p[4] = {9, 9, 9, 9};
        CHECK(f.GetPixel(6, 4, p) && p[0] == 0.1f && p[2] == 0.3f && p[3] == 1);
        float untouched[4] = {5, 5, 5, 5};
        CHECK(!f.GetPixel(-1, 0, untouched) && !f.GetPixel(7, 0, untouched) && !f.GetPixel(0, 5, untouched) && untouched[0] == 5);
        CHECK(!f.SetPixel(7, 0, 1, 1, 1) && f.SetPixel(0, 0, 1, 0, 0) && f.GetPixel(0, 0, p) && p[0] == 1);
        float d; CHECK(f.GetDepth(0, 0, d) && d == 1 && !f.GetDepth(9, 9, d));
        Framebuffer empty; CHECK(!empty.Valid() && !empty.GetPixel(0, 0, p));
    }
    // Rect: exact coverage under half-open pixel-centre rule
    {
        auto fb = Framebuffer::Create(10, 10).value(); fb.Clear(0, 0, 0);
        auto t = raster::Target::Make(fb, fb.Bounds());
        raster::FillRect(t, 2, 3, 6, 5, 0.5f, Material::Opaque(1, 0, 0));
        CHECK(CountLit(fb) == 4 * 2);
        float p[4]; fb.GetPixel(2, 3, p); CHECK(p[0] == 1); fb.GetPixel(5, 4, p); CHECK(p[0] == 1); fb.GetPixel(6, 4, p); CHECK(p[0] == 0); fb.GetPixel(2, 5, p); CHECK(p[0] == 0);
        fb.Clear(0, 0, 0); raster::FillRect(t, 2.6f, 2.6f, 4.4f, 4.4f, 0.5f, Material::Opaque(1, 0, 0));  // centres 3.5 only
        CHECK(CountLit(fb) == 1);
        fb.Clear(0, 0, 0); raster::FillRect(t, 6, 5, 2, 3, 0.5f, Material::Opaque(1, 0, 0)); CHECK(CountLit(fb) == 8);  // swapped corners ok
        fb.Clear(0, 0, 0);
        raster::FillRect(t, std::nanf(""), 0, 5, 5, 0.5f, Material::Opaque(1, 0, 0)); raster::FillRect(t, 0, 0, INFINITY, 5, 0.5f, Material::Opaque(1, 0, 0));
        CHECK(CountLit(fb) == 0);
        raster::FillRect(t, -1e30f, -1e30f, 1e30f, 1e30f, 0.5f, Material::Opaque(1, 0, 0)); CHECK(CountLit(fb) == 100);  // huge: clipped, no overflow
    }
    // Clipping to a target rectangle
    {
        auto fb = Framebuffer::Create(20, 20).value(); fb.Clear(0, 0, 0);
        auto t = raster::Target::Make(fb, IRect{5, 5, 10, 10});
        raster::FillRect(t, 0, 0, 20, 20, 0.5f, Material::Opaque(1, 1, 1)); CHECK(CountLit(fb) == 25);
        float p[4]; fb.GetPixel(4, 5, p); CHECK(p[0] == 0); fb.GetPixel(10, 9, p); CHECK(p[0] == 0); fb.GetPixel(9, 9, p); CHECK(p[0] == 1);
        raster::Pixel(t, 3, 3, 0.5f, Material::Opaque(1, 0, 0)); fb.GetPixel(3, 3, p); CHECK(p[0] == 0);
        auto outside = raster::Target::Make(fb, IRect{30, 30, 40, 40}); CHECK(!outside.Ok());
        raster::FillRect(outside, 0, 0, 20, 20, 0.5f, Material::Opaque(1, 0, 0)); CHECK(CountLit(fb) == 25);
        auto partial = raster::Target::Make(fb, IRect{-10, -10, 3, 3}); CHECK(partial.clip == (IRect{0, 0, 3, 3}));
    }
    // Circle, ring, line, triangle, polygon
    {
        auto fb = Framebuffer::Create(40, 40).value(); auto t = raster::Target::Make(fb, fb.Bounds()); Material w = Material::Opaque(1, 1, 1);
        fb.Clear(0, 0, 0); raster::FillCircle(t, 20, 20, 5, 0.5f, w);
        int n = CountLit(fb); CHECK(n > 70 && n < 90);  // ~ pi*25 = 78.5
        float p[4]; fb.GetPixel(20, 20, p); CHECK(p[0] == 1); fb.GetPixel(20, 27, p); CHECK(p[0] == 0);
        bool sym = true; for (int dy = -6; dy <= 6; ++dy) for (int dx = -6; dx <= 6; ++dx) { float a[4] = {}, b[4] = {}; fb.GetPixel(20 + dx, 20 + dy, a); fb.GetPixel(19 - dx, 19 - dy, b); sym = sym && a[0] == b[0]; }
        CHECK(sym);
        fb.Clear(0, 0, 0); raster::FillCircle(t, 20, 20, -1, 0.5f, w); raster::FillCircle(t, NAN, 20, 3, 0.5f, w); CHECK(CountLit(fb) == 0);
        fb.Clear(0, 0, 0); raster::FillCircle(t, 0, 0, 1e9f, 0.5f, w); CHECK(CountLit(fb) == 1600);
        fb.Clear(0, 0, 0); raster::FillRing(t, 20, 20, 6, 8, 0.5f, w); int rn = CountLit(fb); fb.GetPixel(20, 20, p); CHECK(rn > 60 && rn < 120 && p[0] == 0);
        fb.Clear(0, 0, 0); raster::Line(t, {5, 5.5f}, {30, 5.5f}, 1, 0.5f, w); fb.GetPixel(15, 5, p); CHECK(p[0] == 1); fb.GetPixel(15, 7, p); CHECK(p[0] == 0);
        fb.Clear(0, 0, 0); raster::Line(t, {10, 10}, {10, 10}, 4, 0.5f, w); CHECK(CountLit(fb) > 8);  // degenerate segment = dot
        fb.Clear(0, 0, 0); raster::Line(t, {-1e9f, -1e9f}, {1e9f, 1e9f}, 2, 0.5f, w); CHECK(CountLit(fb) > 40);  // huge diagonal, bounded cost
        // triangle: exact area and shared-edge rule (two triangles forming a square cover each pixel exactly once)
        fb.Clear(0, 0, 0); raster::FillTriangle(t, {0, 0}, {10, 0}, {0, 10}, 0.5f, w); int tn = CountLit(fb); CHECK(tn >= 45 && tn <= 55);
        fb.Clear(0, 0, 0); Material half = Material::Glow(1, 1, 1, 1, 0.25f);  // additive 0.25: overlap would show as 0.5
        raster::FillTriangle(t, {5, 5}, {25, 5}, {25, 25}, 0.5f, half); raster::FillTriangle(t, {5, 5}, {25, 25}, {5, 25}, 0.5f, half);
        bool once = true; for (int y = 5; y < 25; ++y) for (int x = 5; x < 25; ++x) { fb.GetPixel(x, y, p); once = once && std::fabs(p[0] - 0.25f) < 1e-6f; }
        CHECK(once);
        fb.Clear(0, 0, 0); raster::FillTriangle(t, {1, 1}, {5, 5}, {9, 9}, 0.5f, w); CHECK(CountLit(fb) == 0);  // degenerate (collinear)
        // winding independent
        fb.Clear(0, 0, 0); raster::FillTriangle(t, {0, 0}, {0, 10}, {10, 0}, 0.5f, w); CHECK(CountLit(fb) == tn);
        // polygon: concave "L" and exact square
        fb.Clear(0, 0, 0); raster::FillPolygon(t, {{2, 2}, {12, 2}, {12, 6}, {6, 6}, {6, 12}, {2, 12}}, 0.5f, w); CHECK(CountLit(fb) == 10 * 4 + 4 * 6);
        fb.Clear(0, 0, 0); raster::FillPolygon(t, {{2, 2}, {8, 2}, {8, 8}, {2, 8}}, 0.5f, w); CHECK(CountLit(fb) == 36);
        fb.Clear(0, 0, 0); raster::FillPolygon(t, {{0, 0}, {5, 5}}, 0.5f, w); raster::FillPolygon(t, {{0, 0}, {NAN, 5}, {5, 5}}, 0.5f, w); CHECK(CountLit(fb) == 0);
        fb.Clear(0, 0, 0); raster::FillPolygon(t, {{-1e9f, -1e9f}, {1e9f, -1e9f}, {1e9f, 1e9f}, {-1e9f, 1e9f}}, 0.5f, w); CHECK(CountLit(fb) == 1600);
    }
    // Depth ordering and blend modes
    {
        auto fb = Framebuffer::Create(4, 4).value(); fb.Clear(0, 0, 0); auto t = raster::Target::Make(fb, fb.Bounds()); float p[4];
        raster::FillRect(t, 0, 0, 4, 4, 0.8f, Material::Opaque(0, 0, 1));  // far blue
        raster::FillRect(t, 0, 0, 4, 4, 0.2f, Material::Opaque(1, 0, 0));  // near red wins
        raster::FillRect(t, 0, 0, 4, 4, 0.5f, Material::Opaque(0, 1, 0));  // between: rejected
        fb.GetPixel(1, 1, p); CHECK(p[0] == 1 && p[1] == 0 && p[2] == 0);
        raster::FillRect(t, 0, 0, 4, 4, 0.2f, Material::Opaque(0, 1, 0));  // equal depth passes (<=)
        fb.GetPixel(1, 1, p); CHECK(p[1] == 1);
        Material nodepth = Material::Opaque(1, 1, 0); nodepth.depthTest = false;
        raster::FillRect(t, 0, 0, 4, 4, 0.99f, nodepth); fb.GetPixel(1, 1, p); CHECK(p[0] == 1 && p[1] == 1);
        fb.Clear(0, 0, 0); raster::FillRect(t, 0, 0, 4, 4, 0.5f, Material::Transparent(1, 1, 1, 0.5f)); fb.GetPixel(0, 0, p);
        CHECK_NEAR(p[0], 0.5, 1e-6); float d = 0.0f; fb.GetDepth(0, 0, d); CHECK(d == 1.0f);  // transparent does not write depth
        raster::FillRect(t, 0, 0, 4, 4, 0.5f, Material::Glow(1, 0, 0, 4.0f, 0.5f)); fb.GetPixel(0, 0, p); CHECK_NEAR(p[0], 2.5, 1e-6);  // HDR > 1 preserved
        Material bad = Material::Opaque(-1, 0, 0); CHECK(!bad.Valid()); Material nan = Material::Opaque(NAN, 0, 0); CHECK(!nan.Valid());
        // The public framebuffer entry point enforces the same material/depth contract as RenderQueue.
        fb.Clear(0.1f, 0.2f, 0.3f); float before[4]; fb.GetPixel(0, 0, before); float beforeDepth = 0; fb.GetDepth(0, 0, beforeDepth);
        CHECK(!fb.WriteFragment(0, 0, NAN, Material::Opaque(1, 0, 0)));
        CHECK(!fb.WriteFragment(0, 0, -0.01f, Material::Opaque(1, 0, 0)));
        CHECK(!fb.WriteFragment(0, 0, 1.01f, Material::Opaque(1, 0, 0)));
        CHECK(!fb.WriteFragment(0, 0, 0.5f, bad));
        CHECK(!fb.WriteFragment(0, 0, 0.5f, nan));
        float after[4], afterDepth = 0; fb.GetPixel(0, 0, after); fb.GetDepth(0, 0, afterDepth);
        CHECK(after[0] == before[0] && after[1] == before[1] && after[2] == before[2] && afterDepth == beforeDepth);
        CHECK(fb.WriteFragment(0, 0, 0.5f, Material::Opaque(0.8f, 0.7f, 0.6f)));

        Material a2 = Material::Transparent(1, 1, 1, 1.5f); CHECK(!a2.Valid());
    }
    // Viewport + camera
    {
        Viewport v{10, 20, 100, 50};
        CHECK(v.Valid() && v.Rect() == (IRect{10, 20, 110, 70}) && v.ClipTo(60, 40) == (IRect{10, 20, 60, 40}) && v.ClipTo(5, 5).Empty());
        CHECK(!(Viewport{0, 0, 0, 5}).Valid() && (Viewport{0, 0, -1, 5}).Rect().Empty());
        CHECK(v.Contains(10, 20) && !v.Contains(110, 20) && v.Center().x == 60 && v.Center().y == 45);
        auto g = Viewport::Grid(100, 50, 2, 2); CHECK(g.size() == 4 && g[3].x == 50 && g[3].y == 25 && g[3].w == 50);
        auto odd = Viewport::Grid(101, 51, 2, 2); int tot = 0; for (auto& q : odd) tot += q.w * q.h; CHECK(tot == 101 * 51);
        CHECK(Viewport::Grid(10, 10, 0, 1).empty() && Viewport::Grid(10, 10, 20, 1).empty());
        Camera2D c; c.position = {2, 3}; c.zoom = 10;
        Vec2 s = c.WorldToScreen(v).Apply({2, 3}); CHECK_NEAR(s.x, 60, 1e-4); CHECK_NEAR(s.y, 45, 1e-4);
        Vec2 up = c.WorldToScreen(v).Apply({2, 4}); CHECK_NEAR(up.y, 35, 1e-4);  // +y world is up on screen
        Vec2 w; CHECK(c.ScreenToWorld(v, {70, 45}, w)); CHECK_NEAR(w.x, 3, 1e-4); CHECK_NEAR(w.y, 3, 1e-4);
        c.rotation = core::kPi / 2; Vec2 r = c.WorldToScreen(v).Apply({3, 3});  // view rotated CCW: world +x appears as screen-down? (-rot applied)
        Vec2 back; c.ScreenToWorld(v, r, back); CHECK_NEAR(back.x, 3, 1e-3); CHECK_NEAR(back.y, 3, 1e-3);
        CHECK_NEAR(r.x, 60, 1e-3); CHECK_NEAR(r.y, 55, 1e-3);
        Camera2D bad; bad.zoom = 0; CHECK(!bad.Valid() && !bad.ScreenToWorld(v, {0, 0}, w));
        Camera2D nanc; nanc.position.x = NAN; CHECK(!nanc.Valid());
        Camera2D f; f.Fit(core::AABB{{-5, -2}, {5, 2}}, Viewport{0, 0, 200, 100}, 0); CHECK_NEAR(f.zoom, 20, 1e-3);
        core::AABB vis = Camera2D{{0, 0}, 10, 0}.VisibleBounds(Viewport{0, 0, 100, 50}); CHECK_NEAR(vis.max.x, 5, 1e-4); CHECK_NEAR(vis.min.y, -2.5, 1e-4);
    }
    // Queue ordering is deterministic and rejects bad commands
    {
        RenderQueue q; DrawCommand a, b, c, d;
        a.layer = 1; a.z = 0.5f; b.layer = 0; b.z = 0.2f; c.layer = 0; c.z = 0.9f; d.layer = 0; d.z = 0.9f;
        a.material.r = 0.1f; b.material.r = 0.2f; c.material.r = 0.3f; d.material.r = 0.4f;
        q.Submit(a); q.Submit(b); q.Submit(c); q.Submit(d); q.Sort();
        CHECK(q.Commands()[0].material.r == 0.3f && q.Commands()[1].material.r == 0.4f && q.Commands()[2].material.r == 0.2f && q.Commands()[3].material.r == 0.1f);  // far first; ties by submit order
        DrawCommand bad; bad.material.r = -1; CHECK(!q.Submit(bad)); DrawCommand badz; badz.z = 2; CHECK(!q.Submit(badz)); DrawCommand nz; nz.z = NAN; CHECK(!q.Submit(nz));
        CHECK(q.Size() == 4 && q.Rejected() == 3); q.Clear(); CHECK(q.Size() == 0 && q.Rejected() == 0);
    }
    // Renderer end to end: viewports clip, culling, rejection counters, camera transform, backend selection
    {
        CHECK(!Renderer::Create(0, 10).ok() && !Renderer::Create(10, 10, Backend::Gpu).ok());
        CHECK(CreateRenderDevice(Backend::Gpu) == nullptr && std::string(CreateRenderDevice(Backend::Software)->Caps().name) == "software");
        auto rr = Renderer::Create(64, 32); CHECK(rr.ok()); Renderer& r = rr.value();
        CHECK(!r.SetViews({}).ok() && !r.SetViews({{Viewport{100, 100, 10, 10}, Camera2D{}}}).ok());
        Camera2D cam; cam.zoom = 8;
        CHECK(r.SetViews({{Viewport{0, 0, 32, 32}, cam}, {Viewport{32, 0, 32, 32}, cam}}).ok());
        r.BeginFrame(0, 0, 0);
        r.DrawCircle(0, {0, 0}, 2, Material::Opaque(1, 0, 0));          // centre of left viewport
        r.DrawRect(1, {-1, -1}, {1, 1}, Material::Opaque(0, 1, 0));     // centre of right viewport
        r.DrawCircle(0, {100, 100}, 1, Material::Opaque(1, 1, 1));      // culled
        r.DrawCircle(7, {0, 0}, 1, Material::Opaque(1, 1, 1));          // no such viewport
        r.DrawCircle(0, {0, 0}, 1, Material::Opaque(-5, 0, 0));         // rejected by queue
        r.DrawScreenRect(1, 0, 0, 4, 4, Material::Opaque(0, 0, 1));
        auto st = r.EndFrame(); CHECK(st.ok() && st.value().drawn == 3 && st.value().culled == 1 && st.value().rejected == 2);
        float p[4];
        r.Target().GetPixel(16, 16, p); CHECK(p[0] == 1 && p[1] == 0);
        r.Target().GetPixel(48, 16, p); CHECK(p[1] == 1);
        r.Target().GetPixel(33, 1, p); CHECK(p[2] == 1);                       // screen-space rect at right viewport origin
        r.Target().GetPixel(31, 16, p); CHECK(p[0] == 1);                      // circle (r=16px) reaches the viewport edge...
        r.Target().GetPixel(32 + 0, 0, p); CHECK(p[2] == 1);
        // a circle spilling out of viewport 0 must not bleed into viewport 1
        r.BeginFrame(0, 0, 0); r.DrawCircle(0, {0, 0}, 10, Material::Opaque(1, 1, 1)); r.EndFrame();
        r.Target().GetPixel(40, 16, p); CHECK(p[0] == 0); r.Target().GetPixel(5, 16, p); CHECK(p[0] == 1);
        // painter order inside a layer with transparency: far opaque then near translucent
        r.BeginFrame(0, 0, 0); r.DrawRect(0, {-1, -1}, {1, 1}, Material::Transparent(1, 1, 1, 0.5f), 0.1f); r.DrawRect(0, {-1, -1}, {1, 1}, Material::Opaque(1, 0, 0), 0.9f); r.EndFrame();
        r.Target().GetPixel(16, 16, p); CHECK_NEAR(p[0], 1.0, 1e-6); CHECK_NEAR(p[1], 0.5, 1e-6);
        // camera rotation rotates rects
        Camera2D rot; rot.zoom = 8; rot.rotation = core::kPi / 4; r.SetViews({{Viewport{0, 0, 64, 32}, rot}});
        r.BeginFrame(0, 0, 0); r.DrawRect(0, {-2, -0.5f}, {2, 0.5f}, Material::Opaque(1, 1, 1)); r.EndFrame();
        r.Target().GetPixel(32 + 8, 16 + 8, p); CHECK(p[0] == 1);  // rotated long axis (view rotates CCW, so world +x heads down-right)
        r.Target().GetPixel(32 + 8, 16 - 8, p); CHECK(p[0] == 0);
        // Resolve: HDR through ACES + gamma; raw sRGB
        r.SetViews({{Viewport{0, 0, 64, 32}, cam}}); r.BeginFrame(0, 0, 0); r.DrawCircle(0, {0, 0}, 3, Material::Glow(1, 0.5f, 0.2f, 2.0f)); r.EndFrame();
        RenderSettingsEx rs; auto img = r.Resolve(rs); CHECK(img.ok() && img.value().Valid() && img.value().width == 64);
        const auto& px = img.value().rgb; size_t ci = ((size_t)16 * 64 + 32) * 3; CHECK(px[ci] > 200 && px[ci + 1] < px[ci] && px[ci + 2] < px[ci + 1]);
        CHECK(r.ResolveRaw().rgb[ci] == 255);
    }
    // Colour conversion
    {
        using namespace pipeline;
        CHECK(SrgbToLinear(0) == 0 && SrgbToLinear(1) == 1 && SrgbToLinear(-3) == 0 && SrgbToLinear(NAN) == 0 && LinearToSrgb(2) == 1);
        CHECK_NEAR(SrgbToLinear(0.5f), 0.21404, 1e-4); CHECK_NEAR(LinearToSrgb(0.18f), 0.4614, 1e-3);
        bool rt = true; for (int i = 0; i <= 255; ++i) rt = rt && ToByte(LinearToSrgb(SrgbToLinear(i / 255.0f))) == i;
        CHECK(rt);
        CHECK(ToByte(0) == 0 && ToByte(1) == 255 && ToByte(0.5f) == 128 && ToByte(NAN) == 0 && ToByte(-1) == 0 && ToByte(99) == 255);
        CHECK(!HdrImage::Create(0, 1).ok() && HdrImage::Create(3, 2, 1, 2, 3).ok());
        auto im = HdrImage::Create(3, 2, 1, 2, 3).value(); float q[4];
        CHECK(im.Get(2, 1, q) && q[1] == 2 && !im.Get(3, 0, q) && !im.Set(0, 2, 0, 0, 0) && im.Set(0, 0, 9, 9, 9) && im.rgba[0] == 9);
        uint8_t src[6] = {0, 128, 255, 10, 20, 30}; auto lin = FromRgb8Srgb(src, 2, 1); CHECK(lin.ok());
        auto back = LinearToRgb8Srgb(lin.value()); CHECK(back.size() == 6 && back[1] == 128 && back[2] == 255 && back[3] == 10);
        CHECK(!FromRgb8Srgb(nullptr, 2, 1).ok());
        HdrImage bad; bad.width = 2; bad.height = 2; bad.rgba.resize(3); CHECK(!bad.Valid() && !pipeline::Process(bad, RenderSettingsEx{}).ok() && ToRgb8(bad).empty());
    }
    // Image IO round trips and corruption detection
    {
        Image8 im; im.width = 37; im.height = 19; im.rgb.resize(37 * 19 * 3);
        for (size_t i = 0; i < im.rgb.size(); ++i) im.rgb[i] = (uint8_t)(i * 7 + i / 5);
        auto ppm = EncodePpm(im); CHECK(ppm.ok()); auto d1 = DecodePpm(ppm.value()); CHECK(d1.ok() && d1.value().rgb == im.rgb && d1.value().width == 37);
        auto png = EncodePng(im); CHECK(png.ok()); auto d2 = DecodePng(png.value()); CHECK(d2.ok() && d2.value().rgb == im.rgb && d2.value().height == 19);
        auto corrupt = png.value(); corrupt[corrupt.size() / 2] ^= 0x55; CHECK(!DecodePng(corrupt).ok());
        auto trunc = png.value(); trunc.resize(trunc.size() - 20); CHECK(!DecodePng(trunc).ok());
        CHECK(!DecodePng({1, 2, 3}).ok() && !DecodePpm({'P', '3'}).ok() && !DecodePpm({'P', '6', ' ', '2', ' ', '2', ' ', '2', '5', '5', '\n', 1}).ok());
        Image8 big; big.width = 300; big.height = 300; big.rgb.assign(300 * 300 * 3, 77);  // > 65535 bytes: multiple stored blocks
        auto bp = EncodePng(big); CHECK(bp.ok() && DecodePng(bp.value()).ok() && DecodePng(bp.value()).value().rgb == big.rgb);
        Image8 inv; CHECK(!EncodePng(inv).ok() && !EncodePpm(inv).ok());
        CHECK(!DecodePpm({'P', '6', '\n', '9', '9', '9', '9', '9', ' ', '1', ' ', '2', '5', '5', '\n'}).ok());
        CHECK(!WriteFile("/nonexistent_dir_ue/x.png", {1}).ok() && !ReadFile("/nonexistent_dir_ue/x").ok());
        CHECK(WriteFile("g_test.png", png.value()).ok() && ReadFile("g_test.png").ok() && ReadFile("g_test.png").value() == png.value()); std::remove("g_test.png");
        // known-answer CRC32 / Adler32
        const uint8_t s[] = {'1','2','3','4','5','6','7','8','9'};
        CHECK(detail::Crc32(s, 9) == 0xCBF43926u && detail::Adler32(s, 9) == 0x091E01DEu);
    }
    // GIF encoder verified by an independent decoder: every frame decodes to exactly the quantised pixels
    {
        eng::Canvas cv(61, 37);
        eng::GifEncoder g; g.Begin(61, 37);
        std::vector<std::vector<uint8_t>> expect;
        for (int f = 0; f < 4; ++f) {
            cv.Clear(eng::col::Bg()); cv.FillCircle(10.0f + f * 12, 18, 9, eng::col::Coral()); cv.Line(0, 5.0f + f, 60, 30, 2, eng::col::Teal());
            cv.Text(2, 2, "GIF TEST", 1, eng::col::Text());
            g.AddFrame(cv.Data(), 3 + f);
            std::vector<uint8_t> idx; for (int i = 0; i < 61 * 37; ++i) idx.push_back(eng::GifQuantize(cv.Data()[i * 3], cv.Data()[i * 3 + 1], cv.Data()[i * 3 + 2]));
            expect.push_back(idx);
        }
        g.End();
        auto dec = DecodeGif(g.bytes);
        CHECK(dec.ok() && dec.value().frames.size() == 4 && dec.value().width == 61);
        if (dec.ok()) { bool same = true; for (int f = 0; f < 4; ++f) same = same && dec.value().frames[(size_t)f] == expect[(size_t)f]; CHECK(same && dec.value().delaysCs[3] == 6); }
        // high-entropy frame forces dictionary resets (code size 12 + clear)
        eng::Canvas noise(200, 120); eng::GifEncoder g2; g2.Begin(200, 120);
        std::vector<uint8_t> nz((size_t)200 * 120 * 3); for (size_t i = 0; i < nz.size(); ++i) nz[i] = (uint8_t)(pa::Hash01((uint32_t)i) * 255);
        g2.AddFrame(nz.data(), 1); g2.End();
        auto d2 = DecodeGif(g2.bytes); CHECK(d2.ok() && d2.value().frames.size() == 1);
        if (d2.ok()) { bool same = true; for (int i = 0; i < 200 * 120; ++i) same = same && d2.value().frames[0][(size_t)i] == eng::GifQuantize(nz[(size_t)i * 3], nz[(size_t)i * 3 + 1], nz[(size_t)i * 3 + 2]); CHECK(same); }
        auto cut = g.bytes; cut.resize(cut.size() / 2); CHECK(!DecodeGif(cut).ok() && !DecodeGif({1, 2, 3}).ok());
    }
    return tu::Finish("graphics");
}
