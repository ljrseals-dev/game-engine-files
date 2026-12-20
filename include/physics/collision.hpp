#pragma once
// Narrow-phase collision tests. Manifold normal points from A to B; penetration is the overlap depth.
#include <algorithm>
#include <cmath>
#include <limits>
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


struct Ray2 {
    Vec2 origin;
    Vec2 direction;  // normalized internally; hit distance is measured in world units
};
struct RayHit2 {
    float distance = 0.0f;
    Vec2 point;
    Vec2 normal;
};

// Slab intersection against an axis-aligned box. A ray starting inside hits at distance zero.
inline bool RayAABB(const Ray2& ray, const core::AABB& box, RayHit2& hit,
                    float maxDistance = std::numeric_limits<float>::infinity()) {
    if (!collision_detail::Finite(ray.origin) || !collision_detail::Finite(ray.direction) ||
        !box.Valid() || !std::isfinite(box.min.x) || !std::isfinite(box.min.y) ||
        !std::isfinite(box.max.x) || !std::isfinite(box.max.y) ||
        std::isnan(maxDistance) || maxDistance < 0.0f) return false;
    const float length = ray.direction.Length();
    if (!(length > 1e-8f) || !std::isfinite(length)) return false;
    const Vec2 d = ray.direction * (1.0f / length);
    float enter = 0.0f, leave = maxDistance;
    Vec2 normal{};
    const float origins[2] = {ray.origin.x, ray.origin.y};
    const float dirs[2] = {d.x, d.y};
    const float mins[2] = {box.min.x, box.min.y};
    const float maxs[2] = {box.max.x, box.max.y};
    for (int axis = 0; axis < 2; ++axis) {
        if (std::fabs(dirs[axis]) <= 1e-8f) {
            if (origins[axis] < mins[axis] || origins[axis] > maxs[axis]) return false;
            continue;
        }
        float a = (mins[axis] - origins[axis]) / dirs[axis];
        float b = (maxs[axis] - origins[axis]) / dirs[axis];
        float sign = -1.0f;
        if (a > b) { std::swap(a, b); sign = 1.0f; }
        if (a > enter) {
            enter = a;
            normal = axis == 0 ? Vec2{sign, 0} : Vec2{0, sign};
        }
        leave = std::min(leave, b);
        if (leave < enter) return false;
    }
    if (enter > maxDistance) return false;
    hit.distance = enter;
    hit.point = ray.origin + d * enter;
    hit.normal = normal;
    return true;
}

// 2D sphere equivalent (circle), used by this translation-only physics backend.
inline bool RayCircle(const Ray2& ray, Vec2 center, float radius, RayHit2& hit,
                     float maxDistance = std::numeric_limits<float>::infinity()) {
    if (!collision_detail::ValidCircle(center, radius) || !collision_detail::Finite(ray.origin) ||
        !collision_detail::Finite(ray.direction) || std::isnan(maxDistance) || maxDistance < 0.0f) return false;
    const float length = ray.direction.Length();
    if (!(length > 1e-8f) || !std::isfinite(length)) return false;
    const Vec2 d = ray.direction * (1.0f / length);
    const Vec2 m = ray.origin - center;
    const float b = m.Dot(d), c = m.Dot(m) - radius * radius;
    if (c > 0.0f && b > 0.0f) return false;
    const float discriminant = b * b - c;
    if (discriminant < 0.0f) return false;
    const float distance = std::max(0.0f, -b - std::sqrt(discriminant));
    if (distance > maxDistance) return false;
    hit.distance = distance;
    hit.point = ray.origin + d * distance;
    hit.normal = (hit.point - center) * (1.0f / radius);
    return true;
}

}  // namespace ue::physics
