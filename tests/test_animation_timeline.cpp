#include "animation/timeline.hpp"
#include "test_util.hpp"

using namespace ue::anim;
using namespace ue::anim::bridge;
using ue::anim::timeline::Document;
using ue::anim::timeline::KeyRef;

static Clip MakeClip() {
    Clip c; c.id = "timeline"; c.name = "Timeline"; c.duration = 2.0; c.frameRate = 60.0;
    Track t; t.target = "actor"; t.property = Property::Position; t.type = ValueType::Vec3;
    Keyframe a; a.time = 0; a.value.data = {{0,0,0,0}};
    Keyframe b; b.time = 1; b.value.data = {{10,0,0,0}};
    t.keyframes = {a,b}; c.tracks.push_back(t);
    Track opacity; opacity.target = "actor"; opacity.property = Property::Opacity; opacity.type = ValueType::Scalar;
    Keyframe o; o.time = 0; o.value.data = {{1,0,0,0}}; opacity.keyframes = {o}; c.tracks.push_back(opacity);
    return c;
}

int main() {
    Document doc(MakeClip());
    CHECK(doc.Validate());
    CHECK(doc.InsertKey(0, Keyframe{0.5, Value{{{5,0,0,0}}}, Interpolation::Smooth}));
    CHECK(doc.Clip().tracks[0].keyframes.size() == 3);
    CHECK_NEAR(doc.Clip().tracks[0].keyframes[1].time, 0.5, 1e-9);
    CHECK(!doc.InsertKey(0, Keyframe{0.5, Value{{{8,0,0,0}}}, Interpolation::Linear}));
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
    CHECK(doc.MoveSelection(1.0));
    CHECK_NEAR(doc.Clip().tracks[0].keyframes[2].time, 1.5, 1e-9);
    CHECK(doc.SetTrackLocked(0, true));
    CHECK(!doc.InsertKey(0, Keyframe{0.25, Value{{{2,0,0,0}}}, Interpolation::Linear}));
    CHECK(doc.SetTrackVisible(1, false));
    CHECK(!doc.TrackStates()[1].visible);
    CHECK(doc.SetTrackGroup(1, "Character"));
    CHECK(doc.TrackStates()[1].group == "Character");
    CHECK(!doc.MoveSelection(std::numeric_limits<double>::infinity()));
    CHECK(!doc.Select({KeyRef{9,0}}));
    CHECK_NEAR(doc.Snap(0.501), 0.5, 1e-9);
    CHECK(doc.DeleteSelection() == false); // selection is still populated but includes a locked track
    CHECK(doc.Undo());
    CHECK(doc.Validate());
    return tu::Finish("animation_timeline");
}
