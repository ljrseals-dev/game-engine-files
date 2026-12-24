#pragma once
// Linear-light float RGBA colour buffer plus depth buffer. Depth is in [0,1], 0 = near, 1 = far (cleared value).
#include <cstdint>
#include <vector>
#include "core/result.hpp"
#include "graphics/materials.hpp"
#include "graphics/viewport.hpp"
#include "pipeline/hdr.hpp"

namespace ue::graphics {

namespace three_d { class SoftwareRenderer3D; }

class Framebuffer {
public:
    Framebuffer() = default;
    static core::Result<Framebuffer> Create(int w, int h) {
        if (w < 1 || h < 1 || w > 16384 || h > 16384 || (std::uint64_t)w * (std::uint64_t)h > (1ull << 26))
            return core::Result<Framebuffer>(core::ErrorCode::OutOfRange, "framebuffer size must be 1..16384 per side and <= 64M pixels");
        Framebuffer f; f.w_ = w; f.h_ = h;
        f.color_.assign((size_t)w * (size_t)h * 4, 0.0f);
        f.depth_.assign((size_t)w * (size_t)h, 1.0f);
        return f;
    }
    int Width() const { return w_; }
    int Height() const { return h_; }
    bool Valid() const { return w_ > 0; }
    IRect Bounds() const { return IRect{0, 0, w_, h_}; }
    const std::vector<float>& Color() const { return color_; }
    std::vector<float>& Color() { return color_; }
    const std::vector<float>& Depth() const { return depth_; }

    void Clear(float r, float g, float b, float a = 1.0f) {
        for (size_t i = 0; i < color_.size(); i += 4) { color_[i] = r; color_[i + 1] = g; color_[i + 2] = b; color_[i + 3] = a; }
        std::fill(depth_.begin(), depth_.end(), 1.0f);
    }
    // Bounds-checked read; false (and `out` untouched) when outside the buffer.
    bool GetPixel(int x, int y, float out[4]) const {
        if (x < 0 || y < 0 || x >= w_ || y >= h_) return false;
        const float* p = &color_[((size_t)y * w_ + x) * 4];
        for (int i = 0; i < 4; ++i) out[i] = p[i];
        return true;
    }
    bool GetDepth(int x, int y, float& out) const {
        if (x < 0 || y < 0 || x >= w_ || y >= h_) return false;
        out = depth_[(size_t)y * w_ + x];
        return true;
    }
    bool SetPixel(int x, int y, float r, float g, float b, float a = 1.0f) {
        if (x < 0 || y < 0 || x >= w_ || y >= h_) return false;
        float* p = &color_[((size_t)y * w_ + x) * 4];
        p[0] = r; p[1] = g; p[2] = b; p[3] = a;
        return true;
    }
    // Depth-tested, blended write of one fragment. Returns true if the fragment was written.
    // Callers guarantee 0 <= x < w and 0 <= y < h (the rasteriser clips first); this is re-checked cheaply anyway.
    bool WriteFragment(int x, int y, float z, const Material& m) {
        if (x < 0 || y < 0 || x >= w_ || y >= h_) return false;
        if (!m.Valid() || !std::isfinite(z) || z < 0.0f || z > 1.0f) return false;
        return WriteFragmentUnchecked(x, y, z, m);
    }

    // Copies the colour buffer into an HdrImage (for the post-process pipeline).
    pipeline::HdrImage ToHdrImage() const {
        pipeline::HdrImage im; im.width = w_; im.height = h_; im.rgba = color_;
        return im;
    }

private:
    friend class three_d::SoftwareRenderer3D;
    // Internal hot path: renderer validates material and bounds once before calling this method.
    bool WriteFragmentUnchecked(int x, int y, float z, const Material& m) {
        const size_t i = (size_t)y * (size_t)w_ + (size_t)x;
        if (m.depthTest && !(z <= depth_[i])) return false;
        float* p = &color_[i * 4];
        const float sr = m.r * m.intensity, sg = m.g * m.intensity, sb = m.b * m.intensity;
        switch (m.blend) {
            case BlendMode::Opaque: p[0] = sr; p[1] = sg; p[2] = sb; p[3] = 1.0f; break;
            case BlendMode::Alpha: p[0] = p[0] + (sr - p[0]) * m.alpha; p[1] = p[1] + (sg - p[1]) * m.alpha; p[2] = p[2] + (sb - p[2]) * m.alpha; p[3] = p[3] + (1.0f - p[3]) * m.alpha; break;
            case BlendMode::Additive: p[0] += sr * m.alpha; p[1] += sg * m.alpha; p[2] += sb * m.alpha; break;
        }
        if (m.depthWrite && m.depthTest) depth_[i] = z;
        return true;
    }
    int w_ = 0, h_ = 0;
    std::vector<float> color_, depth_;
};

}  // namespace ue::graphics
