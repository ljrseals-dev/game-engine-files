// Minimal demo of the HDR → Bloom → ACES → Grade → Gamma pipeline (CPU side).
#include <cstdio>
#include <string>
#include <vector>
#include <cmath>
#include <fstream>
#include "ue/ue.hpp"
#include "eng/gif.hpp"

using namespace ue;
using namespace eng;

int main(int argc, char** argv) {
    const std::string outPath = (argc > 1 ? std::string(argv[1]) : std::string("docs")) + "/pipeline_demo.gif";
    const int W = 320, H = 180, FRAMES = 24;
    RenderPipeline pipe;
    RenderSettingsEx settings;
    settings.exposureEV100 = 0.0f;
    settings.bloom.threshold = 0.7f;
    settings.bloom.intensity = 0.12f;
    settings.bloom.levels = 4;
    settings.grading.saturation = 1.1f;
    settings.grading.contrast = 1.05f;
    settings.grading.gain = 1.0f;

    GifEncoder enc;
    enc.Begin(W, H, 0);
    std::vector<uint8_t> rgb((size_t)W * H * 3);

    for (int f = 0; f < FRAMES; ++f) {
        float t = f / 24.0f;
        std::vector<float> rgba((size_t)W * H * 4, 0.015f);

        float cx = W * 0.5f + std::sin(t * 6.28f) * 50.0f;
        float cy = H * 0.5f + std::cos(t * 3.5f) * 25.0f;
        float radius = 32.0f;
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                float dx = x - cx, dy = y - cy;
                float d = std::sqrt(dx*dx + dy*dy);
                if (d < radius) {
                    float intensity = 5.5f * (1.0f - d / radius);
                    size_t i = ((size_t)y * W + x) * 4;
                    rgba[i]   = intensity * 1.4f;
                    rgba[i+1] = intensity * 0.55f;
                    rgba[i+2] = intensity * 0.25f;
                    rgba[i+3] = 1.0f;
                }
            }
        }

        pipe.Process(rgba, W, H, settings);

        for (size_t i = 0, j = 0; i < rgba.size(); i += 4, j += 3) {
            rgb[j]   = (uint8_t)std::clamp(rgba[i]   * 255.0f, 0.0f, 255.0f);
            rgb[j+1] = (uint8_t)std::clamp(rgba[i+1] * 255.0f, 0.0f, 255.0f);
            rgb[j+2] = (uint8_t)std::clamp(rgba[i+2] * 255.0f, 0.0f, 255.0f);
        }
        enc.AddFrame(rgb.data(), 4);
    }
    enc.End();

    std::ofstream out(outPath, std::ios::binary);
    out.write(reinterpret_cast<const char*>(enc.bytes.data()), (std::streamsize)enc.bytes.size());
    out.flush();
    if (!out) { std::fprintf(stderr, "FAILED to write %s\n", outPath.c_str()); return 1; }
    std::printf("wrote %s (%d frames, ACES + bloom)\n", outPath.c_str(), FRAMES);
    return 0;
}
