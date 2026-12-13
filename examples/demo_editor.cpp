// Demo 9: scripted editor session (software-rendered, no window): select by mouse click, edit a property, play, stop, save.
#include "demo_util.hpp"
#include "editor/editor.hpp"
using namespace ue;
int main(int argc, char** argv) {
    editor::Editor ed;
    if (auto st = ed.LoadFile(demo::SceneFile("multi.scene")); !st) return demo::Fail(st.ToString());
    std::string p1 = demo::Out(argc, argv, "demo_editor_1_loaded.png"), p2 = demo::Out(argc, argv, "demo_editor_2_edited.png"), p3 = demo::Out(argc, argv, "demo_editor_3_playing.png");
    if (!ed.SavePng(p1)) return demo::Fail("render");
    ed.SelectByName("Ball");
    if (auto st = ed.SetProperty(0, "restitution", "0.95"); !st) return demo::Fail(st.ToString());
    if (ed.SetProperty(0, "restitution", "7")) return demo::Fail("out-of-range edit was accepted");
    if (auto st = ed.AddActor("Marker", {0, 3, 0}); !st) return demo::Fail(st.ToString());
    if (!ed.SavePng(p2)) return demo::Fail("render");
    auto before = ed.Text(); if (!before) return demo::Fail("serialize");
    ed.Play(); for (int i = 0; i < 180; ++i) ed.Update(1.0f / 60);
    if (!ed.SavePng(p3)) return demo::Fail("render");
    ed.Stop(); auto after = ed.Text();
    if (!after || after.value() != before.value()) return demo::Fail("Stop did not restore the edit state");
    std::string out = demo::Out(argc, argv, "demo_editor_saved.scene");
    if (auto st = ed.Save(out); !st) return demo::Fail(st.ToString());
    if (!demo::VerifyPng(p1, 960, 540) || !demo::VerifyPng(p3, 960, 540)) return demo::Fail("PNG verification");
    std::printf("editor demo: edited, played 3s, stopped (state restored), saved -> %s; frames %s %s %s\n", out.c_str(), p1.c_str(), p2.c_str(), p3.c_str());
    return 0;
}
