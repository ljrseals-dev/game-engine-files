#pragma once
// Offline "engine loop": step the world, render every frame, encode an animated GIF.
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
#include "eng/core.hpp"
#include "eng/gif.hpp"

namespace eng {

struct RenderSettings {
    int width = 800, height = 480;
    int frames = 90;
    int simStepsPerFrame = 2;  // 2 fixed steps at 60 Hz per frame => 30 fps playback in real time
    int delayCs = 3;           // GIF frame delay in 1/100 s
};

using OverlayFn = std::function<void(Canvas&, World&)>;

inline bool RenderGif(World& world, const std::vector<View>& views, const RenderSettings& s, const std::string& path,
                      const OverlayFn& overlay = {}) {
    Canvas cv(s.width, s.height);
    GifEncoder gif;
    gif.Begin(s.width, s.height);
    for (int f = 0; f < s.frames; ++f) {
        for (int i = 0; i < s.simStepsPerFrame; ++i) world.Step();
        cv.ResetClip();
        cv.Clear(col::Bg());
        world.Draw(cv, views);
        if (overlay) overlay(cv, world);
        gif.AddFrame(cv.Data(), s.delayCs);
    }
    gif.End();
    return gif.WriteFile(path);
}

inline bool WritePPM(const Canvas& cv, const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    std::fprintf(f, "P6\n%d %d\n255\n", cv.Width(), cv.Height());
    std::fwrite(cv.Data(), 1, (size_t)cv.Width() * (size_t)cv.Height() * 3, f);
    std::fclose(f);
    return true;
}

}  // namespace eng
