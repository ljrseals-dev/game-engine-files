// ue_bench: wall-clock measurements of the engine's hot paths (informational; machine dependent, no thresholds).
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <thread>
#include <vector>
#include "eng/scene.hpp"
#include "graphics/renderer.hpp"
#include "graphics/renderer3d.hpp"
#include "physics/physics_world.hpp"
#include "pipeline/hdr.hpp"
#include "runtime/application.hpp"
#include "scene/scene.hpp"
using namespace ue; using Clock = std::chrono::steady_clock;
template <class F> static double Ms(F f) { auto t0 = Clock::now(); f(); return std::chrono::duration<double, std::milli>(Clock::now() - t0).count(); }

struct RepeatedStats { double medianMs=0,p95Ms=0,minMs=0,maxMs=0; int warmups=0,samples=0; };
template <class F> static RepeatedStats Repeat(F f,int warmups=3,int samples=12) {
    for(int i=0;i<warmups;++i) f();
    std::vector<double> values; values.reserve((size_t)samples);
    for(int i=0;i<samples;++i) {
        const auto t0=Clock::now(); f();
        values.push_back(std::chrono::duration<double,std::milli>(Clock::now()-t0).count());
    }
    std::sort(values.begin(),values.end());
    RepeatedStats s; s.warmups=warmups; s.samples=samples;
    s.minMs=values.front(); s.maxMs=values.back();
    s.medianMs=(samples&1)?values[(size_t)samples/2]:(values[(size_t)samples/2-1]+values[(size_t)samples/2])*0.5;
    const size_t p95=std::min(values.size()-1,(size_t)std::ceil(0.95*(double)values.size())-1);
    s.p95Ms=values[p95]; return s;
}
static std::string CpuModel() {
#if defined(__linux__)
    std::ifstream in("/proc/cpuinfo"); std::string line;
    while(std::getline(in,line)) {
        const size_t p=line.find("model name");
        if(p!=std::string::npos) { const size_t colon=line.find(':',p); if(colon!=std::string::npos) return line.substr(colon+2); }
    }
#endif
    return "unknown";
}
int main(int argc, char** argv) {
    std::printf("benchmark machine: cpu=%s logical_threads=%u pointer_bits=%zu compiler=%s build_type=%s\n",CpuModel().c_str(),std::thread::hardware_concurrency(),sizeof(void*)*8,
#if defined(__clang__)
        __clang_version__
#elif defined(__GNUC__)
        __VERSION__
#elif defined(_MSC_VER)
        "MSVC"
#else
        "unknown"
#endif
#if defined(NDEBUG)
        ,"Release"
#else
        ,"Debug"
#endif
    );
    std::string scenes = argc > 1 ? argv[1] : std::string(UE_SOURCE_DIR) + "/scenes";
    { physics::PhysicsWorld w; for (int i = 0; i < 1000; ++i) { physics::BodyDesc d; d.position = {(float)(i % 40) * 0.6f, (float)(i / 40) * 0.6f + 0.5f}; d.shape = physics::Shape::Circle(0.25f); w.AddBody(d); }
      physics::BodyDesc g; g.mass = 0; g.shape = physics::Shape::Box(30, 0.5f); g.position = {12, -0.5f}; w.AddBody(g);
      double ms = Ms([&] { for (int i = 0; i < 120; ++i) w.Step(1.0f / 60); }); std::printf("physics: 1001 bodies, 120 steps: %.1f ms (%.3f ms/step)\n", ms, ms / 120); }
    { runtime::HeadlessHost h; h.Init(); eng::SceneLoader l; eng::SceneDesc d; auto st = scene::LoadFile(h.GetEngine().GetWorld(), l, scenes + "/multi.scene", d);
      if (!st) { std::fprintf(stderr, "%s\n", st.ToString().c_str()); return 1; }
      double ms = Ms([&] { h.RunSteps(3000); }); std::printf("world: multi.scene, 3000 fixed steps: %.1f ms (%.4f ms/step)\n", ms, ms / 3000);
      eng::Canvas cv(640, 360); ms = Ms([&] { for (int i = 0; i < 100; ++i) h.RenderTo(cv, d.views); }); std::printf("canvas: 640x360 scene render x100: %.1f ms (%.2f ms/frame)\n", ms, ms / 100); }
    { auto rr = graphics::Renderer::Create(640, 360); auto& r = rr.value(); graphics::Camera2D c; c.zoom = 30; r.SetViews({{graphics::Viewport{0, 0, 640, 360}, c}});
      double ms = Ms([&] { for (int f = 0; f < 50; ++f) { r.BeginFrame(); for (int i = 0; i < 500; ++i) r.DrawCircle(0, {(float)(i % 20) - 10, (float)(i / 20) - 12}, 0.4f, graphics::Material::Opaque(0.5f, 0.6f, 0.9f)); r.EndFrame(); } });
      std::printf("software renderer: 500 circles x50 frames at 640x360: %.1f ms (%.2f ms/frame)\n", ms, ms / 50);
      RenderSettingsEx s; s.bloom.threshold = 0.5f; ms = Ms([&] { for (int i = 0; i < 10; ++i) r.Resolve(s); }); std::printf("HDR pipeline (bloom+ACES+grade) 640x360 x10: %.1f ms (%.2f ms/frame)\n", ms, ms / 10); }

    // R3 CPU 3D rasterizer: a fixed tessellated plane, warmed up and sampled repeatedly.
    // Report median/P95 rather than presenting one timing as a stable performance claim.
    {
        using namespace graphics::three_d;
        auto target=graphics::Framebuffer::Create(640,360);
        auto camera=Camera3D::Create({0,0,3},{0,0,0},{0,1,0},core::DegToRad(60.0f),640.0f/360.0f,0.1f,20.0f,{0,0,640,360});
        if(!target||!camera) { std::fprintf(stderr,"3D benchmark setup failed\n"); return 2; }
        Mesh3D grid; const int cols=48,rows=36;
        grid.vertices.reserve((size_t)(cols+1)*(size_t)(rows+1));
        for(int y=0;y<=rows;++y) for(int x=0;x<=cols;++x) {
            const float px=-1.25f+2.5f*(float)x/(float)cols;
            const float py=-0.90f+1.80f*(float)y/(float)rows;
            grid.vertices.push_back({{px,py,0},{0,0,1},{(float)x/(float)cols,(float)y/(float)rows},{1,1,1}});
        }
        grid.indices.reserve((size_t)cols*(size_t)rows*6);
        for(int y=0;y<rows;++y) for(int x=0;x<cols;++x) {
            const uint32_t a=(uint32_t)(y*(cols+1)+x),b=a+1,c=a+(uint32_t)(cols+1),d=c+1;
            grid.indices.insert(grid.indices.end(),{a,b,d,a,d,c});
        }
        Material3D material; material.baseColor={0.35f,0.58f,0.82f}; material.ambientColor={0.12f,0.12f,0.12f};
        material.lightDirection={0.25f,0.5f,1.0f}; material.diffuseStrength=0.88f;
        graphics::three_d::SoftwareRenderer3D renderer(target.value());
        bool ok=true; size_t lastFragments=0; constexpr int framesPerSample=5;
        const RepeatedStats s=Repeat([&] {
            size_t fragments=0;
            for(int frame=0;frame<framesPerSample;++frame) {
                target.value().Clear(0.01f,0.015f,0.025f,1.0f);
                auto result=renderer.DrawMesh(grid,Mat4::Identity(),camera.value(),material);
                if(!result) { ok=false; return; }
                fragments+=result.value().shadedFragments;
            }
            lastFragments=fragments;
        },3,20);
        if(!ok) { std::fprintf(stderr,"3D benchmark render failed\n"); return 3; }
        std::printf("software 3D renderer: %zu triangles x%d frames at 640x360; warmups=%d samples=%d median=%.3f ms/frame p95=%.3f ms/frame min=%.3f max=%.3f; fragments/frame=%zu\n",
            grid.indices.size()/3,framesPerSample,s.warmups,s.samples,s.medianMs/framesPerSample,s.p95Ms/framesPerSample,
            s.minMs/framesPerSample,s.maxMs/framesPerSample,lastFragments/(size_t)framesPerSample);
    }
    return 0;
}
