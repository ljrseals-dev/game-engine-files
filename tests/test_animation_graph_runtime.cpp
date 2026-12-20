#include "animation/graph_runtime.hpp"
#include "test_util.hpp"
#include <memory>
#include <limits>
#include <vector>

using namespace ue::anim;
using namespace ue::anim::runtime;

static std::shared_ptr<AnimationClip> MakeClip(const char* name, float from, float to) {
    auto clip = std::make_shared<AnimationClip>();
    clip->name = name;
    Track<float> track;
    CHECK(track.AddKey(0.0f, from));
    CHECK(track.AddKey(1.0f, to));
    clip->floatTracks["root.x"] = track;
    clip->SetDuration(1.0f);
    return clip;
}

int main() {
    GraphTopology graph;
    CHECK(graph.AddNode({"source", NodeKind::Clip, {{"pose", PinType::Pose, true}}}));
    CHECK(graph.AddNode({"blend", NodeKind::Blend, {{"a", PinType::Pose, false}, {"out", PinType::Pose, true}}}));
    CHECK(graph.Connect({"source", "pose", "blend", "a"}));
    CHECK(!graph.Connect({"blend", "out", "source", "pose"}));
    CHECK(!graph.Connect({"source", "pose", "blend", "missing"}));

    StateMachine machine;
    CHECK(machine.AddState({"idle", MakeClip("idle", 0.0f, 0.0f), "idle.enter", "idle.exit"}));
    CHECK(machine.AddState({"run", MakeClip("run", 10.0f, 20.0f), "run.enter", "run.exit"}));
    CHECK(machine.SetBool("moving", false));
    CHECK(machine.AddTransition({"idle", "run", {Condition::Type::Boolean, "moving", Compare::Equal, true, 0.0f}, 0.5f}));
    CHECK(machine.SetStartState("idle"));
    CHECK(machine.Validate());
    std::vector<AnimEvent> events;
    CHECK(machine.Play());
    machine.Update(0.1f, &events);
    CHECK(machine.CurrentState() == "idle");
    CHECK(!events.empty());
    CHECK(events.back().name == "idle.enter");

    CHECK(machine.SetBool("moving", true));
    machine.Update(0.1f, &events);
    CHECK(machine.IsTransitioning());
    CHECK(machine.CurrentState() == "idle");
    machine.Update(0.1f, &events); // advance beyond the transition's zero-weight entry frame
    auto blended = machine.Evaluate();
    CHECK(blended.floats.count("root.x") == 1);
    CHECK(blended.floats["root.x"] > 0.0f);
    machine.Update(0.5f, &events);
    CHECK(!machine.IsTransitioning());
    CHECK(machine.CurrentState() == "run");
    CHECK(events.back().name == "run.enter");

    CHECK(!machine.SetFloat("bad", std::numeric_limits<float>::infinity()));
    StateMachine invalid;
    CHECK(!invalid.Play());
    return tu::Finish("animation_graph_runtime");
}
