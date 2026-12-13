#pragma once
#include <vector>
#include <algorithm>
#include <cmath>
#include "ue/tonemap.hpp"

namespace ue {

struct ColorGradingSettings {
    float saturation = 1.0f;
    float contrast   = 1.0f;
    float gamma      = 1.0f;
    float gain       = 1.0f;
    // Optional 3D LUT: size N, data in RGBA (N*N*N*4), index = ((r*N + g)*N + b)*4 (red varies slowest).
    // A LUT that is not exactly usable (N out of [1,256] or too little data) is ignored, never read out of bounds.
    int lutSize = 0;
    std::vector<float> lut;

    bool LutUsable() const {
        if (lutSize < 1 || lutSize > 256) return false;
        size_t n = (size_t)lutSize;
        return lut.size() >= n * n * n * 4;
    }
};

inline void ApplyColorGrading(float& r, float& g, float& b,
                              const ColorGradingSettings& s) {
    // Saturation (luminance-preserving)
    float lum = 0.2126f*r + 0.7152f*g + 0.0722f*b;
    r = lum + (r - lum) * s.saturation;
    g = lum + (g - lum) * s.saturation;
    b = lum + (b - lum) * s.saturation;

    // Contrast around 0.5
    r = (r - 0.5f) * s.contrast + 0.5f;
    g = (g - 0.5f) * s.contrast + 0.5f;
    b = (b - 0.5f) * s.contrast + 0.5f;

    // Gain
    r *= s.gain; g *= s.gain; b *= s.gain;

    // Gamma (inverse)
    if (s.gamma != 1.0f) {
        float inv = 1.0f / s.gamma;
        r = std::pow(std::max(0.0f, r), inv);
        g = std::pow(std::max(0.0f, g), inv);
        b = std::pow(std::max(0.0f, b), inv);
    }

    // Optional LUT (trilinear)
    if (s.LutUsable()) {
        int N = s.lutSize;
        auto sample = [&](float x, float y, float z) {
            // clamp & scale to [0, N-1]
            x = std::clamp(x, 0.0f, 1.0f) * (N - 1);
            y = std::clamp(y, 0.0f, 1.0f) * (N - 1);
            z = std::clamp(z, 0.0f, 1.0f) * (N - 1);
            int ix = (int)x, iy = (int)y, iz = (int)z;
            float fx = x - ix, fy = y - iy, fz = z - iz;
            auto idx = [&](int a, int b_, int c, int ch) -> size_t {
                return ((size_t)a * N * N + (size_t)b_ * N + c) * 4 + ch;
            };
            // trilinear interpolation (simplified, per channel)
            float out[4] = {0,0,0,0};
            for (int ch = 0; ch < 3; ++ch) {
                float c000 = s.lut[idx(ix, iy, iz, ch)];
                float c100 = s.lut[idx(std::min(ix+1,N-1), iy, iz, ch)];
                float c010 = s.lut[idx(ix, std::min(iy+1,N-1), iz, ch)];
                float c110 = s.lut[idx(std::min(ix+1,N-1), std::min(iy+1,N-1), iz, ch)];
                float c001 = s.lut[idx(ix, iy, std::min(iz+1,N-1), ch)];
                float c101 = s.lut[idx(std::min(ix+1,N-1), iy, std::min(iz+1,N-1), ch)];
                float c011 = s.lut[idx(ix, std::min(iy+1,N-1), std::min(iz+1,N-1), ch)];
                float c111 = s.lut[idx(std::min(ix+1,N-1), std::min(iy+1,N-1), std::min(iz+1,N-1), ch)];
                float c00 = c000*(1-fx) + c100*fx;
                float c01 = c010*(1-fx) + c110*fx;
                float c10 = c001*(1-fx) + c101*fx;
                float c11 = c011*(1-fx) + c111*fx;
                float c0 = c00*(1-fy) + c01*fy;
                float c1 = c10*(1-fy) + c11*fy;
                out[ch] = c0*(1-fz) + c1*fz;
            }
            r = out[0]; g = out[1]; b = out[2];
        };
        sample(r, g, b);
    }
}

}  // namespace ue
