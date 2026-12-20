#pragma once
// 2D rigid-body data. Bodies translate only (no rotation): circles and axis-aligned boxes.
#include <cmath>
#include <cstdint>
#include "core/math.hpp"
#include "core/result.hpp"

namespace ue::physics {

using core::Vec2;
using core::AABB;

enum class ShapeType : std::uint8_t { Circle, Box };

struct Shape {
    ShapeType type = ShapeType::Circle;
    float radius = 0.5f;       // Circle
    Vec2 half{0.5f, 0.5f};     // Box half extents
    static Shape Circle(float r) { Shape s; s.type = ShapeType::Circle; s.radius = r; return s; }
    static Shape Box(float hx, float hy) { Shape s; s.type = ShapeType::Box; s.half = {hx, hy}; return s; }
    bool Valid() const {
        switch (type) {
            case ShapeType::Circle: return std::isfinite(radius) && radius > 0 && radius < 1e6f;
            case ShapeType::Box: return std::isfinite(half.x) && std::isfinite(half.y) &&
                half.x > 0 && half.y > 0 && half.x < 1e6f && half.y < 1e6f;
        }
        return false;
    }
    AABB Bounds(Vec2 p) const { return type == ShapeType::Circle ? AABB::FromCenter(p, {radius, radius}) : AABB::FromCenter(p, half); }
    float Area() const { return type == ShapeType::Circle ? core::kPi * radius * radius : 4 * half.x * half.y; }
};

// Generational id: a removed body's id never resolves again, even if its slot is reused.
struct BodyId {
    std::uint32_t index = 0, generation = 0;  // generation 0 = invalid
    bool Valid() const { return generation != 0; }
    bool operator==(const BodyId& o) const { return index == o.index && generation == o.generation; }
    bool operator!=(const BodyId& o) const { return !(*this == o); }
};

constexpr std::uint32_t kAllLayers = 0xFFFFFFFFu;

struct BodyDesc {
    Vec2 position, velocity;
    Shape shape;
    float mass = 1.0f;          // 0 => static (infinite mass, never moves)
    float restitution = 0.3f;   // [0,1]
    float friction = 0.4f;      // >= 0 (Coulomb)
    float gravityScale = 1.0f;
    float linearDamping = 0.0f; // >= 0, 1/s
    std::uint32_t layer = 1;    // this body's layer bits
    std::uint32_t mask = kAllLayers;  // layers this body collides with
    bool isStatic() const { return mass == 0.0f; }

    core::Status Validate() const {
        using core::Status; using core::ErrorCode;
        if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(velocity.x) || !std::isfinite(velocity.y)) return Status(ErrorCode::InvalidArgument, "non-finite position/velocity");
        if (!shape.Valid()) return Status(ErrorCode::InvalidArgument, "invalid shape");
        if (!(mass >= 0) || !std::isfinite(mass) || (mass > 0 && mass < 1e-6f)) return Status(ErrorCode::OutOfRange, "mass must be 0 (static) or in [1e-6, inf)");
        if (!(restitution >= 0 && restitution <= 1)) return Status(ErrorCode::OutOfRange, "restitution must be in [0,1]");
        if (!(friction >= 0) || !std::isfinite(friction)) return Status(ErrorCode::OutOfRange, "friction must be >= 0");
        if (!std::isfinite(gravityScale)) return Status(ErrorCode::OutOfRange, "gravityScale must be finite");
        if (!(linearDamping >= 0) || !std::isfinite(linearDamping)) return Status(ErrorCode::OutOfRange, "linearDamping must be >= 0");
        return Status::Ok();
    }
};

struct RigidBody {
    Vec2 position, velocity, force;  // force is accumulated per step and cleared by Step()
    Shape shape;
    float mass = 1, invMass = 1, restitution = 0.3f, friction = 0.4f, gravityScale = 1, linearDamping = 0;
    std::uint32_t layer = 1, mask = kAllLayers;
    bool alive = false;
    std::uint32_t generation = 0;
    bool isStatic() const { return invMass == 0.0f; }
    AABB Bounds() const { return shape.Bounds(position); }
    Vec2 Momentum() const { return velocity * mass; }
    float KineticEnergy() const { return isStatic() ? 0.0f : 0.5f * mass * velocity.LengthSq(); }
};

}  // namespace ue::physics
