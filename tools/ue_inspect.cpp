// ue_inspect: verify artifacts the engine produces.
//   ue_inspect gif   <file> [frames]   decode with the independent LZW decoder; optionally require a frame count
//   ue_inspect png   <file> [w h]      decode (stored-deflate PNG subset); optionally require dimensions
//   ue_inspect ppm   <file> [w h]
//   ue_inspect scene <file>            strict-parse a scene, re-serialize, re-parse, require identical text
// Exit code 0 only if the check passed.
#include <cstdio>
#include <cstdlib>
#include <string>
#include "graphics/image_io.hpp"
#include "scene/scene.hpp"
using namespace ue;

static int Bad(const std::string& m) { std::fprintf(stderr, "FAIL: %s\n", m.c_str()); return 1; }
static bool Dims(int argc, char** argv, int w, int h) { return argc < 6 || (w == std::atoi(argv[4]) && h == std::atoi(argv[5])); }

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: ue_inspect gif|png|ppm|scene <file> [args]\n"); return 2; }
    std::string kind = argv[1], path = argv[2];
    if (kind == "scene") {
        eng::SceneLoader loader; eng::World w; eng::SceneDesc d;
        auto st = scene::LoadFile(w, loader, path, d); if (!st) return Bad(st.ToString());
        auto t = scene::Serialize(w, d); if (!t) return Bad(t.status().ToString());
        eng::World w2; eng::SceneDesc d2; st = scene::Load(w2, loader, t.value(), d2); if (!st) return Bad("re-load: " + st.ToString());
        auto t2 = scene::Serialize(w2, d2); if (!t2 || t2.value() != t.value()) return Bad("round trip changed the scene");
        std::printf("OK scene %s: %zu actors, %zu views, round trip stable\n", path.c_str(), w.Actors().size(), d.views.size()); return 0;
    }
    auto b = graphics::ReadFile(path); if (!b) return Bad(b.status().ToString());
    if (kind == "gif") {
        auto g = graphics::DecodeGif(b.value()); if (!g) return Bad(g.status().ToString());
        if (argc > 3 && (int)g.value().frames.size() != std::atoi(argv[3])) return Bad("frame count " + std::to_string(g.value().frames.size()));
        std::printf("OK gif %s: %dx%d, %zu frames\n", path.c_str(), g.value().width, g.value().height, g.value().frames.size()); return 0;
    }
    if (kind == "png" || kind == "ppm") {
        auto im = kind == "png" ? graphics::DecodePng(b.value()) : graphics::DecodePpm(b.value()); if (!im) return Bad(im.status().ToString());
        if (!Dims(argc, argv, im.value().width, im.value().height)) return Bad("unexpected dimensions");
        std::printf("OK %s %s: %dx%d\n", kind.c_str(), path.c_str(), im.value().width, im.value().height); return 0;
    }
    return Bad("unknown kind '" + kind + "'");
}
