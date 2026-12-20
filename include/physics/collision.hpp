#pragma once
// Narrow-phase collision tests. Manifold normal points from A to B; penetration is the overlap depth.
#include <algorithm>
#include <cmath>
#include "physics/rigid_body.hpp"

namespace ue::physics {

namespace collision_detail {
inline bool Finite(Vec2 v) { return std::isfinite(v.x) && std::isfinite(v.y); }
inline bool ValidCircle(Vec2 p, float r) { return Finite(p) && std::isfinite(r) && r > 0.0f; }
inline bool ValidBox(Vec2 p, Vec2 h) {
    return Finite(p) && std::isfinite(h.x) && std::isfinite(h.y) && h.x > 0.0f && h.y > 0.0f;
}
}  // namespace collision_detail


struct Manifold {
    Vec2 normal;          // unit vector A -> B
    float penetration = 0;
    Vec2 point;           // a point on the contact (approximate)
};

inline bool ShouldCollide(std::uint32_t layerA, std::uint32_t maskA, std::uint32_t layerB, std::uint32_t maskB) {
    return (layerA & maskB) != 0 && (layerB & maskA) != 0;
}

inline bool CircleCircle(Vec2 pa, float ra, Vec2 pb, float rb, Manifold& m) {
    if (!collision_detail::ValidCircle(pa, ra) || !collision_detail::ValidCircle(pb, rb)) return false;
    Vec2 d = pb - pa; float r = ra + rb, d2 = d.LengthSq();
    if (d2 >= r * r) return false;
    float dist = std::sqrt(d2);
    m.normal = dist > 1e-8f ? d * (1.0f / dist) : Vec2{0, 1};  // coincident centres: arbitrary but deterministic
    m.penetration = r - dist;
    m.point = pa + m.normal * ra;
    return true;
}

inline bool BoxBox(Vec2 pa, Vec2 ha, Vec2 pb, Vec2 hb, Manifold& m) {
    if (!collision_detail::ValidBox(pa, ha) || !collision_detail::ValidBox(pb, hb)) return false;
    Vec2 d = pb - pa;
    float ox = ha.x + hb.x - std::fabs(d.x), oy = ha.y + hb.y - std::fabs(d.y);
    if (ox <= 0 || oy <= 0) return false;
    if (ox < oy) { m.normal = {d.x < 0 ? -1.0f : 1.0f, 0}; m.penetration = ox; }
    else { m.normal = {0, d.y < 0 ? -1.0f : 1.0f}; m.penetration = oy; }
    m.point = pa + d * 0.5f;
    return true;
}

// A = circle, B = box. Normal points circle -> box.
inline bool CircleBox(Vec2 pc, float r, Vec2 pb, Vec2 hb, Manifold& m) {
    if (!collision_detail::ValidCircle(pc, r) || !collision_detail::ValidBox(pb, hb)) return false;
    Vec2 d = pc - pb;
    Vec2 closest{std::max(-hb.x, std::min(hb.x, d.x)), std::max(-hb.y, std::min(hb.y, d.y))};
    Vec2 diff = d - closest;
    float d2 = diff.LengthSq();
    if (d2 > r * r || (d2 == r * r && d2 > 0)) return false;
    if (d2 > 1e-12f) {  // centre outside the box
        float dist = std::sqrt(d2);
        m.normal = diff * (-1.0f / dist);  // circle -> box
        m.penetration = r - dist;
        m.point = pb + closest;
        return true;
    }
    // centre inside the box: push out through the nearest face
    float px = hb.x - std::fabs(d.x), py = hb.y - std::fabs(d.y);
    if (px < py) { m.normal = {d.x < 0 ? 1.0f : -1.0f, 0}; m.penetration = px + r; }
    else { m.normal = {0, d.y < 0 ? 1.0f : -1.0f}; m.penetration = py + r; }
    m.point = pc;
    return true;
}

// Generic dispatcher on shapes at positions pa/pb. Normal A -> B.
inline bool Collide(const Shape& a, Vec2 pa, const Shape& b, Vec2 pb, Manifold& m) {
    if (!a.Valid() || !b.Valid() || !collision_detail::Finite(pa) || !collision_detail::Finite(pb)) return false;
    if (a.type == ShapeType::Circle && b.type == ShapeType::Circle) return CircleCircle(pa, a.radius, pb, b.radius, m);
    if (a.type == ShapeType::Box && b.type == ShapeType::Box) return BoxBox(pa, a.half, pb, b.half, m);
    if (a.type == ShapeType::Circle) return CircleBox(pa, a.radius, pb, b.half, m);
    if (!CircleBox(pb, b.radius, pa, a.half, m)) return false;  // computed circle(B) -> box(A); flip to A -> B
    m.normal = -m.normal;
    return true;
}

}  // namespace ue::physics
