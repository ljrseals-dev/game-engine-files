#include "animation/motion_intelligence.hpp"
#include "test_util.hpp"
#include <limits>

using namespace ue::anim::motion;

static Pose MakePose(double x, double speed) {
    Pose p; p.rootPosition={x,0,0}; p.rootVelocity={speed,0,0}; p.facing={1,0,0};
    p.joints.push_back({"hip",{x,1,0},{speed,0,0}});
    p.joints.push_back({"foot",{x,0,0},{speed,0,0}});
    return p;
}
int main() {
    MotionFeatures walk, run, query;
    CHECK(ExtractFeatures(MakePose(0,1), {{0.25,{0.25,0,0},{1,0,0}}}, walk));
    CHECK(ExtractFeatures(MakePose(0,3), {{0.25,{0.75,0,0},{3,0,0}}}, run));
    CHECK(ExtractFeatures(MakePose(0,1.1), {{0.25,{0.275,0,0},{1.1,0,0}}}, query));
    CHECK(Similarity(query,walk) < Similarity(query,run));
    MotionFeatures translated;
    CHECK(ExtractFeatures(MakePose(20,1), {{0.25,{20.25,0,0},{1,0,0}}}, translated));
    CHECK(std::fabs(Similarity(walk,translated)) < 1e-12);
    MotionDatabase db;
    CHECK(db.Add({"walk_01","walk",walk}));
    CHECK(db.Add({"run_01","run",run}));
    CHECK(!db.Add({"walk_01","walk",walk}));
    auto matches=db.Query(query,2);
    CHECK(matches.size()==2);
    CHECK(matches[0].id=="walk_01");
    CHECK(matches[0].similarity > matches[1].similarity);
    TransitionModel transitions;
    CHECK(transitions.AddSequence({"idle","walk","stop","idle"}));
    CHECK(transitions.AddSequence({"idle","walk","turn"}));
    CHECK(transitions.PredictNext("idle")=="walk");
    CHECK(ContinuityScore(MakePose(0,1),MakePose(0,1))==0.0);
    Pose invalid=MakePose(0,1);
    invalid.joints.push_back({"hip",{},{}}); // duplicate normalized bone name
    MotionFeatures untouched;
    CHECK(!ExtractFeatures(invalid,{},untouched));
    CHECK(std::isinf(ContinuityScore(MakePose(0,1),MakePose(1,1))));
    return tu::Finish("animation_motion_intelligence");
}
