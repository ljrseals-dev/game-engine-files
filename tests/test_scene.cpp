#include <cstdio>
#include "scene/scene.hpp"
#include "test_util.hpp"

using namespace ue;

static const char* kGood = R"(
world fixed_dt=0.02 max_substeps=4
render width=320 height=200 frames=10 steps=2 delay=4 title="ROUND # TRIP"
view 0 x=0 y=0 w=320 h=200 cx=0 cy=2 ppu=30 grid=0
actor Root pos=1,2,3 viewport=0
  component Lissajous center=0,2,0 ax=2 ay=1 fx=0.5 fy=0.25 phase=0.1
actor "Child One" pos=0.1,0.2,0.3 viewport=0 parent=Root
  component Ball restitution=0.7 vel=1,2,0
  component Hud title="T" line="A # B" line="C \"q\""
actor Tailed pos=0,1,0
  component Tail segments=5 seg_len=0.3
actor Flk pos=0,0,0
  component Flock count=20 seed=7 bounds=5,4,0
actor Hero pos=0,0.4,0
  component Character move_speed=5
actor W pos=0,0,0
  component Walker speed=1
)";

struct Loaded { eng::World w; eng::SceneDesc d; core::Status s; };

static bool BadLoad(const std::string& text, const char* needle, int line = -1) {
    eng::SceneLoader L; eng::World w; eng::SceneDesc d; w.fixedDt = 0.05f; w.maxSubSteps = 3;
    auto st = scene::Load(w, L, text, d);
    bool ok = !st && st.error().message.find(needle) != std::string::npos && (line < 0 || st.error().line == line);
    if (!ok) std::printf("  expected '%s' got '%s'\n", needle, st.ToString().c_str());
    // transactional: nothing leaked
    ok = ok && w.Actors().empty() && w.fixedDt == 0.05f && w.maxSubSteps == 3 && d.views.empty();
    return ok;
}

