#pragma once
// Basic unlit materials for the software renderer. Colours are linear; `intensity` > 1 produces HDR values
// that the post-process pipeline (bloom / ACES) turns into glow.
#include <cmath>
#include <cstdint>

namespace ue::graphics {

enum class BlendMode : std::uint8_t { Opaque, Alpha, Additive };

struct Material {
    float r = 1, g = 1, b = 1;  // linear colour
    float alpha = 1;            // coverage for Alpha / Additive blending
    float intensity = 1;        // HDR multiplier applied to rgb
    BlendMode blend = BlendMode::Opaque;
    bool depthTest = true, depthWrite = true;

    bool Valid() const {
        return std::isfinite(r) && std::isfinite(g) && std::isfinite(b) && std::isfinite(alpha) && std::isfinite(intensity)
            && r >= 0 && g >= 0 && b >= 0 && alpha >= 0 && alpha <= 1 && intensity >= 0;
    }
    static Material Opaque(float r, float g, float b, float intensity = 1) { Material m; m.r = r; m.g = g; m.b = b; m.intensity = intensity; return m; }
    static Material Transparent(float r, float g, float b, float alpha) { Material m; m.r = r; m.g = g; m.b = b; m.alpha = alpha; m.blend = BlendMode::Alpha; m.depthWrite = false; return m; }
    static Material Glow(float r, float g, float b, float intensity, float alpha = 1) { Material m; m.r = r; m.g = g; m.b = b; m.intensity = intensity; m.alpha = alpha; m.blend = BlendMode::Additive; m.depthWrite = false; return m; }
};

}  // namespace ue::graphics
