#include "animation/graph.hpp"
#include "test_util.hpp"
#include <limits>

using namespace ue::anim::graph;

int main() {
    Curve curve({{0.0, 0.0, {}, {0.0, 0.0}, Interpolation::Linear},
                 {1.0, 10.0, {0.0, 0.0}, {}, Interpolation::Linear}});
    CHECK(curve.Validate().ok());
    auto middle = curve.Sample(0.5);
    CHECK(middle.ok());
    CHECK_NEAR(middle.value(), 5.0, 1e-9);

    CHECK(curve.SetInterpolation(0, Interpolation::Constant).ok());
    auto held = curve.Sample(0.75);
    CHECK(held.ok());
    CHECK_NEAR(held.value(), 0.0, 1e-9);

    CHECK(curve.SetInterpolation(0, Interpolation::CubicBezier).ok());
    CHECK(curve.GenerateAutoTangents().ok());
    auto smooth = curve.Sample(0.5);
    CHECK(smooth.ok());
    CHECK_NEAR(smooth.value(), 5.0, 1e-6);

    CHECK(curve.Transform(2.0, 3.0, 1.0, -2.0).ok());
    auto transformed = curve.Sample(2.0);
    CHECK(transformed.ok());
    CHECK_NEAR(transformed.value(), 13.0, 1e-6);

    const auto before = curve.Keys().front().time;
    CHECK(!curve.Transform(0.0, 1.0));
    CHECK_NEAR(curve.Keys().front().time, before, 1e-12);

    Key invalid = curve.Keys().front();
    invalid.outgoing.time = -1.0;
    CHECK(!curve.SetKey(0, invalid));
    CHECK(!curve.Sample(std::numeric_limits<double>::quiet_NaN()));

    Curve unordered({{1.0, 0.0}, {0.0, 1.0}});
    CHECK(!unordered.Validate());
    Curve negativeTime({{-0.1, 0.0}});
    CHECK(!negativeTime.Validate());
    return tu::Finish("animation_graph");
}
