#pragma once
// HDR image helpers around the ue:: post-process pipeline: colour-space conversion, validated processing,
// LDR 8-bit output. The pipeline stages themselves live in ue/{bloom,tonemap,color_grading,render_pipeline}.hpp.
#include <cmath>
#include <cstdint>
#include <vector>
#include "core/result.hpp"
#include "ue/render_pipeline.hpp"

namespace ue::pipeline {

// IEC 61966-2-1 sRGB transfer functions (piecewise, exact).
inline float SrgbToLinear(float c) {
    if (!(c > 0.0f)) return 0.0f;
    if (c >= 1.0f) return 1.0f;
    return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
}
inline float LinearToSrgb(float c) {
    if (!(c > 0.0f)) return 0.0f;
    if (c >= 1.0f) return 1.0f;
    return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
}
inline std::uint8_t ToByte(float v) {  // round-to-nearest, clamped, NaN -> 0
    if (!(v > 0.0f)) return 0;
    if (v >= 1.0f) return 255;
    return (std::uint8_t)(v * 255.0f + 0.5f);
}
inline float Luminance(float r, float g, float b) { return 0.2126f * r + 0.7152f * g + 0.0722f * b; }

// Linear-light float RGBA image (the HDR frame buffer layout used by RenderPipeline).
struct HdrImage {
    int width = 0, height = 0;
    std::vector<float> rgba;

    static core::Result<HdrImage> Create(int w, int h, float r = 0, float g = 0, float b = 0, float a = 1) {
        if (w < 1 || h < 1 || w > 16384 || h > 16384 || (std::uint64_t)w * (std::uint64_t)h > (1ull << 26))
            return core::Result<HdrImage>(core::ErrorCode::OutOfRange, "image size must be 1..16384 per side and <= 64M pixels");
        HdrImage im; im.width = w; im.height = h;
        im.rgba.resize((size_t)w * (size_t)h * 4);
        for (size_t i = 0; i < im.rgba.size(); i += 4) { im.rgba[i] = r; im.rgba[i + 1] = g; im.rgba[i + 2] = b; im.rgba[i + 3] = a; }
        return im;
    }
    bool Valid() const { return width > 0 && height > 0 && rgba.size() == (size_t)width * (size_t)height * 4; }
    bool InBounds(int x, int y) const { return x >= 0 && y >= 0 && x < width && y < height; }
    // Bounds-checked access; out-of-range reads return false and leave `out` untouched.
    bool Get(int x, int y, float out[4]) const {
        if (!Valid() || !InBounds(x, y)) return false;
        const float* p = &rgba[((size_t)y * width + x) * 4];
        for (int i = 0; i < 4; ++i) out[i] = p[i];
        return true;
    }
    bool Set(int x, int y, float r, float g, float b, float a = 1) {
        if (!Valid() || !InBounds(x, y)) return false;
        float* p = &rgba[((size_t)y * width + x) * 4];
        p[0] = r; p[1] = g; p[2] = b; p[3] = a;
        return true;
    }
};

// Runs the full ue pipeline in place (bloom -> exposure -> ACES -> grading -> display gamma 2.2).
// The result is display-referred in [0,1]; use ToRgb8() to quantise it.
inline core::Status Process(HdrImage& im, const ue::RenderSettingsEx& settings) {
    if (!im.Valid()) return core::Status(core::ErrorCode::InvalidArgument, "HdrImage has inconsistent dimensions");
    ue::RenderPipeline pipe;
    if (!pipe.Process(im.rgba, im.width, im.height, settings)) return core::Status(core::ErrorCode::InvalidArgument, "pipeline rejected the buffer");
    return core::Status::Ok();
}

// Quantises display-referred RGBA (already gamma-encoded by Process) to packed 8-bit RGB.
inline std::vector<std::uint8_t> ToRgb8(const HdrImage& im) {
    std::vector<std::uint8_t> out;
    if (!im.Valid()) return out;
    out.resize((size_t)im.width * (size_t)im.height * 3);
    for (size_t i = 0, j = 0; i < im.rgba.size(); i += 4, j += 3) { out[j] = ToByte(im.rgba[i]); out[j + 1] = ToByte(im.rgba[i + 1]); out[j + 2] = ToByte(im.rgba[i + 2]); }
    return out;
}
// Direct linear -> sRGB 8-bit encode with no tonemapping (for UI / debug buffers).
inline std::vector<std::uint8_t> LinearToRgb8Srgb(const HdrImage& im) {
    std::vector<std::uint8_t> out;
    if (!im.Valid()) return out;
    out.resize((size_t)im.width * (size_t)im.height * 3);
    for (size_t i = 0, j = 0; i < im.rgba.size(); i += 4, j += 3)
        for (int c = 0; c < 3; ++c) out[j + (size_t)c] = ToByte(LinearToSrgb(im.rgba[i + (size_t)c]));
    return out;
}
// 8-bit sRGB RGB -> linear float RGBA (alpha 1).
inline core::Result<HdrImage> FromRgb8Srgb(const std::uint8_t* rgb, int w, int h) {
    auto im = HdrImage::Create(w, h);
    if (!im || !rgb) return im.ok() ? core::Result<HdrImage>(core::ErrorCode::InvalidArgument, "null pixel data") : im;
    for (size_t i = 0, j = 0; i < im.value().rgba.size(); i += 4, j += 3)
        for (int c = 0; c < 3; ++c) im.value().rgba[i + (size_t)c] = SrgbToLinear(rgb[j + (size_t)c] / 255.0f);
    return im;
}
inline float AverageLuminance(const HdrImage& im) {
    if (!im.Valid()) return 0.0f;
    double sum = 0;
    for (size_t i = 0; i < im.rgba.size(); i += 4) sum += Luminance(im.rgba[i], im.rgba[i + 1], im.rgba[i + 2]);
    return (float)(sum / (double)(im.rgba.size() / 4));
}

}  // namespace ue::pipeline
