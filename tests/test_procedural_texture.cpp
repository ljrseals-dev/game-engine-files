#include <cmath>
#include "test_util.hpp"
#include "graphics/procedural_texture.hpp"
#include "graphics/primitives.hpp"
using namespace ue::graphics;

int main() {
    auto invalid = GenerateStoneTexture(0, 8);
    CHECK(!invalid.ok());
    auto tooLarge = GenerateStoneTexture(4097, 1);
    CHECK(!tooLarge.ok());

    auto a = GenerateStoneTexture(64, 48, 1234);
    auto b = GenerateStoneTexture(64, 48, 1234);
    auto c = GenerateStoneTexture(64, 48, 1235);
    CHECK(a.ok() && b.ok() && c.ok());
    CHECK(a.value().Valid() && a.value().width == 64 && a.value().height == 48);
    CHECK(a.value().rgb == b.value().rgb);
    CHECK(a.value().rgb != c.value().rgb);

    const auto repeated0 = SampleTexture(a.value(), 0.0f, 0.37f, TextureAddressMode::Repeat);
    const auto repeated1 = SampleTexture(a.value(), 1.0f, 0.37f, TextureAddressMode::Repeat);
    const auto repeatedNeg = SampleTexture(a.value(), -1.0f, 0.37f, TextureAddressMode::Repeat);
    for (int channel = 0; channel < 3; ++channel) {
        CHECK(std::fabs(repeated0[(size_t)channel] - repeated1[(size_t)channel]) < 1e-6f);
        CHECK(std::fabs(repeated0[(size_t)channel] - repeatedNeg[(size_t)channel]) < 1e-6f);
        CHECK(repeated0[(size_t)channel] >= 0.0f && repeated0[(size_t)channel] <= 1.0f);
    }

    const auto clampedLeft = SampleTexture(a.value(), -100.0f, 0.5f, TextureAddressMode::Clamp);
    const auto edgeLeft = SampleTexture(a.value(), 0.0f, 0.5f, TextureAddressMode::Clamp);
    const auto clampedRight = SampleTexture(a.value(), 100.0f, 0.5f, TextureAddressMode::Clamp);
    const auto edgeRight = SampleTexture(a.value(), 1.0f, 0.5f, TextureAddressMode::Clamp);
    for (int channel = 0; channel < 3; ++channel) {
        CHECK(std::fabs(clampedLeft[(size_t)channel] - edgeLeft[(size_t)channel]) < 1e-6f);
        CHECK(std::fabs(clampedRight[(size_t)channel] - edgeRight[(size_t)channel]) < 1e-6f);
    }


    // Textured raster rectangle uses bilinear sampling and the same clipped pixel-centre coverage as FillRect.
    {
        Image8 tex; tex.width = 2; tex.height = 1;
        tex.rgb = {255, 0, 0, 0, 255, 0};
        auto fb = Framebuffer::Create(4, 2).value();
        fb.Clear(0, 0, 0);
        auto target = raster::Target::Make(fb, fb.Bounds());
        raster::FillTexturedRect(target, 0, 0, 4, 2, 0.5f, tex, 0, 0.5f, 1, 0.5f,
                                 Material::Opaque(1, 1, 1), TextureAddressMode::Clamp);
        float left[4] = {}, right[4] = {};
        CHECK(fb.GetPixel(0, 0, left) && fb.GetPixel(3, 0, right));
        CHECK(left[0] > left[1] && right[1] > right[0]);
        CHECK(!fb.WriteFragment(-1, 0, 0.5f, Material::Opaque(1, 1, 1)));
        fb.Clear(0, 0, 0);
        raster::FillTexturedRect(target, 0, 0, 4, 2, 0.5f, tex, 0, 0, 1, 1,
                                 Material::Opaque(1, 1, 1));
        CHECK(fb.GetPixel(1, 0, left) && left[0] > 0.0f && left[1] > 0.0f);
    }

    Image8 empty;
    const auto black = SampleTexture(empty, 0.5f, 0.5f);
    CHECK(black[0] == 0.0f && black[1] == 0.0f && black[2] == 0.0f);
    const auto nonFinite = SampleTexture(a.value(), NAN, 0.5f);
    CHECK(nonFinite[0] == 0.0f && nonFinite[1] == 0.0f && nonFinite[2] == 0.0f);
    return 0;
}
