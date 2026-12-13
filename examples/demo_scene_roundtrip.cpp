// Demo 7: load a scene, save it, reload the saved file, and require identical text and identical simulation results.
#include "demo_util.hpp"
int main(int argc, char** argv) {
    eng::SceneLoader loader; eng::World w1; eng::SceneDesc d1;
    if (auto st = ue::scene::LoadFile(w1, loader, demo::SceneFile("multi.scene"), d1); !st) return demo::Fail(st.ToString());
    std::string saved = demo::Out(argc, argv, "demo_roundtrip.scene");
    if (auto st = ue::scene::SaveFile(w1, d1, saved); !st) return demo::Fail(st.ToString());
    eng::World w2; eng::SceneDesc d2;
    if (auto st = ue::scene::LoadFile(w2, loader, saved, d2); !st) return demo::Fail(st.ToString());
    auto t1 = ue::scene::Serialize(w1, d1), t2 = ue::scene::Serialize(w2, d2);
    if (!t1 || !t2 || t1.value() != t2.value()) return demo::Fail("saved scene differs from loaded scene");
    for (int i = 0; i < 300; ++i) { w1.Tick(1.0f / 60); w2.Tick(1.0f / 60); }
    ue::core::Hasher h1, h2; for (auto* a : w1.Actors()) for (auto* c : a->Components()) h1.Value(c->StateHash());
    for (auto* a : w2.Actors()) for (auto* c : a->Components()) h2.Value(c->StateHash());
    if (h1.Digest() != h2.Digest()) return demo::Fail("simulation diverged after save/load");
    // A broken scene must be rejected without touching the world.
    eng::World w3; eng::SceneDesc d3; auto bad = ue::scene::Load(w3, loader, "actor A\nactor A\n", d3);
    if (bad.ok() || !w3.Actors().empty()) return demo::Fail("duplicate actor was not rejected transactionally");
    std::printf("scene round trip: %zu actors, saved -> %s, text identical, 300-step state hash %016llx identical; bad scene rejected (%s)\n",
                w1.Actors().size(), saved.c_str(), (unsigned long long)h1.Digest(), bad.ToString().c_str());
    return 0;
}
