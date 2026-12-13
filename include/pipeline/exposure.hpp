#pragma once
// Exposure helpers: photographic EV100 maths and a smoothed auto-exposure controller.
// Note: ue::RenderSettingsEx::exposureEV100 is applied as a gain of 2^stops. These helpers convert camera
// parameters or measured luminance into such a stop value (StopsForEV100 / StopsForLuminance).
#include <algorithm>
#include <cmath>
#include <vector>
#include "pipeline/hdr.hpp"

namespace ue::pipeline {

// EV at ISO 100: log2(N^2 / t * 100 / ISO). Returns NaN for non-positive inputs.
inline float EV100(float aperture, float shutterSeconds, float iso) {
    if (!(aperture > 0 && shutterSeconds > 0 && iso > 0)) return std::nanf("");
    return std::log2(aperture * aperture / shutterSeconds * 100.0f / iso);
}
// Saturation-based exposure (Lagarde & de Rousiers): scene luminance that just saturates = 1.2 * 2^EV100.
inline float PhysicalExposure(float ev100) { return 1.0f / (1.2f * std::exp2(ev100)); }
inline float StopsForEV100(float ev100) { return -std::log2(1.2f) - ev100; }  // == log2(PhysicalExposure(ev100))
// Average-luminance metering with reflected-light constant K = 12.5.
inline float EV100ForLuminance(float avgLuminance) { return std::log2(std::max(avgLuminance, 1e-6f) * 100.0f / 12.5f); }
// Gain (in stops) that maps `avgLuminance` to mid-grey `target` (default 0.18).
inline float StopsForLuminance(float avgLuminance, float target = 0.18f) {
    return std::log2(std::max(target, 1e-6f) / std::max(avgLuminance, 1e-6f));
}
// Log-average luminance (geometric mean), robust against a few very bright pixels.
inline float LogAverageLuminance(const HdrImage& im) {
    if (!im.Valid()) return 0.0f;
    double sum = 0;
    for (size_t i = 0; i < im.rgba.size(); i += 4)
        sum += std::log(1e-4 + (double)Luminance(std::max(0.0f, im.rgba[i]), std::max(0.0f, im.rgba[i + 1]), std::max(0.0f, im.rgba[i + 2])));
    return (float)std::exp(sum / (double)(im.rgba.size() / 4));
}

// Eye-adaptation: moves current stops toward the metered target exponentially (faster when brightening the image).
struct AutoExposure {
    float stops = 0, minStops = -6, maxStops = 6, speedUp = 3.0f, speedDown = 1.0f, targetGrey = 0.18f;
    float Update(float avgLuminance, float dt) {
        if (!(dt > 0) || !std::isfinite(avgLuminance)) return stops;
        float goal = std::min(std::max(StopsForLuminance(avgLuminance, targetGrey), minStops), maxStops);
        float speed = goal > stops ? speedUp : speedDown;
        stops += (goal - stops) * (1.0f - std::exp(-speed * dt));
        stops = std::min(std::max(stops, minStops), maxStops);
        return stops;
    }
};

}  // namespace ue::pipeline