int main() {
    eng::SceneLoader loader;
    // ---- good load
    eng::World w; eng::SceneDesc d;
    auto st = scene::Load(w, loader, kGood, d);
    CHECK(st.ok()); if (!st) std::printf("%s\n", st.ToString().c_str());
    CHECK(w.Actors().size() == 6); CHECK_NEAR(w.fixedDt, 0.02, 1e-7); CHECK(w.maxSubSteps == 4);
    CHECK(d.render.width == 320 && d.title == "ROUND # TRIP" && d.views.size() == 1 && !d.views[0].grid);
    auto* child = w.Find("Child One"); CHECK(child != nullptr);
    auto* root = w.Find("Root");
    CHECK(child && root && child->Parent() == root->Id());
    CHECK(child && child->GetComponents<eng::HudComponent>().size() == 1);
    if (child) { auto huds = child->GetComponents<eng::HudComponent>(); CHECK(huds[0]->staticLines.size() == 2 && huds[0]->staticLines[0] == "A # B" && huds[0]->staticLines[1] == "C \"q\""); }

    // ---- round trip: serialize -> load -> serialize identical, and simulation hash identical
    auto t1 = scene::Serialize(w, d); CHECK(t1);
    eng::World w2; eng::SceneDesc d2; auto st2 = scene::Load(w2, loader, t1.value(), d2); CHECK(st2.ok());
    if (!st2) std::printf("%s\n--\n%s\n", st2.ToString().c_str(), t1.value().c_str());
    auto t2 = scene::Serialize(w2, d2); CHECK(t2 && t1.value() == t2.value());
    for (int i = 0; i < 120; ++i) { w.Tick(1.0f / 60); w2.Tick(1.0f / 60); }
    auto hashWorld = [](eng::World& x) { core::Hasher h; for (auto* a : x.Actors()) { for (auto& c : a->Components()) h.Value(c->StateHash()); } return h.Digest(); };
    CHECK(hashWorld(w) == hashWorld(w2));
    // file save/load
    { std::string path = "test_scene_tmp.scene"; CHECK(scene::SaveFile(w2, d2, path).ok());
      eng::World w3; eng::SceneDesc d3; CHECK(scene::LoadFile(w3, loader, path, d3).ok()); CHECK(w3.Actors().size() == 6);
      std::remove(path.c_str()); CHECK(!scene::LoadFile(w3, loader, "/nonexistent/x.scene", d3));
      CHECK(!scene::SaveFile(w2, d2, "/nonexistent_dir/x.scene").ok()); }

    // ---- rejected inputs (each must also be transactional)
    CHECK(BadLoad("actor A\nactor B\nactor A\n", "duplicate actor name", 3));
    CHECK(BadLoad("world fixed_dt=0.02\nworld fixed_dt=0.03\n", "duplicate 'world'", 2));
    CHECK(BadLoad("render width=100\nrender width=100\n", "duplicate 'render'", 2));
    CHECK(BadLoad("actor A pos=1,2,3 pos=4,5,6\n", "duplicate key 'pos'", 1));
    CHECK(BadLoad("actor A\n component Ball restitution=0.5 restitution=0.6\n", "duplicate key 'restitution'", 2));
    CHECK(BadLoad("actor A\n component Nope\n", "unknown component type", 2));
    CHECK(BadLoad("actor A\n component Ball bogus=1\n", "unknown key 'bogus'", 2));
    CHECK(BadLoad("actor A bogus=1\n", "unknown key", 1));
    CHECK(BadLoad("component Ball\n", "must follow an actor", 1));
    CHECK(BadLoad("frobnicate x=1\n", "unknown statement", 1));
    CHECK(BadLoad("world fixed_dt=abc\n", "bad value", 1));
    CHECK(BadLoad("world fixed_dt=nan\n", "bad value", 1));
    CHECK(BadLoad("world fixed_dt=0\n", "fixed_dt", 1));
    CHECK(BadLoad("world max_substeps=0\n", "max_substeps", 1));
    CHECK(BadLoad("render width=5\n", "width/height", 1));
    CHECK(BadLoad("render frames=0\n", "frames", 1));
    CHECK(BadLoad("actor A\n component Ball radius=-1\n", "radius", 2));
    CHECK(BadLoad("actor A\n component Flock seed=-1\n", "seed", 2));
    CHECK(BadLoad("actor A\n component Flock count=99999\n", "count", 2));
    CHECK(BadLoad("actor A pos=1,2\n", "x,y,z", 1));
    CHECK(BadLoad("actor A viewport=99\n", "viewport", 1));
    CHECK(BadLoad("actor A parent=Ghost\n", "parent", 1));
    CHECK(BadLoad("actor A\nactor B parent=A\nactor C parent=C\n", "parent", 3));
    CHECK(BadLoad("view 0 w=10 h=10\nview 0 w=10 h=10\n", "defined twice", 2));
    CHECK(BadLoad("view 1 w=10 h=10\n", "never defined"));
    CHECK(BadLoad("actor A viewport=0\n", "undefined view"));
    CHECK(BadLoad("actor A title=\"unterminated\n", "unterminated", 1));
    CHECK(BadLoad("actor\n", "usage", 1));
    CHECK(BadLoad("actor A =5\n", "missing key", 1));
    // a failure late in a big file must not leave the early actors behind
    CHECK(BadLoad("actor A\nactor B\nactor C\n component Ball\n component Tail\n component Nope\n", "unknown component", 6));

    // ---- failed load into a populated world keeps the existing contents
    { eng::World pw; eng::SceneDesc pd; CHECK(scene::Load(pw, loader, "view 0 w=10 h=10\nactor Keep\n component Ball\n", pd).ok());
      size_t before = pw.Actors().size(); eng::SceneDesc bd; auto bad = scene::Load(pw, loader, "view 0 w=10 h=10\nactor X\nactor X\n", bd);
      CHECK(!bad); CHECK(pw.Actors().size() == before); CHECK(pw.Find("X") == nullptr); CHECK(pw.Find("Keep") != nullptr); }

    // ---- serializer refuses unrepresentable state instead of dropping it
    { struct Odd : eng::Component {}; eng::World ow; ow.Spawn("A").AddComponent<Odd>(); eng::SceneDesc od; CHECK(!scene::Serialize(ow, od)); }
    { eng::World dw; dw.Spawn("Same"); dw.Spawn("Same"); eng::SceneDesc dd; dw.Tick(0.0f); CHECK(!scene::Serialize(dw, dd)); }

    // ---- shipped scenes load and round-trip
    for (const char* f : {"viewport", "character"}) {
        eng::World sw; eng::SceneDesc sd; std::string path = std::string(UE_SOURCE_DIR) + "/scenes/" + f + ".scene";
        auto s = scene::LoadFile(sw, loader, path, sd); CHECK(s.ok()); if (!s) std::printf("%s: %s\n", f, s.ToString().c_str());
        auto t = scene::Serialize(sw, sd); CHECK(t);
        if (t) { eng::World rw; eng::SceneDesc rd; CHECK(scene::Load(rw, loader, t.value(), rd).ok()); auto t2b = scene::Serialize(rw, rd); CHECK(t2b && t2b.value() == t.value()); }
    }
    // ---- every built-in component can be drawn before the first Step (regression: Tail dereferenced an empty chain)
    { eng::World dw; eng::SceneDesc dd; CHECK(scene::Load(dw, loader, kGood, dd).ok());
      eng::Canvas cv(320, 200); dw.Draw(cv, dd.views); CHECK(true);
      dw.Tick(1.0f / 60); dw.Draw(cv, dd.views); CHECK(true); }
    return tu::Finish("test_scene");
}
