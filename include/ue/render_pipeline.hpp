#pragma once
#include <vector>
#include <cmath>
#include <algorithm>
#include "ue/tonemap.hpp"
#include "ue/bloom.hpp"
#include "ue/color_grading.hpp"

namespace ue {

struct RenderSettingsEx {
    float exposureEV100 = 0.0f;
    float exposureCompensation = 0.0f;  // EV bias
    BloomSettings bloom;
    ColorGradingSettings grading;
};

class RenderPipeline {
public:
    static constexpr float kMaxHdr = 65504.0f;  // largest finite half-float: +inf and overflow clamp here

    // In-place: HDR linear RGBA -> bloom -> exposure -> ACES -> grading -> gamma
    // Exposure is a gain of 2^(EV + compensation) in stops (not a calibrated camera model; see ue/exposure helpers
    // in pipeline/exposure.hpp for physical EV100 conversion).
    // Returns false and leaves the buffer untouched if rgba.size() != w*h*4 or w/h <= 0.
    // Input sanitising: NaN and negative values become 0, +inf and overflow clamp to kMaxHdr.
    bool Process(std::vector<float>& rgba, int w, int h,
                 const RenderSettingsEx& s) const {
        if (w <= 0 || h <= 0 || rgba.size() != (size_t)w * (size_t)h * 4) return false;
        for (float& v : rgba) {
            if (!(v > 0.0f)) v = 0.0f;          // NaN, -inf, negatives, -0
            else if (v > kMaxHdr) v = kMaxHdr;  // +inf and overflow
        }
        // 1. Bloom (still HDR)
        Bloom bloom;
        bloom.Apply(rgba, w, h, s.bloom);

        // 2. Exposure (EV100 → multiplier)
        float exposure = std::exp2(s.exposureEV100 + s.exposureCompensation);
        for (size_t i = 0; i < rgba.size(); i += 4) {
            rgba[i]   *= exposure;
            rgba[i+1] *= exposure;
            rgba[i+2] *= exposure;
        }

        // 3. ACES tonemap (per pixel)
        for (size_t i = 0; i < rgba.size(); i += 4) {
            TonemapACESRGB(rgba[i], rgba[i+1], rgba[i+2]);
        }

        // 4. Colour grading (LDR)
        for (size_t i = 0; i < rgba.size(); i += 4) {
            ApplyColorGrading(rgba[i], rgba[i+1], rgba[i+2], s.grading);
        }

        // 5. Gamma 2.2 (for display)
        for (size_t i = 0; i < rgba.size(); i += 4) {
            rgba[i]   = std::pow(std::clamp(rgba[i], 0.0f, 1.0f), 1.0f/2.2f);
            rgba[i+1] = std::pow(std::clamp(rgba[i+1], 0.0f, 1.0f), 1.0f/2.2f);
            rgba[i+2] = std::pow(std::clamp(rgba[i+2], 0.0f, 1.0f), 1.0f/2.2f);
        }
        return true;
    }
};

}  // namespace ue
