// Demo 2: character with Idle/Run/Jump/Land, squash-stretch and Verlet scarf secondary motion (scenes/character.scene).
// Also drives the ue::anim locomotion state machine from the same character and reports state transitions.
#include "animation/character.hpp"
#include "demo_util.hpp"
int main(int argc, char** argv) {
    int rc = demo::RunSceneDemo("character", "character.scene", "demo_character.gif", argc, argv);
    if (rc) return rc;
    // Secondary check of the animation layer: scripted input through an ICharacterController.
    eng::CharacterComponent cc; ue::anim::CharacterComponentController ctl(cc);
    auto m = ue::anim::MakeLocomotionMachine(); if (!m) return demo::Fail(m.status().ToString());
    ue::anim::CharacterAnimator an(ctl, m.value());
    std::string last; int transitions = 0;
    for (int i = 0; i < 300; ++i) {
        cc.vel.x = (i > 30 && i < 200) ? 5.0f : 0.0f;
        an.Update(1.0f / 60);
        if (an.Machine().Current() != last) { last = an.Machine().Current(); ++transitions; std::printf("  t=%.2fs -> %s\n", i / 60.0, last.c_str()); }
    }
    if (transitions < 3) return demo::Fail("animator did not transition Idle -> Run -> Idle");
    return 0;
}
