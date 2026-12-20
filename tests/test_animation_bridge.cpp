#include "animation/bridge.hpp"
#include "test_util.hpp"
#include <limits>

using namespace ue::anim::bridge;

int main() {
    Clip c; c.id = "walk"; c.name = "Walk"; c.duration = 1.0; c.frameRate = 60.0;
    Track t; t.target = "Actor_01"; t.property = Property::Position; t.type = ValueType::Vec3;
    Keyframe a; a.time = 0.0; a.value.data = {{0, 0, 0, 0}};
    Keyframe b; b.time = 1.0; b.value.data = {{10, 4, 0, 0}};
    t.keyframes = {a, b}; c.tracks.push_back(t);
    CHECK(Validate(c).ok());
    Clip duplicate = c; duplicate.tracks.push_back(duplicate.tracks.front());
    CHECK(!Validate(duplicate));
    Clip invalidProperty = c; invalidProperty.tracks[0].property = static_cast<Property>(255); CHECK(!Validate(invalidProperty));
    Clip invalidType = c; invalidType.tracks[0].type = static_cast<ValueType>(255); CHECK(!Validate(invalidType));
    Clip invalidInterpolation = c; invalidInterpolation.tracks[0].keyframes[0].interpolation = static_cast<Interpolation>(255); CHECK(!Validate(invalidInterpolation));

    auto mid = Sample(c.tracks[0], 0.5);
    CHECK(std::fabs(mid.data[0] - 5.0) < 1e-9);
    CHECK(std::fabs(mid.data[1] - 2.0) < 1e-9);
    c.tracks[0].keyframes[1].time = 0.0;
    CHECK(!Validate(c));
    c.tracks[0].keyframes[1].time = 1.0;
    c.tracks[0].keyframes[1].value.data[0] = std::numeric_limits<double>::infinity();
    CHECK(!Validate(c));
    c.tracks[0].keyframes[1].value.data[0] = 10.0;
    c.tracks[0].keyframes[0].interpolation = Interpolation::Step;
    CHECK(std::fabs(Sample(c.tracks[0], 0.75).data[0]) < 1e-9);
    return tu::Finish("animation_bridge");
}
