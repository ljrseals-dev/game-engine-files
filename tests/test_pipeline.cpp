// HDR pipeline: exposure, ACES, bloom, grading, LUT (incl. out-of-bounds regression), validation, HLSL parity (textual).
#include <cmath>
#include <fstream>
#include <sstream>
#include "test_util.hpp"
#include "pipeline/exposure.hpp"
#include "pipeline/hdr.hpp"
#include "pipeline/lut.hpp"
#include "ue/ue.hpp"
using namespace ue;
using namespace ue::pipeline;

#ifndef UE_SOURCE_DIR
#define UE_SOURCE_DIR "."
#endif

static std::string Slurp(const std::string& p) { std::ifstream f(p); std::stringstream s; s << f.rdbuf(); return s.str(); }

int main() {
    // Tonemap curve properties
    {
        CHECK_NEAR(TonemapACES(0), 0, 1e-6); CHECK(TonemapACES(1) > 0.8f && TonemapACES(1) < 0.9f);
        bool mono = true; float prev = -1; for (int i = 0; i <= 2000; ++i) { float v = TonemapACES(i * 0.01f); mono = mono && v >= prev; prev = v; }
        CHECK(mono && TonemapACES(1000) < 1.04f);
        float r = 0.18f, g = 0.18f, b = 0.18f; TonemapACESRGB(r, g, b); CHECK(std::fabs(r - g) < 0.02f && std::fabs(g - b) < 0.02f);  // grey stays ~grey
    }
    // Pipeline validation and sanitising
    {
        RenderPipeline p; RenderSettingsEx s; std::vector<float> a(4 * 4 * 4, 0.5f);
        CHECK(!p.Process(a, 4, 3, s) && !p.Process(a, 0, 4, s) && !p.Process(a, -4, -4, s) && a[0] == 0.5f);  // untouched on rejection
        std::vector<float> bad(4 * 4 * 4, 1.0f); bad[0] = NAN; bad[1] = INFINITY; bad[2] = -INFINITY; bad[5] = -3; bad[6] = 1e30f;
        CHECK(p.Process(bad, 4, 4, s));
        bool fin = true; for (float v : bad) fin = fin && std::isfinite(v) && v >= 0 && v <= 1.0f; CHECK(fin);
        std::vector<float> dark(4 * 4 * 4, 0.0f); p.Process(dark, 4, 4, s); CHECK(dark[0] < 0.05f);
    }
    // Exposure: +1 stop doubles linear light before the curve; compensation adds
    {
        RenderPipeline p; RenderSettingsEx s; s.bloom.intensity = 0; s.bloom.threshold = 1e9f;
        auto run = [&](float ev, float comp, float v) { s.exposureEV100 = ev; s.exposureCompensation = comp; std::vector<float> px = {v, v, v, 1}; p.Process(px, 1, 1, s); return px[0]; };
        CHECK(run(1, 0, 0.1f) > run(0, 0, 0.1f) && run(0, 1, 0.1f) == run(1, 0, 0.1f) && run(-8, 0, 1.0f) < 0.1f);
        // matches the documented chain on a single pixel
        float v = 0.3f, r = v, g = v, b = v; TonemapACESRGB(r, g, b); ColorGradingSettings gs; ApplyColorGrading(r, g, b, gs);
        float expect = std::pow(std::clamp(r, 0.f, 1.f), 1.0f / 2.2f); CHECK_NEAR(run(0, 0, 0.3f), expect, 1e-6);
    }
    // Bloom: spreads energy from bright pixels, leaves dark images alone, guards its inputs
    {
        const int W = 32, H = 32; std::vector<float> img(W * H * 4, 0.0f); for (size_t i = 3; i < img.size(); i += 4) img[i] = 1;
        img[((16 * W) + 16) * 4] = img[((16 * W) + 16) * 4 + 1] = img[((16 * W) + 16) * 4 + 2] = 50.0f;
        auto copy = img; Bloom b; BloomSettings bs; bs.threshold = 1; bs.intensity = 0.5f; bs.levels = 4;
        CHECK(b.Apply(img, W, H, bs));
        float neighbour = img[((16 * W) + 17) * 4], far = img[((2 * W) + 2) * 4]; CHECK(neighbour > 0.01f && far == 0.0f && img[((16 * W) + 16) * 4] >= 50.0f);
        std::vector<float> dark(W * H * 4, 0.1f), d2 = dark; b.Apply(d2, W, H, bs); CHECK(d2 == dark);
        std::vector<float> wrong(10); CHECK(!b.Apply(wrong, W, H, bs) && !b.Apply(copy, 0, H, bs));
        BloomSettings weird; weird.levels = -5; auto c2 = copy; CHECK(b.Apply(c2, W, H, weird)); weird.levels = 1000; c2 = copy; CHECK(b.Apply(c2, W, H, weird));
        std::vector<float> one = {9, 9, 9, 1}; CHECK(b.Apply(one, 1, 1, bs));  // 1x1 image with many mip levels
    }
    // Grading maths
    {
        ColorGradingSettings g; float r = 0.8f, gg = 0.2f, b = 0.2f; g.saturation = 0; ApplyColorGrading(r, gg, b, g);
        CHECK_NEAR(r, gg, 1e-6); CHECK_NEAR(gg, b, 1e-6); CHECK_NEAR(r, 0.2126f * 0.8f + 0.7152f * 0.2f + 0.0722f * 0.2f, 1e-5);
        ColorGradingSettings c; c.contrast = 2; float x = 0.5f, y = 0.75f, z = 0.25f; ApplyColorGrading(x, y, z, c); CHECK_NEAR(x, 0.5, 1e-6); CHECK_NEAR(y, 1.0, 1e-6); CHECK_NEAR(z, 0.0, 1e-6);
        ColorGradingSettings gm; gm.gamma = 2; float q = 0.25f, q2 = 0.25f, q3 = 0.25f; ApplyColorGrading(q, q2, q3, gm); CHECK_NEAR(q, 0.5, 1e-6);
        ColorGradingSettings gn; gn.gain = 0.5f; float k = 1, k2 = 1, k3 = 1; ApplyColorGrading(k, k2, k3, gn); CHECK_NEAR(k, 0.5, 1e-6);
    }
    // LUT: identity is a no-op, mapped LUT applies, lookup interpolates
    {
        Lut3D id = Lut3D::Identity(9); float o[3]; id.Sample(0.3f, 0.6f, 0.9f, o); CHECK_NEAR(o[0], 0.3, 1e-5); CHECK_NEAR(o[1], 0.6, 1e-5); CHECK_NEAR(o[2], 0.9, 1e-5);
        id.Sample(-5, NAN, 7, o); CHECK(o[0] == 0 && o[1] == 0 && o[2] == 1);
        ColorGradingSettings gs; id.ApplyTo(gs); CHECK(gs.LutUsable() && gs.lutSize == 9 && gs.lut.size() == 9 * 9 * 9 * 4);
        float r = 0.37f, g = 0.52f, b = 0.81f; ApplyColorGrading(r, g, b, gs); CHECK_NEAR(r, 0.37, 1e-4); CHECK_NEAR(g, 0.52, 1e-4); CHECK_NEAR(b, 0.81, 1e-4);
        // inverting LUT
        std::vector<float> d; for (int i = 0; i < 2 * 2 * 2; ++i) { int r2 = i / 4, g2 = (i / 2) % 2, b2 = i % 2; d.push_back(1.0f - r2); d.push_back(1.0f - g2); d.push_back(1.0f - b2); }
        auto inv = Lut3D::Create(2, d); CHECK(inv.ok()); inv.value().Sample(0.25f, 0.5f, 1.0f, o); CHECK_NEAR(o[0], 0.75, 1e-5); CHECK_NEAR(o[1], 0.5, 1e-5); CHECK_NEAR(o[2], 0.0, 1e-5);
        CHECK(!Lut3D::Create(1, {}).ok() && !Lut3D::Create(2, std::vector<float>(5)).ok() && !Lut3D::Create(200, {}).ok());
        d[3] = NAN; CHECK(!Lut3D::Create(2, d).ok());
        Lut3D empty; empty.Sample(0.1f, 0.2f, 0.3f, o); CHECK(o[0] == 0.1f && empty.Empty());
    }
    // REGRESSION: undersized / oversized LUT used to read out of bounds (ASan would abort); now ignored
    {
        ColorGradingSettings gs; gs.lutSize = 16; gs.lut.assign(10, 0.5f);
        CHECK(!gs.LutUsable()); float r = 0.4f, g = 0.4f, b = 0.4f; ApplyColorGrading(r, g, b, gs); CHECK_NEAR(r, 0.4, 1e-6);
        gs.lutSize = 100000; CHECK(!gs.LutUsable()); gs.lutSize = -3; CHECK(!gs.LutUsable()); gs.lutSize = 0; CHECK(!gs.LutUsable());
        gs.lutSize = 2; gs.lut.assign(2 * 2 * 2 * 4, 0.25f); CHECK(gs.LutUsable()); ApplyColorGrading(r, g, b, gs); CHECK_NEAR(r, 0.25, 1e-6);
    }
    // .cube parsing (red-fastest in file -> red-slowest internally)
    {
        std::string cube = "TITLE \"t\"\n# c\nLUT_3D_SIZE 2\nDOMAIN_MIN 0 0 0\nDOMAIN_MAX 1 1 1\n";
        for (int b = 0; b < 2; ++b) for (int g = 0; g < 2; ++g) for (int r = 0; r < 2; ++r) cube += std::to_string(r) + " " + std::to_string(g) + " " + std::to_string(b) + "\n";
        auto l = Lut3D::ParseCube(cube); CHECK(l.ok() && l.value().Size() == 2);
        float o[3]; if (l.ok()) { l.value().Sample(0.2f, 0.7f, 0.4f, o); CHECK_NEAR(o[0], 0.2, 1e-5); CHECK_NEAR(o[1], 0.7, 1e-5); CHECK_NEAR(o[2], 0.4, 1e-5); }
        auto sw = Lut3D::ParseCube("LUT_3D_SIZE 2\n0 0 0\n1 0 0\n0 1 0\n1 1 0\n0 0 1\n1 0 1\n0 1 1\n1 1 1\n"); CHECK(sw.ok());
        CHECK(!Lut3D::ParseCube("").ok() && !Lut3D::ParseCube("LUT_3D_SIZE 2\n0 0 0\n").ok() && !Lut3D::ParseCube("0 0 0\nLUT_3D_SIZE 2\n").ok());
        CHECK(!Lut3D::ParseCube("LUT_1D_SIZE 4\n").ok() && !Lut3D::ParseCube("LUT_3D_SIZE 2\nLUT_3D_SIZE 2\n").ok() && !Lut3D::ParseCube("LUT_3D_SIZE 1\n").ok());
        CHECK(!Lut3D::ParseCube("LUT_3D_SIZE 2\nDOMAIN_MAX 2 2 2\n").ok());
        auto bad = Lut3D::ParseCube("LUT_3D_SIZE 2\n0 0 x\n"); CHECK(!bad.ok() && bad.status().error().line == 2);
        CHECK(!Lut3D::ParseCube("LUT_3D_SIZE 2\n0 0\n").ok() && !Lut3D::ParseCube("LUT_3D_SIZE 2\n0 0 0 0\n").ok() && !Lut3D::ParseCube("LUT_3D_SIZE 2\n0 0 nan\n").ok());
    }
    // Exposure helpers
    {
        CHECK_NEAR(EV100(1.0f, 1.0f, 100.0f), 0, 1e-5); CHECK_NEAR(EV100(16, 1.0f / 100, 100), 14.64, 0.01); CHECK_NEAR(EV100(2, 1, 200), 1, 1e-5);
        CHECK(std::isnan(EV100(0, 1, 100)) && std::isnan(EV100(1, -1, 100)) && std::isnan(EV100(1, 1, 0)));
        CHECK_NEAR(PhysicalExposure(0), 1.0 / 1.2, 1e-6); CHECK_NEAR(std::log2(PhysicalExposure(5)), StopsForEV100(5), 1e-5);
        CHECK_NEAR(StopsForLuminance(0.18f), 0, 1e-6); CHECK_NEAR(StopsForLuminance(0.36f), -1, 1e-5); CHECK_NEAR(StopsForLuminance(0.09f), 1, 1e-5);
        CHECK(std::isfinite(StopsForLuminance(0)) && std::isfinite(EV100ForLuminance(0)));
        auto im = HdrImage::Create(4, 4, 0.18f, 0.18f, 0.18f).value(); CHECK_NEAR(AverageLuminance(im), 0.18, 1e-5); CHECK_NEAR(LogAverageLuminance(im), 0.18, 2e-3);
        HdrImage inv; CHECK(AverageLuminance(inv) == 0 && LogAverageLuminance(inv) == 0);
        AutoExposure ae; for (int i = 0; i < 600; ++i) ae.Update(0.045f, 1 / 60.0f);  // dark scene: brighten by 2 stops
        CHECK_NEAR(ae.stops, 2, 0.01);
        float before = ae.stops; ae.Update(NAN, 1); ae.Update(0.045f, 0); CHECK(ae.stops == before);
        AutoExposure up; for (int i = 0; i < 2000; ++i) up.Update(1e-9f, 1 / 60.0f); CHECK_NEAR(up.stops, up.maxStops, 1e-3);
        AutoExposure lim; lim.Update(0.18f, 0.1f); CHECK_NEAR(lim.stops, 0, 1e-6);
        AutoExposure fast, slow; fast.Update(0.0225f, 0.1f); slow.Update(1.44f, 0.1f); CHECK(fast.stops / 3 > -slow.stops / 3 * 0.99f);  // brightening reacts faster (speedUp 3 vs speedDown 1) per stop
    }
    // HdrImage + Process end to end
    {
        auto im = HdrImage::Create(8, 8, 3.0f, 1.0f, 0.5f).value(); RenderSettingsEx s;
        CHECK(Process(im, s).ok()); auto rgb = ToRgb8(im); CHECK(rgb.size() == 8 * 8 * 3 && rgb[0] > rgb[1] && rgb[1] > rgb[2]);
    }
    // HLSL parity (textual): constants and stage order must match the CPU implementation
    {
        std::string hlsl = Slurp(std::string(UE_SOURCE_DIR) + "/shaders/post_process.hlsl");
        CHECK(!hlsl.empty());
        auto has = [&](const std::string& t) { return hlsl.find(t) != std::string::npos; };
        std::vector<double> nums; { const char* c = hlsl.c_str(); while (*c) { char* e; double d = std::strtod(c, &e); if (e != c) { nums.push_back(d); c = e; } else ++c; } }
        auto hasNum = [&](double v) { for (double d : nums) if (std::fabs(d - v) < 1e-6) return true; return false; };
        for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) { CHECK(hasNum(ACES_INPUT[i][j])); CHECK(hasNum(ACES_OUTPUT[i][j])); }
        CHECK(has("2.51") && has("0.03") && has("2.43") && has("0.59") && has("0.14"));
        CHECK(has("0.2126, 0.7152, 0.0722") && has("exp2(gExposureEV100 + gExposureCompensation)") && has("pow(saturate(hdr.rgb), 1.0 / 2.2)"));
        auto pos = [&](const std::string& t) { return hlsl.find(t); };
        CHECK(pos("exp2(") < pos("ACESInput(hdr.rgb)") && pos("ACESInput(hdr.rgb)") < pos("TonemapACES(hdr.rgb)") && pos("TonemapACES(hdr.rgb)") < pos("ACESOutput(hdr.rgb)") && pos("ACESOutput(hdr.rgb)") < pos("lerp(lum.xxx") && pos("lerp(lum.xxx") < pos("pow(saturate"));
        CHECK(!has("saturate((x * (a * x + b))"));  // curve must not clamp (CPU does not)
        float a = ACES_INPUT[0][0]; (void)a;
    }
    return tu::Finish("pipeline");
}
