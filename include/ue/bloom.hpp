#pragma once
#include <vector>
#include <algorithm>
#include <cmath>

namespace ue {

struct BloomSettings {
    float threshold = 0.9f;
    float intensity = 0.04f;
    int   levels    = 5;
};

// Simple CPU bloom: downsample by 2 each level, blur, upsample and add.
// Works on linear HDR (values > 1 allowed).
class Bloom {
public:
    // Returns false (buffer untouched) when the buffer does not match w*h*4 or the dimensions are not positive.
    bool Apply(std::vector<float>& rgba, int w, int h, const BloomSettings& settings) const {
        if (w <= 0 || h <= 0 || rgba.size() != (size_t)w * (size_t)h * 4) return false;
        BloomSettings s = settings;
        s.levels = std::min(std::max(s.levels, 1), 12);
        std::vector<std::vector<float>> mips;
        std::vector<int> mw, mh;

        // Extract bright pixels at level 0
        std::vector<float> bright(rgba.size(), 0.0f);
        for (size_t i = 0; i < rgba.size(); i += 4) {
            float r = rgba[i], g = rgba[i+1], b = rgba[i+2];
            float lum = 0.2126f*r + 0.7152f*g + 0.0722f*b;
            if (lum > s.threshold) {
                bright[i]   = r;
                bright[i+1] = g;
                bright[i+2] = b;
                bright[i+3] = 1.0f;
            }
        }
        mips.push_back(std::move(bright));
        mw.push_back(w); mh.push_back(h);

        // Downsample
        for (int l = 1; l < s.levels; ++l) {
            int pw = mw.back(), ph = mh.back();
            int nw = std::max(1, pw / 2), nh = std::max(1, ph / 2);
            std::vector<float> dst((size_t)nw * nh * 4, 0.0f);
            for (int y = 0; y < nh; ++y) {
                for (int x = 0; x < nw; ++x) {
                    // Box filter 2x2
                    for (int c = 0; c < 4; ++c) {
                        float sum = 0.0f;
                        for (int dy = 0; dy < 2; ++dy)
                            for (int dx = 0; dx < 2; ++dx) {
                                int sy = std::min(ph - 1, y*2 + dy);
                                int sx = std::min(pw - 1, x*2 + dx);
                                sum += mips.back()[((size_t)sy * pw + sx) * 4 + c];
                            }
                        dst[((size_t)y * nw + x) * 4 + c] = sum * 0.25f;
                    }
                }
            }
            mips.push_back(std::move(dst));
            mw.push_back(nw); mh.push_back(nh);
        }

        // Upsample and accumulate (additive)
        for (int l = (int)mips.size() - 2; l >= 0; --l) {
            int sw = mw[l+1], sh = mh[l+1];
            int dw = mw[l],   dh = mh[l];
            std::vector<float> up((size_t)dw * dh * 4, 0.0f);
            // Nearest upsample for CPU demo (could be bilinear)
            for (int y = 0; y < dh; ++y) {
                for (int x = 0; x < dw; ++x) {
                    int sx = std::min(sw - 1, x * sw / dw);
                    int sy = std::min(sh - 1, y * sh / dh);
                    for (int c = 0; c < 4; ++c)
                        up[((size_t)y * dw + x) * 4 + c] = mips[l+1][((size_t)sy * sw + sx) * 4 + c];
                }
            }
            for (size_t i = 0; i < up.size(); ++i)
                mips[l][i] += up[i] * s.intensity;
        }

        // Add bloom back to original
        for (size_t i = 0; i < rgba.size(); ++i)
            if ((i & 3) != 3) rgba[i] += mips[0][i];  // colour only: bloom never changes alpha
        return true;
    }
};

}  // namespace ue
