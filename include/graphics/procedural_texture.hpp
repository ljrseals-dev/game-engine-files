#pragma once
// Deterministic, dependency-free procedural RGB textures for the software renderer.
// Coordinates are normalized; Repeat mode wraps both axes and Clamp mode clamps to edge texels.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "graphics/image_io.hpp"

namespace ue::graphics {

enum class TextureAddressMode : std::uint8_t { Clamp, Repeat };

namespace procedural_detail {
inline std::uint32_t Hash(std::uint32_t x, std::uint32_t y, std::uint32_t seed) {
    std::uint32_t h = seed ^ (x * 0x9E3779B9u) ^ (y * 0x85EBCA6Bu);
    h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu; h ^= h >> 16;
    return h;
}
inline float Unit(std::uint32_t x, std::uint32_t y, std::uint32_t seed) {
    return (Hash(x, y, seed) & 0x00FFFFFFu) / 16777215.0f;
}
inline float Smooth(float t) { return t * t * (3.0f - 2.0f * t); }
inline float PeriodicNoise(float x, float y, int cellsX, int cellsY, std::uint32_t seed) {
    const int ix = (int)std::floor(x), iy = (int)std::floor(y);
    const float fx = Smooth(x - ix), fy = Smooth(y - iy);
    auto at = [&](int px, int py) {
        const int wx = (px % cellsX + cellsX) % cellsX, wy = (py % cellsY + cellsY) % cellsY;
        return Unit((std::uint32_t)wx, (std::uint32_t)wy, seed);
    };
    const float a = at(ix, iy) + (at(ix + 1, iy) - at(ix, iy)) * fx;
    const float b = at(ix, iy + 1) + (at(ix + 1, iy + 1) - at(ix, iy + 1)) * fx;
    return a + (b - a) * fy;
}
inline std::uint8_t Byte(float v) {
    return (std::uint8_t)std::lround(std::max(0.0f, std::min(1.0f, v)) * 255.0f);
}
}  // namespace procedural_detail

// Creates a seamless stone/cavern surface. The same dimensions and seed always produce identical RGB bytes.
// Limits are deliberately conservative for predictable memory use on portable/embedded targets.
inline core::Result<Image8> GenerateStoneTexture(int width, int height, std::uint32_t seed = 1) {
    if (width < 1 || height < 1 || width > 4096 || height > 4096 ||
        (std::uint64_t)width * (std::uint64_t)height > (1ull << 22))
        return core::Result<Image8>(core::ErrorCode::OutOfRange, "texture dimensions must be 1..4096 and <= 4M pixels");

    Image8 image; image.width = width; image.height = height;
    image.rgb.resize((size_t)width * (size_t)height * 3);
    using namespace procedural_detail;
    for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
        const float u = (float)x / (float)width, v = (float)y / (float)height;
        const float broad = PeriodicNoise(u * 4.0f, v * 4.0f, 4, 4, seed);
        const float mid = PeriodicNoise(u * 12.0f, v * 12.0f, 12, 12, seed + 17u);
        const float fine = PeriodicNoise(u * 32.0f, v * 32.0f, 32, 32, seed + 31u);
        const float ridge = 1.0f - std::min(1.0f, std::fabs(mid - 0.5f) * 5.0f);
        const float tone = std::max(0.0f, std::min(1.0f, 0.52f * broad + 0.30f * mid + 0.13f * fine + 0.05f * ridge));
        const float vein = std::max(0.0f, 1.0f - std::fabs(broad - mid) * 9.0f) * 0.10f;
        const size_t i = ((size_t)y * (size_t)width + (size_t)x) * 3;
        image.rgb[i] = Byte(0.16f + tone * 0.34f + vein);
        image.rgb[i + 1] = Byte(0.19f + tone * 0.36f + vein);
        image.rgb[i + 2] = Byte(0.23f + tone * 0.39f + vein * 1.2f);
    }
    return image;
}

// Returns normalized RGB values in [0,1]. Sampling is bilinear at normalized texel-space coordinates.
inline std::array<float, 3> SampleTexture(const Image8& image, float u, float v,
                                         TextureAddressMode address = TextureAddressMode::Repeat) {
    if (!image.Valid() || !std::isfinite(u) || !std::isfinite(v)) return {{0.0f, 0.0f, 0.0f}};
    auto coordinate = [&](float value, int size) {
        if (address == TextureAddressMode::Repeat) {
            value -= std::floor(value);
            return value * (float)size - 0.5f;
        }
        return std::max(0.0f, std::min((float)(size - 1), value * (float)size - 0.5f));
    };
    const float x = coordinate(u, image.width), y = coordinate(v, image.height);
    const int x0raw = (int)std::floor(x), y0raw = (int)std::floor(y);
    const float tx = x - x0raw, ty = y - y0raw;
    auto index = [&](int p, int size) {
        if (address == TextureAddressMode::Repeat) return (p % size + size) % size;
        return std::max(0, std::min(size - 1, p));
    };
    const int x0 = index(x0raw, image.width), x1 = index(x0raw + 1, image.width);
    const int y0 = index(y0raw, image.height), y1 = index(y0raw + 1, image.height);
    std::array<float, 3> result{{0, 0, 0}};
    for (int c = 0; c < 3; ++c) {
        auto texel = [&](int px, int py) { return image.rgb[((size_t)py * image.width + px) * 3 + c] / 255.0f; };
        const float top = texel(x0, y0) + (texel(x1, y0) - texel(x0, y0)) * tx;
        const float bottom = texel(x0, y1) + (texel(x1, y1) - texel(x0, y1)) * tx;
        result[(size_t)c] = top + (bottom - top) * ty;
    }
    return result;
}

}  // namespace ue::graphics
