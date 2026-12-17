#include <limits>
#include "animation/character.hpp"
#include "animation/procedural.hpp"
#include "test_util.hpp"

using namespace ue::anim;

static AnimationPlayer::Clip EventClip(bool loop) {
    auto c = std::make_shared<AnimationClip>(); c->loop = loop; c->SetDuration(1.0f);
    c->floatTracks["x"].AddKey(0, 0); c->floatTracks["x"].AddKey(1, 10);
    c->AddEvent(0.0f, "start"); c->AddEvent(0.5f, "mid");
    return c;
}
static int Count(const std::vector<AnimEvent>& e, const char* n) { int k = 0; for (auto& x : e) if (x.name == n) ++k; return k; }

static void Spin(AnimStateMachine& sm, int n) { for (int i = 0; i < n; ++i) { sm.Update(0.016f); } }

int main() {
    // ---- tracks
    { Track<float> t; CHECK(t.AddKey(0, 0)); CHECK(t.AddKey(1, 10));
      CHECK(!t.AddKey(1, 5));                      // non-increasing time rejected
      CHECK(!t.AddKey(NAN, 5));
      CHECK(!t.AddKey(2, NAN));
      CHECK(!t.AddKey(2, 5, static_cast<Interp>(255)));
      CHECK_NEAR(t.Evaluate(0.5f), 5, 1e-5); CHECK_NEAR(t.Evaluate(-3), 0, 1e-6); CHECK_NEAR(t.Evaluate(9), 10, 1e-6); }
    { Track<float> t; t.AddKey(0, 0, Interp::Step); t.AddKey(1, 10);
      CHECK_NEAR(t.Evaluate(0.99f), 0, 1e-6); CHECK_NEAR(t.Evaluate(1.0f), 10, 1e-6); }
    { Track<float> t; t.AddKey(0, 0, Interp::Smooth); t.AddKey(1, 1);
      CHECK_NEAR(t.Evaluate(0.5f), 0.5f, 1e-5); CHECK(t.Evaluate(0.25f) < 0.25f); }
    { Track<float> t; t.AddKey(0, 0, Interp::Cubic); t.AddKey(1, 1, Interp::Cubic); t.AddKey(2, 0);
      CHECK_NEAR(t.Evaluate(1.0f), 1, 1e-5); float m = t.Evaluate(0.5f); CHECK(m > 0 && m < 1);
      for (float x = 0; x <= 2; x += 0.1f) CHECK(std::isfinite(t.Evaluate(x))); }
    { Track<Vec3> t; t.AddKey(0, {0, 0, 0}); t.AddKey(2, {2, 4, 6}); CHECK(!t.AddKey(3, {NAN, 0, 0})); Vec3 v = t.Evaluate(1); CHECK_NEAR(v.x, 1, 1e-5); CHECK_NEAR(v.z, 3, 1e-5); }
    { Track<Quat> t; t.AddKey(0, Quat{}); t.AddKey(1, Quat::FromAxisAngle({0, 0, 1}, 1.0f));
      Quat q = t.Evaluate(0.5f); Vec3 r = q.Rotate({1, 0, 0}); CHECK_NEAR(std::atan2(r.y, r.x), 0.5f, 1e-3); CHECK_NEAR(q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z, 1, 1e-4); }
    { Track<float> t; CHECK_NEAR(t.Evaluate(1), 0, 1e-9); }

    // ---- clip / events
    { AnimationClip c; CHECK(!c.AddEvent(-1, "a")); CHECK(!c.AddEvent(0.1f, "")); c.AddEvent(0.9f, "b"); c.AddEvent(0.1f, "a");
      CHECK(c.Events().size() == 2 && c.Events()[0].name == "a");
      AnimationClip invalidDuration; invalidDuration.SetDuration(-1.0f); CHECK(!invalidDuration.Validate()); }
    // events: exactly once per crossing, loop
    { AnimationPlayer p; p.Play(EventClip(true)); std::vector<AnimEvent> ev;
      p.Update(0.25f, &ev); CHECK(Count(ev, "start") == 1 && Count(ev, "mid") == 0);   // first update includes t=0
      ev.clear(); p.Update(0.25f, &ev); CHECK(Count(ev, "mid") == 1);                   // lands exactly on 0.5 -> included (lo, hi]
      ev.clear(); p.Update(0.25f, &ev); CHECK(Count(ev, "mid") == 0);   // already fired
      ev.clear(); AnimationPlayer q; q.Play(EventClip(true)); int mids = 0, starts = 0;
      for (int i = 0; i < 400; ++i) { ev.clear(); q.Update(0.01f, &ev); mids += Count(ev, "mid"); starts += Count(ev, "start"); }
      CHECK(mids == 4); CHECK(starts == 4 || starts == 5); }
    // huge dt on loop: event work is bounded and the final sample remains inside the clip
    { AnimationPlayer p; p.Play(EventClip(true)); std::vector<AnimEvent> ev; p.Update(std::numeric_limits<float>::max(), &ev);
      CHECK(ev.size() <= 10000); CHECK(p.Time() >= 0 && p.Time() <= 1.0f); CHECK(std::isfinite(p.Time())); }
    // non-loop: finishes, events once, no more events afterwards; max finite dt cannot overflow playback state
    { AnimationPlayer p; p.Play(EventClip(false)); std::vector<AnimEvent> ev; p.Update(std::numeric_limits<float>::max(), &ev);
      CHECK(Count(ev, "mid") == 1); CHECK(p.Finished()); CHECK(!p.IsPlaying()); CHECK_NEAR(p.Time(), 1.0f, 1e-6);
      ev.clear(); p.Update(1.0f, &ev); CHECK(ev.empty()); CHECK_NEAR(p.Sample().floats.at("x"), 10, 1e-5); }
    // pause / resume / speed / seek / reverse
    { AnimationPlayer p; p.Play(EventClip(true)); p.Update(0.2f); p.Pause(); float t = p.Time(); p.Update(1.0f); CHECK_NEAR(p.Time(), t, 1e-6);
      p.Resume(); p.SetSpeed(2.0f); p.Update(0.1f); CHECK_NEAR(p.Time(), t + 0.2f, 1e-4);
      p.SeekNormalized(0.75f); CHECK_NEAR(p.Time(), 0.75f, 1e-5); p.SeekTime(99); CHECK_NEAR(p.Time(), 1.0f, 1e-5);
      p.SetSpeed(NAN); CHECK_NEAR(p.Speed(), 2.0f, 1e-6); p.SetSpeed(1e9f); CHECK(p.Speed() <= 100.0f); }
    { AnimationPlayer p; p.Play(EventClip(true)); p.SeekTime(0.9f); p.SetSpeed(-1.0f); std::vector<AnimEvent> ev; p.Update(0.5f, &ev);
      CHECK(Count(ev, "mid") == 1); CHECK_NEAR(p.Time(), 0.4f, 1e-4); }
    { AnimationPlayer p; std::vector<AnimEvent> ev; p.Update(1.0f, &ev); CHECK(ev.empty()); CHECK(!p.IsPlaying()); CHECK(p.Sample().floats.empty()); }
    { AnimationPlayer p; p.Play(EventClip(true)); p.Update(NAN); p.Update(-1); p.Update(INFINITY); CHECK(std::isfinite(p.Time())); CHECK_NEAR(p.Time(), 0, 1e-6); }
    // seek re-arms events at the target
    { AnimationPlayer p; p.Play(EventClip(false)); p.Update(0.75f); p.SeekTime(0.25f); std::vector<AnimEvent> ev; p.Update(0.5f, &ev); CHECK(Count(ev, "mid") == 1); }

    // ---- blend samples
    { ClipSample a, b; a.floats["x"] = 0; b.floats["x"] = 10; b.floats["y"] = 3;
      auto r = BlendSamples(a, b, 0.25f); CHECK_NEAR(r.floats["x"], 2.5f, 1e-5); CHECK_NEAR(r.floats["y"], 3, 1e-6);
      CHECK_NEAR(BlendSamples(a, b, -5).floats["x"], 0, 1e-6); CHECK_NEAR(BlendSamples(a, b, 5).floats["x"], 10, 1e-6); }

    // ---- state machine
    { auto m = MakeLocomotionMachine(); CHECK(m); if (m) {
        auto& sm = *m.value(); CHECK(sm.Current() == "Idle");
        sm.SetFloat("speed", 2.0f); sm.Update(0.016f); CHECK(sm.Blending()); CHECK(sm.Target() == "Run");
        float prog = sm.BlendProgress(); sm.Update(0.03f); CHECK(sm.BlendProgress() > prog);
        Spin(sm, 20); CHECK(sm.Current() == "Run" && !sm.Blending());
        sm.SetTrigger("jump"); sm.Update(0.016f); CHECK(sm.Target() == "Jump"); CHECK(!sm.params.Trigger("jump"));  // consumed
        Spin(sm, 10); CHECK(sm.Current() == "Jump");
        sm.SetBool("grounded", true); Spin(sm, 10); CHECK(sm.Current() == "Land");
        sm.SetFloat("speed", 0); Spin(sm, 60); CHECK(sm.Current() == "Idle"); } }
    { AnimStateMachine sm; CHECK(!sm.AddState("", EventClip(true))); CHECK(!sm.AddState("a", nullptr)); CHECK(sm.AddState("a", EventClip(true)));
      CHECK(!sm.AddState("a", EventClip(true)));
      AnimStateMachine::Transition t; t.from = "a"; t.to = "zz"; t.when = [](const AnimParams&) { return true; }; CHECK(!sm.AddTransition(t));
      t.to = "a"; t.when = nullptr; CHECK(!sm.AddTransition(t));
      CHECK(!sm.Start("nope")); CHECK(sm.Start()); }
    { // exit-time transition + zero-duration crossfade is instantaneous
      AnimStateMachine sm; sm.AddState("a", EventClip(false)); sm.AddState("b", EventClip(true));
      AnimStateMachine::Transition t; t.from = "a"; t.to = "b"; t.exitTime = 0.5f; t.duration = 0; sm.AddTransition(t); sm.Start();
      sm.Update(0.3f); CHECK(sm.Current() == "a"); sm.Update(0.3f); CHECK(sm.Current() == "b" && !sm.Blending()); }
    { // crossfade samples blend between the two clips
      auto lo = std::make_shared<AnimationClip>(); lo->SetDuration(1); lo->floatTracks["v"].AddKey(0, 0); lo->floatTracks["v"].AddKey(1, 0);
      auto hi = std::make_shared<AnimationClip>(); hi->SetDuration(1); hi->floatTracks["v"].AddKey(0, 10); hi->floatTracks["v"].AddKey(1, 10);
      AnimStateMachine sm; sm.AddState("lo", lo); sm.AddState("hi", hi);
      AnimStateMachine::Transition t; t.from = "lo"; t.to = "hi"; t.duration = 1.0f; t.when = [](const AnimParams& p) { return p.Bool("go"); }; sm.AddTransition(t); sm.Start();
      sm.SetBool("go", true); sm.Update(0.01f); sm.Update(0.5f);
      float v = sm.Sample().floats.at("v"); CHECK(v > 3 && v < 7); CHECK(sm.Blending()); sm.Update(1.0f); CHECK_NEAR(sm.Sample().floats.at("v"), 10, 1e-4); }
    { // footstep events surface from the run cycle
      auto m = MakeLocomotionMachine(); auto& sm = *m.value(); sm.SetFloat("speed", 3); int steps = 0;
      for (int i = 0; i < 200; ++i) { sm.Update(0.01f); for (auto& e : sm.TakeEvents()) steps += e.name == "footstep"; } CHECK(steps >= 2); }

    // ---- skeleton / pose / FK
    Skeleton sk;
    auto hip = sk.AddBone("hip", -1, {{0, 0, 0}, Quat{}, {1, 1, 1}});
    auto knee = sk.AddBone("knee", hip.value(), {{0, -1, 0}, Quat{}, {1, 1, 1}});
    auto ankle = sk.AddBone("ankle", knee.value(), {{0, -1, 0}, Quat{}, {1, 1, 1}});
    CHECK(hip && knee && ankle); CHECK(!sk.AddBone("hip", -1, {})); CHECK(!sk.AddBone("x", 7, {})); CHECK(!sk.AddBone("", -1, {}));
    CHECK(sk.Find("knee") == 1 && sk.Find("zz") == -1);
    { Pose p = BindPose(sk); auto w = ComputeWorld(sk, p); CHECK(w.size() == 3); CHECK_NEAR(w[2].position.y, -2, 1e-5);
      p.local[0].rotation = Quat::FromAxisAngle({0, 0, 1}, 3.14159265f / 2); w = ComputeWorld(sk, p);
      CHECK_NEAR(w[2].position.x, 2, 1e-4); CHECK_NEAR(w[2].position.y, 0, 1e-4);
      Pose bad; CHECK(ComputeWorld(sk, bad).empty()); }
    { Pose a = BindPose(sk), b = BindPose(sk); b.local[1].position = {0, -3, 0};
      auto r = BlendPoses(a, b, 0.5f); CHECK(r); CHECK_NEAR(r.value().local[1].position.y, -2, 1e-5);
      std::vector<float> mask{1, 0, 1}; auto m = BlendPoses(a, b, 1.0f, &mask); CHECK_NEAR(m.value().local[1].position.y, -1, 1e-5);
      Pose c; CHECK(!BlendPoses(a, c, 0.5f)); }

    // ---- IK
    { Pose p = BindPose(sk); Vec3 target{0.7f, -1.2f, 0}; bool ok = SolveTwoBoneIK(sk, p, 0, 1, 2, target, {1, 0, 0}, 1.0f); CHECK(ok);
      auto w = ComputeWorld(sk, p); CHECK_NEAR((w[2].position - target).Length(), 0, 1e-3);
      CHECK_NEAR((w[1].position - w[0].position).Length(), 1, 1e-4); CHECK_NEAR((w[2].position - w[1].position).Length(), 1, 1e-4);
      CHECK(w[1].position.x > 0); }     // bends toward the pole
    { Pose p = BindPose(sk); Vec3 target{0, -10, 0}; CHECK(SolveTwoBoneIK(sk, p, 0, 1, 2, target, {1, 0, 0}));
      auto w = ComputeWorld(sk, p); CHECK_NEAR((w[2].position - w[0].position).Length(), 2, 1e-3);   // clamped to reach
      CHECK_NEAR((w[1].position - w[0].position).Length(), 1, 1e-4); CHECK(std::isfinite(w[2].position.x)); }
    { Pose p = BindPose(sk), orig = p; CHECK(SolveTwoBoneIK(sk, p, 0, 1, 2, {1, -1, 0}, {1, 0, 0}, 0.0f));
      auto a = ComputeWorld(sk, p), b = ComputeWorld(sk, orig); CHECK_NEAR((a[2].position - b[2].position).Length(), 0, 1e-6); }
    { Pose p = BindPose(sk), orig = p; CHECK(!SolveTwoBoneIK(sk, p, 0, 2, 1, {1, -1, 0}, {1, 0, 0}));   // not a chain
      CHECK(!SolveTwoBoneIK(sk, p, 0, 1, 2, {NAN, 0, 0}, {1, 0, 0})); CHECK(!SolveTwoBoneIK(sk, p, 0, 1, 9, {1, -1, 0}, {1, 0, 0}));
      CHECK_NEAR(p.local[1].rotation.w, orig.local[1].rotation.w, 1e-9); }
    { Pose p = BindPose(sk); for (int i = 0; i < 200; ++i) { float a = i * 0.13f; Vec3 t{std::cos(a) * 1.5f, -std::fabs(std::sin(a)) * 1.9f - 0.1f, std::sin(a * 1.7f) * 0.5f};
        CHECK(SolveTwoBoneIK(sk, p, 0, 1, 2, t, {1, 0, 0})); auto w = ComputeWorld(sk, p);
        if (!(std::fabs((w[2].position - w[1].position).Length() - 1) < 1e-3 && std::fabs((w[1].position - w[0].position).Length() - 1) < 1e-3)) CHECK(false); } }

    // ---- procedural layers
    { auto br = std::make_shared<BreathingLayer>(); br->bone = "knee"; ProceduralStack st; st.Add(br, 1.0f); CHECK(st.Size() == 1);
      Pose base = BindPose(sk); st.Update(1.0f); Pose out = st.Evaluate(sk, base); CHECK_NEAR(base.local[1].scale.y, 1, 1e-9);
      CHECK(std::isfinite(out.local[1].scale.y)); st.SetWeight(0, 0); Pose z = st.Evaluate(sk, base); CHECK_NEAR(z.local[1].scale.y, 1, 1e-9);
      CHECK(!st.SetWeight(5, 1)); st.Add(nullptr); CHECK(st.Size() == 1); }
    { auto sw = std::make_shared<SwayLayer>(); sw->bone = "nope"; ProceduralStack st; st.Add(sw); Pose base = BindPose(sk); st.Update(0.5f);
      Pose out = st.Evaluate(sk, base); CHECK_NEAR(out.local[0].rotation.w, 1, 1e-9); }   // unknown bone ignored
    { auto sp = std::make_shared<SpringFollowLayer>(); sp->bone = "ankle"; sp->SetStiffness(200, 0.2f);
      sp->SetDriver({0, 0, 0}); sp->Update(0.016f); CHECK_NEAR(sp->Lag().Length(), 0, 1e-6);
      sp->SetDriver({5, 0, 0}); float peak = 0; for (int i = 0; i < 30; ++i) { sp->Update(0.016f); peak = std::max(peak, sp->Lag().Length()); }
      CHECK(peak > 1.0f); for (int i = 0; i < 600; ++i) { sp->Update(0.016f); } CHECK(sp->Lag().Length() < 0.05f);   // settles
      sp->SetDriver({NAN, 0, 0}); sp->Update(NAN); CHECK(ue::core::IsFinite(sp->Lag())); }

    // ---- character integration
    { eng::CharacterComponent cc; CharacterComponentController ctl(cc); ctl.SetMoveInput(5); CHECK_NEAR(cc.inputX, 1, 1e-9);
      ctl.SetMoveInput(NAN); CHECK_NEAR(cc.inputX, 0, 1e-9); ctl.RequestJump(); CHECK(cc.wantJump);
      CHECK(ctl.State() == LocomotionState::Idle); }
    { struct Fake : ICharacterController { float vx = 0; bool g = true;
        void SetMoveInput(float) override {} void RequestJump() override {} LocomotionState State() const override { return LocomotionState::Idle; }
        bool Grounded() const override { return g; } Vec3 Velocity() const override { return {vx, 0, 0}; } } f;
      auto m = MakeLocomotionMachine(); CharacterAnimator an(f, m.value());
      f.vx = 3; for (int i = 0; i < 100; ++i) { an.Update(0.016f); } CHECK(an.Machine().Current() == "Run"); CHECK(an.footsteps > 0);
      f.g = false; an.Update(0.016f); an.Update(0.016f); CHECK(an.Machine().Target() == "Jump" || an.Machine().Current() == "Jump");
      f.g = true; for (int i = 0; i < 200; ++i) { an.Update(0.016f); } CHECK(an.Machine().Current() == "Run"); }
    // determinism: same input -> same sampled output
    { auto run = [] { auto m = MakeLocomotionMachine(); auto& sm = *m.value(); double acc = 0;
        for (int i = 0; i < 500; ++i) { sm.SetFloat("speed", (i / 50) % 2 ? 2.f : 0.f); if (i % 130 == 0) sm.SetTrigger("jump"); if (i % 130 == 60) sm.SetBool("grounded", true); else if (i % 130 == 1) sm.SetBool("grounded", false);
          sm.Update(0.016f); auto s = sm.Sample(); acc = acc * 1.0001 + s.floats["bob"] + s.floats["squash"]; } return acc; };
      CHECK(run() == run()); }

    return tu::Finish("test_animation");
}
