#include "animation/timeline.hpp"
#include "test_util.hpp"
#include <limits>

using namespace ue::anim::bridge;
using ue::anim::timeline::Document;
using ue::anim::timeline::KeyRef;

static Keyframe MakeKey(double time, double x, Interpolation interpolation) {
    Keyframe key; key.time = time; key.value.data = {{x,0,0,0}}; key.interpolation = interpolation; return key;
}
static Clip MakeClip() {
    Clip c; c.id = "timeline"; c.name = "Timeline"; c.duration = 2.0; c.frameRate = 60.0;
    Track t; t.target = "actor"; t.property = Property::Position; t.type = ValueType::Vec3;
    t.keyframes = {MakeKey(0, 0, Interpolation::Linear), MakeKey(1, 10, Interpolation::Linear)};
    c.tracks.push_back(t);
    Track opacity; opacity.target = "actor"; opacity.property = Property::Opacity; opacity.type = ValueType::Scalar;
    opacity.keyframes = {MakeKey(0, 1, Interpolation::Linear)}; c.tracks.push_back(opacity);
    return c;
}
int main() {
    Document doc(MakeClip());
    CHECK(doc.Validate());
    CHECK(doc.InsertKey(0, MakeKey(0.5, 5, Interpolation::Smooth)));
    CHECK(doc.Clip().tracks[0].keyframes.size() == 3);
    CHECK_NEAR(doc.Clip().tracks[0].keyframes[1].time, 0.5, 1e-9);
    CHECK(!doc.InsertKey(0, MakeKey(0.5, 8, Interpolation::Linear)));
    CHECK(doc.Select({KeyRef{0,1}, KeyRef{0,1}}));
    CHECK(doc.Selection().size() == 1);
    CHECK(doc.CopySelection());
    CHECK(doc.Paste(1.5));
    CHECK(doc.Clip().tracks[0].keyframes.size() == 4);
    CHECK_NEAR(doc.Clip().tracks[0].keyframes[3].time, 1.5, 1e-9);
    CHECK(doc.Undo());
    CHECK(doc.Clip().tracks[0].keyframes.size() == 3);
    CHECK(doc.Redo());
    CHECK(doc.Clip().tracks[0].keyframes.size() == 4);
    CHECK(doc.Select({KeyRef{0,1}, KeyRef{1,0}}));
    CHECK(doc.SetInterpolation(Interpolation::Step));
    CHECK(doc.Clip().tracks[0].keyframes[1].interpolation == Interpolation::Step);
    CHECK(doc.MoveSelection(0.25)); // move into free frames; collisions remain rejected
    CHECK_NEAR(doc.Clip().tracks[0].keyframes[1].time, 0.75, 1e-9);
    CHECK(doc.Selection().size() == 2);
    CHECK(doc.SetTrackLocked(0, true));
    CHECK(!doc.InsertKey(0, MakeKey(0.25, 2, Interpolation::Linear)));
    CHECK(doc.SetTrackVisible(1, false));
    CHECK(!doc.TrackStates()[1].visible);
    CHECK(doc.SetTrackGroup(1, "Character"));
    CHECK(doc.TrackStates()[1].group == "Character");
    CHECK(!doc.MoveSelection(std::numeric_limits<double>::infinity()));
    CHECK(!doc.Select({KeyRef{9,0}}));
    CHECK_NEAR(doc.Snap(0.501), 0.5, 1e-9);
    CHECK(!doc.DeleteSelection());
    CHECK(doc.Undo());
    CHECK(doc.Validate());
    return tu::Finish("animation_timeline");
}
