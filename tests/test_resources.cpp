#include <cstdio>
#include <cstdlib>
#include "resources/resource_manager.hpp"
#include "test_util.hpp"

using namespace ue;
using namespace ue::resources;

static graphics::Image8 Img(int w, int h) { graphics::Image8 im; im.width = w; im.height = h; im.rgb.resize((size_t)w * h * 3); for (size_t i = 0; i < im.rgb.size(); ++i) im.rgb[i] = (std::uint8_t)(i * 7); return im; }

int main() {
    auto mem = std::make_shared<MemorySource>();
    ResourceManager rm(mem);

    // ---- text, caching, refcounts, handle generations
    mem->Put("a.txt", "hello");
    auto h1 = rm.Load(Kind::Text, "a.txt"); CHECK(h1);
    auto h2 = rm.Load(Kind::Text, "a.txt"); CHECK(h2 && h1.value() == h2.value());
    CHECK(mem->reads == 1);                              // duplicate load did not re-read the source
    CHECK(rm.RefCount(h1.value()) == 2); CHECK(rm.Stats().cacheHits == 1 && rm.Stats().live == 1);
    CHECK(rm.Text(h1.value()) && rm.Text(h1.value())->text == "hello");
    CHECK(rm.Mesh(h1.value()) == nullptr);               // wrong-kind accessor
    CHECK(rm.Unload(h1.value())); CHECK(rm.IsValid(h1.value()) && rm.RefCount(h1.value()) == 1);
    CHECK(rm.Unload(h1.value())); CHECK(!rm.IsValid(h1.value())); CHECK(rm.Text(h1.value()) == nullptr); CHECK(rm.Stats().live == 0);
    CHECK(!rm.Unload(h1.value()));                       // double unload is an error
    mem->Put("b.txt", "second");
    auto hb = rm.Load(Kind::Text, "b.txt"); CHECK(hb);   // reuses the slot...
    CHECK(hb.value().index == h1.value().index && hb.value().generation != h1.value().generation);
    CHECK(!rm.IsValid(h1.value()) && rm.Text(h1.value()) == nullptr && rm.Text(hb.value())->text == "second");   // ...stale handle cannot alias it
    CHECK(!rm.IsValid(Handle{}));
    Handle forged = hb.value(); forged.kind = Kind::Mesh; CHECK(!rm.IsValid(forged));
    CHECK(rm.AddRef(hb.value()) && rm.RefCount(hb.value()) == 2); CHECK(!rm.AddRef(h1.value()));
    rm.UnloadAll(); CHECK(rm.Stats().live == 0 && !rm.IsValid(hb.value()));

    // ---- failures are reported, recorded and not cached
    { size_t f0 = rm.Failures().size(); auto m = rm.Load(Kind::Text, "missing.txt");
      CHECK(!m && m.status().error().code == core::ErrorCode::NotFound); CHECK(rm.Failures().size() == f0 + 1 && rm.Failures().back().path == "missing.txt");
      mem->Put("missing.txt", "now here"); auto m2 = rm.Load(Kind::Text, "missing.txt"); CHECK(m2);    // failure was not cached
      CHECK(!rm.Load(Kind::Text, "")); ResourceManager nosrc; CHECK(!nosrc.Load(Kind::Text, "x")); }

    // ---- materials
    mem->Put("m.mat", "color=1,0.5,0.25 intensity=4 blend=additive alpha=0.5\ndepth_write=0");
    { auto m = rm.Load(Kind::Material, "m.mat"); CHECK(m); if (m) { auto* d = rm.Material(m.value()); CHECK(d && d->material.g == 0.5f && d->material.intensity == 4 && d->material.blend == graphics::BlendMode::Additive && !d->material.depthWrite); } }
    for (auto bad : {"color=1,2", "color=1,2,x", "color=1,2,3,4", "alpha=2", "intensity=-1", "blend=weird", "bogus=1", "alpha=1 alpha=0.5", "alpha=nan", "color=-1,0,0", "alpha", "depth_test=maybe"}) {
        mem->Put("bad.mat", bad); CHECK(!rm.Load(Kind::Material, "bad.mat")); }

    // ---- procedural meshes
    { auto c = rm.Load(Kind::Mesh, "proc:circle segments=16 radius=2"); CHECK(c);
      if (c) { auto* m = rm.Mesh(c.value()); CHECK(m && m->vertices.size() == 17 && m->indices.size() == 48);
        bool inRange = true; for (auto i : m->indices) inRange = inRange && i < m->vertices.size(); CHECK(inRange);
        CHECK_NEAR(std::hypot(m->vertices[1].x, m->vertices[1].y), 2, 1e-5); }
      auto c2 = rm.Load(Kind::Mesh, "proc:circle segments=16 radius=2"); CHECK(c2 && c2.value() == c.value());
      auto r = rm.Load(Kind::Mesh, "proc:rect w=4 h=2"); CHECK(r && rm.Mesh(r.value())->vertices.size() == 5 && rm.Mesh(r.value())->indices.size() == 12);
      CHECK_NEAR(rm.Mesh(r.value())->vertices[1].x, 2, 1e-6);
      auto s = rm.Load(Kind::Mesh, "proc:star points=5 outer=1 inner=0.4"); CHECK(s && rm.Mesh(s.value())->vertices.size() == 11);
      auto g = rm.Load(Kind::Mesh, "proc:regular sides=6"); CHECK(g && rm.Mesh(g.value())->indices.size() == 18);
      for (auto bad : {"proc:circle segments=2", "proc:circle segments=2.5", "proc:circle radius=0", "proc:circle radius=-1", "proc:blob", "proc:", "mesh.obj",
                       "proc:rect w=0", "proc:star points=5 outer=1 inner=2", "proc:circle bogus=1", "proc:circle radius=1 radius=2", "proc:circle radius=abc", "proc:circle segments=100000"})
          CHECK(!rm.Load(Kind::Mesh, bad)); }

    // ---- images: PPM and PNG decode, others rejected
    { auto im = Img(5, 3); auto ppm = graphics::EncodePpm(im), png = graphics::EncodePng(im); CHECK(ppm && png);
      mem->Put("i.ppm", ppm.value()); mem->Put("i.png", png.value());
      for (const char* p : {"i.ppm", "i.png"}) { auto h = rm.Load(Kind::Image, p); CHECK(h); if (h) { auto* d = rm.Image(h.value()); CHECK(d && d->image.width == 5 && d->image.height == 3 && d->image.rgb == im.rgb); } }
      mem->Put("i.bmp", "BM garbage"); auto bmp = rm.Load(Kind::Image, "i.bmp"); CHECK(!bmp && bmp.status().error().code == core::ErrorCode::Unsupported);
      auto trunc = png.value(); trunc.resize(trunc.size() / 2); mem->Put("t.png", trunc); CHECK(!rm.Load(Kind::Image, "t.png"));
      auto bad = ppm.value(); bad.resize(bad.size() - 5); mem->Put("t.ppm", bad); CHECK(!rm.Load(Kind::Image, "t.ppm"));
      mem->Put("e.png", std::vector<std::uint8_t>{}); CHECK(!rm.Load(Kind::Image, "e.png")); }

    // ---- animation data
    mem->Put("w.anim", "# wave\nclip name=Wave duration=2 loop=1\nfloat x 0:0 1:5:smooth 2:0\nvec3 p 0:0,0,0 2:1,2,3\nevent 1.0 hit\n");
    { auto h = rm.Load(Kind::Animation, "w.anim"); CHECK(h); if (h) { auto c = rm.Animation(h.value())->clip; CHECK(c && c->name == "Wave" && c->Duration() == 2 && c->loop);
        CHECK_NEAR(c->Sample(1.0f).floats.at("x"), 5, 1e-4); CHECK_NEAR(c->Sample(1.0f).vec3s.at("p").z, 1.5f, 1e-4); CHECK(c->Events().size() == 1); } }
    for (auto bad : {"float x 0:0\n", "clip\nclip\n", "clip duration=0\n", "clip loop=2\n", "clip\nfloat x 1:0 1:1\n", "clip\nfloat x 0:abc\n", "clip\nfloat x 0:0:wobble\n",
                     "clip\nvec3 p 0:1,2\n", "clip\nevent -1 a\n", "clip\nbogus\n", "", "clip bogus=1\n", "clip\nfloat x\n"}) {
        mem->Put("bad.anim", bad); auto h = rm.Load(Kind::Animation, "bad.anim"); CHECK(!h); }
    { mem->Put("bad.anim", "clip\nfloat x 0:0\nfloat y 1:q\n"); auto h = rm.Load(Kind::Animation, "bad.anim"); CHECK(!h && h.status().error().line == 3); }

    // ---- scenes validated at load time
    mem->Put("ok.scene", "view 0 w=10 h=10\nactor A\n component Ball\nactor B\n");
    { auto h = rm.Load(Kind::Scene, "ok.scene"); CHECK(h); if (h) { auto* s = rm.Scene(h.value()); CHECK(s && s->actorCount == 2 && s->viewCount == 1); } }
    mem->Put("bad.scene", "actor A\n component Nope\n"); { auto h = rm.Load(Kind::Scene, "bad.scene"); CHECK(!h && h.status().error().line == 2); }

    // ---- in-memory Add
    { ImageData id{Img(2, 2)}; auto h = rm.Add(Kind::Image, "gen:checker", id); CHECK(h && rm.Image(h.value())->image.width == 2);
      CHECK(!rm.Add(Kind::Image, "gen:checker", id)); CHECK(!rm.Add(Kind::Text, "gen:checker2", id)); CHECK(!rm.Add(Kind::Image, "", id));
      auto again = rm.Load(Kind::Image, "gen:checker"); CHECK(again && again.value() == h.value() && rm.RefCount(h.value()) == 2); }

    // ---- file source: real files, traversal rejected
    { std::string dir = "res_test_tmp"; if (std::system(("mkdir -p " + dir + "/sub").c_str()) != 0) CHECK(false);
      { std::ofstream f(dir + "/sub/x.txt", std::ios::binary); f << "disk"; }
      ResourceManager fr(std::make_shared<FileSource>(dir));
      auto h = fr.Load(Kind::Text, "sub/x.txt"); CHECK(h && fr.Text(h.value())->text == "disk");
      for (auto bad : {"../x.txt", "/etc/passwd", "sub/../../x", "..", "a\\b", "C:/x", "nonexistent.txt"}) CHECK(!fr.Load(Kind::Text, bad));
      CHECK(FileSource::SafeRelative("a/b.txt") && !FileSource::SafeRelative("a/../b"));
      ResourceManager small(std::make_shared<FileSource>(dir, 2)); CHECK(!small.Load(Kind::Text, "sub/x.txt"));   // size cap
      if (std::system(("rm -rf " + dir).c_str()) != 0) CHECK(false); }

    // ---- shipped scene resources load from the repo
    { ResourceManager rr(std::make_shared<FileSource>(std::string(UE_SOURCE_DIR)));
      CHECK(rr.Load(Kind::Scene, "scenes/viewport.scene")); CHECK(rr.Load(Kind::Scene, "scenes/character.scene")); }

    // ---- churn: many load/unload cycles never leak or alias
    { ResourceManager c(mem); std::vector<Handle> keep;
      for (int i = 0; i < 500; ++i) { mem->Put("f" + std::to_string(i % 20), std::to_string(i)); auto h = c.Load(Kind::Text, "f" + std::to_string(i % 20)); CHECK(h);
        if (i % 3 == 0) keep.push_back(h.value()); else c.Unload(h.value()); }
      size_t live = c.Stats().live; CHECK(live <= 20);
      for (auto h : keep) c.Unload(h);
      c.UnloadAll(); CHECK(c.UnloadAll() == 0);   // idempotent
      CHECK(c.Stats().live == 0); }

    return tu::Finish("test_resources");
}
