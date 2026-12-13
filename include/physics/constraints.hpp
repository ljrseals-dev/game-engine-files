#pragma once
// Velocity-level constraints with Baumgarte stabilisation, solved inside PhysicsWorld's iteration loop.
#include <cmath>
#include "physics/rigid_body.hpp"

namespace ue::physics {

struct ConstraintId {
    std::uint32_t value = 0;  // 0 = invalid
    bool Valid() const { return value != 0; }
    bool operator==(const ConstraintId& o) const { return value == o.value; }
};

// Keeps two bodies at `restLength` (rope/rod). `rope` = true makes it one-sided (only pulls, never pushes).
struct DistanceConstraint {
    BodyId a, b;
    float restLength = 1.0f;
    float bias = 0.2f;     // Baumgarte factor in (0,1]: fraction of positional error removed per step
    bool rope = false;
};

// Pins a body to a fixed world point `anchor` at distance `restLength` (0 = hard pin; > 0 = pendulum).
struct PinConstraint {
    BodyId body;
    Vec2 anchor;
    float restLength = 0.0f;
    float bias = 0.2f;
};

}  // namespace ue::physics
