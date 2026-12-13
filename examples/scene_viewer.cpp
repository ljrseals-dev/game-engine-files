// Render any scene file to an animated GIF:  ue_scene_viewer scenes/viewport.scene out.gif
#include <algorithm>
#include <cstdio>
#include "eng/eng.hpp"
using namespace eng;

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: %s <scene file> <out.gif>\n", argv[0]); return 2; }
    World world;
    SceneLoader loader;
    SceneDesc desc;
    std::string err;
    if (!loader.LoadFile(world, argv[1], desc, err)) { std::fprintf(stderr, "%s: %s\n", argv[1], err.c_str()); return 1; }
    int minY = desc.render.height;
    for (auto& v : desc.views) minY = std::min(minY, v.y);
    bool ok = RenderGif(world, desc.views, desc.render, argv[2], [&](Canvas& cv, World& w) {
        if (desc.title.empty() || minY < 14) return;
        cv.FillRect(0, 0, cv.Width(), minY, RGB(18, 21, 26));
        cv.Text(10, (minY - 10) / 2, desc.title, 2, col::Text());
        std::string r = "T=" + Fmt("%.2f", w.Time()) + "S";
        cv.Text(cv.Width() - 10 - Canvas::TextWidth(r, 2), (minY - 10) / 2, r, 2, col::Dim());
    });
    std::printf("%s %s from %s (%d frames)\n", ok ? "wrote" : "FAILED to write", argv[2], argv[1], desc.render.frames);
    return ok ? 0 : 1;
}
