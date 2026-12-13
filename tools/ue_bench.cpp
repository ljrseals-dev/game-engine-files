// ue_bench: wall-clock measurements of the engine's hot paths (informational; machine dependent, no thresholds).
#include <chrono>
#include <cstdio>
#include "eng/scene.hpp"
#include "graphics/renderer.hpp"
#include "physics/physics_world.hpp"
#include "pipeline/hdr.hpp"
#include "runtime/application.hpp"
#include "scene/scene.hpp"
using namespace ue; using Clock = std::chrono::steady_clock;
template <class F> static double Ms(F f) { auto t0 = Clock::now(); f(); return std::chrono::duration<double, std::milli>(Clock::now() - t0).count(); }
int main(int argc, char** argv) {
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
    return 0;
}
