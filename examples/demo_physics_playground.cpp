// Demo 4: rigid-body playground rendered by the software Renderer. Runs the simulation twice and requires
// identical state hashes (determinism), then writes a GIF and a PNG of the final frame.
#include "demo_util.hpp"
#include "eng/gif.hpp"
#include "graphics/renderer.hpp"
#include "physics/physics_world.hpp"
using namespace ue; using namespace ue::physics;

struct Sim {
    PhysicsWorld w; std::vector<BodyId> bodies;
    Sim() {
        BodyDesc g; g.mass = 0; g.shape = Shape::Box(8, 0.5f); g.position = {0, -0.5f}; g.restitution = 0.2f; w.AddBody(g);
        BodyDesc l = g; l.shape = Shape::Box(0.5f, 6); l.position = {-8.5f, 5}; w.AddBody(l); l.position = {8.5f, 5}; w.AddBody(l);
        core::Rng rng; rng.Seed(42);
        for (int i = 0; i < 60; ++i) {
            BodyDesc d; d.position = {rng.Range(-6, 6), 2.0f + (float)i * 0.45f}; d.restitution = 0.3f + 0.4f * rng.Range(0, 1); d.friction = 0.5f;
            d.shape = (i % 3 == 0) ? Shape::Box(0.35f, 0.35f) : Shape::Circle(0.25f + 0.15f * rng.Range(0, 1));
            auto id = w.AddBody(d); if (id) bodies.push_back(id.value());
        }
    }
};
static void Draw(graphics::Renderer& r, Sim& s) {
    r.BeginFrame();
    for (size_t i = 0; i < 3; ++i) { auto* b = s.w.Get(BodyId{(std::uint32_t)i, 1}); if (!b) continue; auto bb = b->shape.Bounds(b->position);
        r.DrawRect(0, bb.min, bb.max, graphics::Material::Opaque(0.25f, 0.28f, 0.35f)); }
    for (size_t i = 0; i < s.bodies.size(); ++i) {
        auto* b = s.w.Get(s.bodies[i]); if (!b) continue;
        float t = (float)i / (float)s.bodies.size(); graphics::Material m = graphics::Material::Opaque(0.3f + 0.7f * t, 0.6f, 1.0f - 0.8f * t);
        if (b->shape.type == ShapeType::Circle) r.DrawCircle(0, b->position, b->shape.radius, m);
        else r.DrawRect(0, b->position - b->shape.half, b->position + b->shape.half, m);
    }
    r.EndFrame();
}
int main(int argc, char** argv) {
    const int W = 640, H = 400, kSteps = 360; const float dt = 1.0f / 60;
    Sim a, b; for (int i = 0; i < kSteps; ++i) { a.w.Step(dt); b.w.Step(dt); }
    if (a.w.Hash() != b.w.Hash()) return demo::Fail("physics is not deterministic");
    auto rr = graphics::Renderer::Create(W, H); if (!rr) return demo::Fail(rr.status().ToString());
    graphics::Renderer& r = rr.value();
    graphics::Viewport vp{0, 0, W, H}; graphics::Camera2D cam; cam.position = {0, 4}; cam.zoom = 34;
    if (auto st = r.SetViews({{vp, cam}}); !st) return demo::Fail(st.ToString());
    Sim s; eng::GifEncoder gif; gif.Begin(W, H); int frames = 0;
    for (int i = 0; i < kSteps; ++i) { s.w.Step(dt); if (i % 4 == 3) { Draw(r, s); auto im = r.ResolveRaw(); gif.AddFrame(im.rgb.data(), 4); ++frames; } }
    gif.End(); std::string g = demo::Out(argc, argv, "demo_physics.gif"), p = demo::Out(argc, argv, "demo_physics.png");
    if (!gif.WriteFile(g)) return demo::Fail("write " + g);
    Draw(r, s); if (auto st = r.SavePng(p, r.ResolveRaw()); !st) return demo::Fail(st.ToString());
    if (!demo::VerifyGif(g, frames, W, H) || !demo::VerifyPng(p, W, H)) return demo::Fail("output verification");
    float maxSpeed = 0; for (auto id : s.bodies) maxSpeed = std::max(maxSpeed, s.w.Get(id)->velocity.Length());
    std::printf("physics playground: %zu bodies, %d frames, hash %016llx (identical across two runs), residual max speed %.3f -> %s\n",
                s.bodies.size(), frames, (unsigned long long)s.w.Hash(), maxSpeed, g.c_str());
    return 0;
}
