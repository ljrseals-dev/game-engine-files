#include <cstdio>
#include "editor/editor.hpp"
#include "test_util.hpp"

using namespace ue;

static const char* kScene = R"(
render width=960 height=540 frames=10
view 0 x=0 y=0 w=700 h=540 cx=0 cy=3 ppu=40 grid=1
actor Ball pos=0,5,0 viewport=0
  component Ball restitution=0.8
actor Other pos=2,1,0 viewport=0 parent=Ball
  component Hud title="HI"
actor Third pos=-3,2,0 viewport=0
)";

int main() {
    editor::Editor ed;
    CHECK(ed.GetMode() == editor::Mode::Edit && ed.Hierarchy().empty() && !ed.Inspect().hasSelection);
    CHECK(ed.LoadText(kScene).ok());
    auto rows = ed.Hierarchy(); CHECK(rows.size() == 3 && rows[0].name == "Ball" && rows[1].name == "Other" && rows[1].depth == 1 && rows[2].depth == 0);
    CHECK(ed.SelectByName("Ball") && ed.Selected() && !ed.SelectByName("Nope")); CHECK(ed.Hierarchy()[0].selected);

    // inspector
    auto ins = ed.Inspect(); CHECK(ins.hasSelection && ins.name == "Ball" && ins.position.y == 5);
    bool foundRest = false; for (auto& p : ins.properties) if (p.key == "restitution") { foundRest = true; CHECK(std::fabs(std::atof(p.value.c_str()) - 0.8) < 1e-6); } CHECK(foundRest);
    // validate-then-commit
    CHECK(!ed.SetProperty(0, "restitution", "9"));                 // out of range -> rejected
    CHECK(!ed.SetProperty(0, "restitution", "abc"));
    CHECK(!ed.SetProperty(0, "nonexistent", "1"));
    CHECK(!ed.SetProperty(5, "restitution", "1"));
    CHECK(!ed.Dirty()); for (auto& p : ed.Inspect().properties) if (p.key == "restitution") CHECK(std::fabs(std::atof(p.value.c_str()) - 0.8) < 1e-6);
    CHECK(ed.SetProperty(0, "restitution", "0.5").ok()); CHECK(ed.Dirty());
    for (auto& p : ed.Inspect().properties) if (p.key == "restitution") CHECK(std::fabs(std::atof(p.value.c_str()) - 0.5) < 1e-6);
    CHECK(ed.Selected() && ed.Selected()->name == "Ball");           // selection survives the rebuild
    CHECK(ed.Hierarchy().size() == 3 && ed.Hierarchy()[1].depth == 1);   // parenting survives
    CHECK(ed.Undo()); for (auto& p : ed.Inspect().properties) if (p.key == "restitution") CHECK(std::fabs(std::atof(p.value.c_str()) - 0.8) < 1e-6);
    CHECK(ed.Redo()); for (auto& p : ed.Inspect().properties) if (p.key == "restitution") CHECK(std::fabs(std::atof(p.value.c_str()) - 0.5) < 1e-6);
    // HUD title with spaces / quotes edits safely
    CHECK(ed.SelectByName("Other")); CHECK(ed.SetProperty(0, "title", "A \"B\" # C").ok());
    { bool ok = false; for (auto& p : ed.Inspect().properties) if (p.key == "title") ok = p.value == "A \"B\" # C"; CHECK(ok); }

    // transform / rename / add / delete / undo
    CHECK(ed.SelectByName("Third")); CHECK(ed.SetPosition({9, 8, 7}).ok()); CHECK(ed.Inspect().position.x == 9);
    CHECK(!ed.SetPosition({NAN, 0, 0})); CHECK(ed.Inspect().position.x == 9);
    CHECK(!ed.Rename("Ball")); CHECK(!ed.Rename("")); CHECK(ed.Rename("Renamed").ok() && ed.Selected()->name == "Renamed");
    CHECK(ed.Undo()); CHECK(ed.Selected() && ed.Selected()->name == "Third"); CHECK(ed.SetPosition({-3, 2, 0}).ok());
    CHECK(ed.AddActor("New", {1, 1, 0}).ok() && ed.Selected()->name == "New"); CHECK(!ed.AddActor("New", {}));
    CHECK(ed.DeleteSelected().ok() && ed.Selected() == nullptr && ed.World().Find("New") == nullptr);
    CHECK(!ed.DeleteSelected());
    CHECK(ed.SelectByName("Ball")); CHECK(ed.DeleteSelected().ok()); CHECK(ed.World().Find("Other") == nullptr);   // cascade
    CHECK(ed.Undo()); CHECK(ed.World().Find("Other") != nullptr && ed.World().Find("Ball") != nullptr);

    // play / pause / stop restores the edit state exactly
    CHECK(ed.SelectByName("Ball")); auto before = ed.Text(); CHECK(before);
    CHECK(ed.Play().ok() && ed.GetMode() == editor::Mode::Play);
    for (int i = 0; i < 120; ++i) ed.Update(1.0f / 60);
    CHECK(ed.PlayTime() > 1.9f); float yPlaying = ed.World().Find("Ball")->transform.position.y; CHECK(yPlaying != 5.0f);
    CHECK(!ed.SetPosition({0, 0, 0})); CHECK(!ed.Save("x.scene")); CHECK(!ed.AddActor("X", {})); CHECK(!ed.SetProperty(0, "restitution", "0.1")); CHECK(!ed.Undo());
    ed.Pause(); CHECK(ed.GetMode() == editor::Mode::Paused); float t = ed.PlayTime(); ed.Update(1.0f); CHECK(ed.PlayTime() == t);
    CHECK(ed.Play().ok() && ed.GetMode() == editor::Mode::Play);
    CHECK(ed.Stop().ok() && ed.GetMode() == editor::Mode::Edit);
    auto after = ed.Text(); CHECK(after && before.value() == after.value()); CHECK(ed.Selected() && ed.Selected()->name == "Ball");
    ed.Update(1.0f); CHECK(ed.World().Find("Ball")->transform.position.y == 5.0f);   // no simulation in Edit mode

    // picking + injected input
    { auto id = ed.Pick(350, 190); CHECK(id == ed.World().Find("Ball")->Id());   // Ball at (0,5): sx=350, sy=270-(5-3)*40=190
      CHECK(ed.Pick(10, 10) == eng::kInvalidActor); CHECK(ed.Pick(800, 100) == eng::kInvalidActor);
      input::InputSystem in; in.Inject(input::InputEvent::MouseMove(350 - 120, 270 - (2 - 3) * 40.0f - 0)); in.Inject(input::InputEvent::MouseDown(input::MouseButton::Left)); in.BeginStep();
      // Third at (-3,2): sx = 350-120 = 230, sy = 270+40 = 310
      ed.ProcessInput(in); CHECK(ed.Selected() && ed.Selected()->name == "Third");
      input::InputSystem miss; miss.Inject(input::InputEvent::MouseMove(5, 5)); miss.Inject(input::InputEvent::MouseDown(input::MouseButton::Left)); miss.BeginStep(); ed.ProcessInput(miss); CHECK(ed.Selected() == nullptr);
      input::InputSystem del; ed.SelectByName("Third"); del.Inject(input::InputEvent::KeyDown(input::Key::Delete)); del.BeginStep(); ed.ProcessInput(del); CHECK(ed.World().Find("Third") == nullptr);
      input::InputSystem sp; sp.Inject(input::InputEvent::KeyDown(input::Key::Space)); sp.BeginStep(); ed.ProcessInput(sp); CHECK(ed.GetMode() == editor::Mode::Play);
      input::InputSystem es; es.Inject(input::InputEvent::KeyDown(input::Key::Escape)); es.BeginStep(); ed.ProcessInput(es); CHECK(ed.GetMode() == editor::Mode::Edit); CHECK(ed.World().Find("Third") == nullptr); }

    // save / load
    { std::string path = "editor_test_tmp.scene"; CHECK(ed.Save(path).ok() && !ed.Dirty()); editor::Editor e2; CHECK(e2.LoadFile(path).ok());
      CHECK(e2.Text().value() == ed.Text().value()); CHECK(!e2.LoadFile("/nonexistent.scene")); CHECK(e2.Hierarchy().size() == ed.Hierarchy().size());
      CHECK(!e2.LoadText("actor A\nactor A\n")); CHECK(e2.Hierarchy().size() == ed.Hierarchy().size());   // failed load keeps the document
      std::remove(path.c_str()); }

    // rendering is deterministic, non-blank and shows selection/panels
    { editor::Editor r; r.LoadText(kScene); r.SelectByName("Ball"); auto a = r.Render(); auto b = r.Render();
      CHECK(a.Width() == 960 && a.Height() == 540); CHECK(std::equal(a.Data(), a.Data() + 960 * 540 * 3, b.Data()));
      editor::Editor blank; auto c = blank.Render(); CHECK(!std::equal(a.Data(), a.Data() + 960 * 540 * 3, c.Data()));
      auto px = [&](const eng::Canvas& cv, int x, int y) { std::uint8_t R, G, B; cv.Pixel(x, y, R, G, B); return (int)R + G + B; };
      CHECK(px(a, 960 - 100, 8) > 0);      // mode bar painted
      CHECK(r.SavePng("editor_test_tmp.png").ok()); std::remove("editor_test_tmp.png");
      CHECK(r.SavePng("/nonexistent_dir/x.png")  .ok() == false); }
    return tu::Finish("test_editor");
}
