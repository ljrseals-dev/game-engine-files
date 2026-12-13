#pragma once
// Shared helpers for the demo programs: output directory handling and verified writes.
//   usage: demo_xxx [output_dir]      (default: current directory)
#include <cstdio>
#include <string>
#include "core/result.hpp"
#include "eng/scene.hpp"
#include "graphics/image_io.hpp"
#include "runtime/application.hpp"
#include "scene/scene.hpp"

#ifndef UE_SOURCE_DIR
#define UE_SOURCE_DIR "."
#endif

namespace demo {

inline std::string OutDir(int argc, char** argv) { return argc > 1 ? std::string(argv[1]) : std::string("."); }
inline std::string Out(int argc, char** argv, const char* name) { return OutDir(argc, argv) + "/" + name; }
inline std::string SceneFile(const char* name) { return std::string(UE_SOURCE_DIR) + "/scenes/" + name; }

inline int Fail(const std::string& what) { std::fprintf(stderr, "FAILED: %s\n", what.c_str()); return 1; }

// Re-reads a GIF the demo just wrote and checks that it decodes with the expected frame count.
inline bool VerifyGif(const std::string& path, int frames, int w, int h) {
    auto b = ue::graphics::ReadFile(path); if (!b) { std::fprintf(stderr, "  cannot read back %s\n", path.c_str()); return false; }
    auto g = ue::graphics::DecodeGif(b.value()); if (!g) { std::fprintf(stderr, "  GIF decode failed: %s\n", g.status().ToString().c_str()); return false; }
    if ((int)g.value().frames.size() != frames || g.value().width != w || g.value().height != h) { std::fprintf(stderr, "  GIF has wrong shape\n"); return false; }
    return true;
}
inline bool VerifyPng(const std::string& path, int w, int h) {
    auto b = ue::graphics::ReadFile(path); if (!b) return false;
    auto p = ue::graphics::DecodePng(b.value()); return p && p.value().width == w && p.value().height == h;
}

// Loads a shipped scene into a headless engine, records it to a GIF, verifies the file, prints the state hash.
inline int RunSceneDemo(const char* title, const char* sceneName, const char* gifName, int argc, char** argv) {
    ue::runtime::HeadlessHost host; ue::core::EngineConfig cfg;
    auto st = host.Init(cfg); if (!st) return Fail(st.ToString());
    eng::SceneLoader loader; eng::SceneDesc desc;
    st = ue::scene::LoadFile(host.GetEngine().GetWorld(), loader, SceneFile(sceneName), desc); if (!st) return Fail(st.ToString());
    std::string out = Out(argc, argv, gifName);
    st = host.RecordGif(desc.render.width, desc.render.height, desc.render.frames, desc.render.simStepsPerFrame, desc.render.delayCs, desc.views, out);
    if (!st) return Fail(st.ToString());
    if (!VerifyGif(out, desc.render.frames, desc.render.width, desc.render.height)) return Fail("GIF verification for " + out);
    std::printf("%s: %d frames %dx%d -> %s  (state hash %016llx)\n", title, desc.render.frames, desc.render.width, desc.render.height, out.c_str(),
                (unsigned long long)host.GetEngine().StateHash());
    st = host.Shutdown(); if (!st) return Fail(st.ToString());
    return 0;
}

}  // namespace demo
