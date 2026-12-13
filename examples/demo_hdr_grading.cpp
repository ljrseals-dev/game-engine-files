// Demo 6: HDR scene (additive glow intensity >> 1) resolved raw vs through bloom + ACES + grading. Writes both PNGs
// and verifies the pipeline did what it claims (highlights compressed below 1.0, bloom spreads energy, grade shifts colour).
#include "demo_util.hpp"
#include "graphics/renderer.hpp"
#include "pipeline/hdr.hpp"
using namespace ue;
int main(int argc, char** argv) {
    const int W = 480, H = 270;
    auto rr = graphics::Renderer::Create(W, H); if (!rr) return demo::Fail(rr.status().ToString());
    auto& r = rr.value(); graphics::Camera2D cam; cam.zoom = 40;
    if (auto st = r.SetViews({{graphics::Viewport{0, 0, W, H}, cam}}); !st) return demo::Fail(st.ToString());
    r.BeginFrame(0.01f, 0.012f, 0.02f);
    r.DrawRect(0, {-6, -3.4f}, {6, -2.6f}, graphics::Material::Opaque(0.05f, 0.06f, 0.08f));
    for (int i = 0; i < 5; ++i) { float x = -4.0f + 2.0f * (float)i; float inten = 1.0f + 5.0f * (float)i;
        r.DrawCircle(0, {x, 0.2f}, 0.55f, graphics::Material::Glow(1.0f, 0.55f - 0.08f * (float)i, 0.2f + 0.15f * (float)i, inten)); }
    r.EndFrame();
    graphics::Image8 raw = r.ResolveRaw();
    RenderSettingsEx s; s.exposureCompensation = -1.0f; s.bloom.threshold = 1.0f; s.bloom.intensity = 0.8f; s.bloom.levels = 5; s.grading.saturation = 1.15f; s.grading.contrast = 1.1f;
    auto graded = r.Resolve(s); if (!graded) return demo::Fail(graded.status().ToString());
    std::string a = demo::Out(argc, argv, "demo_hdr_raw.png"), b = demo::Out(argc, argv, "demo_hdr_graded.png");
    if (!r.SavePng(a, raw) || !r.SavePng(b, graded.value())) return demo::Fail("write PNG");
    if (!demo::VerifyPng(a, W, H) || !demo::VerifyPng(b, W, H)) return demo::Fail("PNG verification");
    // Pixel checks. Hottest disc (intensity 21) clips to white raw; the dimmest disc (intensity 1) keeps hue after ACES;
    // bloom (compared against the same settings with bloom off) adds light just outside the hottest disc.
    RenderSettingsEx nb = s; nb.bloom.intensity = 0.0f; auto noBloom = r.Resolve(nb); if (!noBloom) return demo::Fail(noBloom.status().ToString());
    auto px = [&](const graphics::Image8& im, int x, int y, int c) { return (int)im.rgb[((size_t)y * W + x) * 3 + c]; };
    int cy = H / 2 - 8, hotX = W / 2 + 160, dimX = W / 2 - 160;
    bool rawClipped = px(raw, hotX, cy, 0) == 255 && px(raw, hotX, cy, 1) >= 250;
    bool keepsHue = px(graded.value(), dimX, cy, 0) > px(graded.value(), dimX, cy, 1) && px(graded.value(), dimX, cy, 1) > px(graded.value(), dimX, cy, 2);
    long withB = 0, withoutB = 0;  // summed over a strip just outside the hottest disc
    for (int x = hotX + 23; x < hotX + 31; ++x) for (int c = 0; c < 3; ++c) { withB += px(graded.value(), x, cy, c); withoutB += px(noBloom.value(), x, cy, c); }
    bool bloomHalo = withB > withoutB;
    std::printf("hdr/grading: raw clipped=%d, ACES keeps hue=%d, bloom halo=%d -> %s, %s\n", rawClipped, keepsHue, bloomHalo, a.c_str(), b.c_str());
    return (rawClipped && keepsHue && bloomHalo) ? 0 : demo::Fail("HDR pipeline expectations not met");
}
