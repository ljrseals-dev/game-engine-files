#pragma once
// Deterministic 2D rigid-body world: semi-implicit Euler, spatial-hash broad phase, sequential-impulse solver with
// accumulated normal/friction impulses, restitution, positional correction, distance/pin constraints.
// No claim of full physical accuracy: no rotation, no continuous collision detection (fast bodies are capped by
// maxSpeed and expanded in the broad phase), no sleeping.
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <vector>
#include "core/types.hpp"
#include "physics/collision.hpp"
#include "physics/constraints.hpp"
#include "physics/spatial_hash.hpp"

namespace ue::physics {

struct PhysicsSettings {
    Vec2 gravity{0.0f, -9.81f};
    int velocityIterations = 10;
    int positionIterations = 3;
    int substeps = 1;               // Step(dt) is split into this many equal substeps
    float maxSpeed = 200.0f;        // per-axis-length clamp, bounds tunnelling
    float restitutionThreshold = 1.0f;  // closing speed below which bounces are suppressed (resting contact)
    float penetrationSlop = 0.005f;
    float correctionFraction = 0.8f;
    float cellSize = 2.0f;

    core::Status Validate() const {
        using core::Status; using core::ErrorCode;
        if (!std::isfinite(gravity.x) || !std::isfinite(gravity.y)) return Status(ErrorCode::InvalidArgument, "gravity must be finite");
        if (velocityIterations < 1 || velocityIterations > 100) return Status(ErrorCode::OutOfRange, "velocityIterations must be in [1,100]");
        if (positionIterations < 0 || positionIterations > 100) return Status(ErrorCode::OutOfRange, "positionIterations must be in [0,100]");
        if (substeps < 1 || substeps > 64) return Status(ErrorCode::OutOfRange, "substeps must be in [1,64]");
        if (!(maxSpeed > 0) || !std::isfinite(maxSpeed)) return Status(ErrorCode::OutOfRange, "maxSpeed must be > 0");
        if (!(cellSize >= 0.01f) || !std::isfinite(cellSize)) return Status(ErrorCode::OutOfRange, "cellSize must be >= 0.01");
        if (!(correctionFraction >= 0 && correctionFraction <= 1) || !(penetrationSlop >= 0)) return Status(ErrorCode::OutOfRange, "bad correction parameters");
        return Status::Ok();
    }
};

struct ContactEvent { BodyId a, b; Vec2 normal; float penetration; bool begin; };

struct PhysicsStats { size_t bodies = 0, pairs = 0, contacts = 0; };

class PhysicsWorld {
public:
    static constexpr size_t kMaxBodies = 100000;
    PhysicsSettings settings;
    std::function<void(const ContactEvent&)> onContact;  // called for begin events, in deterministic order

    core::Result<BodyId> AddBody(const BodyDesc& d) {
        core::Status v = d.Validate(); if (!v) return v;
        std::uint32_t idx;
        if (!free_.empty()) { idx = *free_.begin(); free_.erase(free_.begin()); }
        else { if (bodies_.size() >= kMaxBodies) return core::Result<BodyId>(core::ErrorCode::OutOfRange, "too many bodies"); idx = (std::uint32_t)bodies_.size(); bodies_.emplace_back(); }
        RigidBody& b = bodies_[idx];
        std::uint32_t gen = b.generation + 1; if (gen == 0) gen = 1;
        b = RigidBody{};
        b.position = d.position; b.velocity = d.isStatic() ? Vec2{} : d.velocity; b.shape = d.shape; b.mass = d.mass; b.invMass = d.isStatic() ? 0.0f : 1.0f / d.mass;
        b.restitution = d.restitution; b.friction = d.friction; b.gravityScale = d.gravityScale; b.linearDamping = d.linearDamping;
        b.layer = d.layer; b.mask = d.mask; b.alive = true; b.generation = gen;
        return BodyId{idx, gen};
    }
    // Also removes constraints that reference the body and forgets its contacts.
    bool RemoveBody(BodyId id) {
        RigidBody* b = Get(id); if (!b) return false;
        b->alive = false;
        free_.insert(id.index);
        for (auto it = distance_.begin(); it != distance_.end();) it = (it->second.a == id || it->second.b == id) ? distance_.erase(it) : std::next(it);
        for (auto it = pins_.begin(); it != pins_.end();) it = (it->second.body == id) ? pins_.erase(it) : std::next(it);
        for (auto it = prevContacts_.begin(); it != prevContacts_.end();) it = (it->first == id.index || it->second == id.index) ? prevContacts_.erase(it) : std::next(it);
        for (auto it = impulses_.begin(); it != impulses_.end();) it = (it->first.first == id.index || it->first.second == id.index) ? impulses_.erase(it) : std::next(it);
        return true;
    }
    RigidBody* Get(BodyId id) { return id.Valid() && id.index < bodies_.size() && bodies_[id.index].alive && bodies_[id.index].generation == id.generation ? &bodies_[id.index] : nullptr; }
    const RigidBody* Get(BodyId id) const { return const_cast<PhysicsWorld*>(this)->Get(id); }
    size_t BodyCount() const { size_t n = 0; for (auto& b : bodies_) n += b.alive; return n; }
    std::vector<BodyId> Bodies() const { std::vector<BodyId> r; for (size_t i = 0; i < bodies_.size(); ++i) if (bodies_[i].alive) r.push_back({(std::uint32_t)i, bodies_[i].generation}); return r; }

    bool ApplyForce(BodyId id, Vec2 f) { RigidBody* b = Get(id); if (!b || !Finite(f)) return false; b->force += f; return true; }
    // Instantaneous change of velocity: v += impulse / mass. Static bodies ignore impulses (returns true, no effect).
    bool ApplyImpulse(BodyId id, Vec2 impulse) { RigidBody* b = Get(id); if (!b || !Finite(impulse)) return false; b->velocity += impulse * b->invMass; return true; }
    bool SetPosition(BodyId id, Vec2 p) { RigidBody* b = Get(id); if (!b || !Finite(p)) return false; b->position = p; return true; }
    bool SetVelocity(BodyId id, Vec2 v) { RigidBody* b = Get(id); if (!b || !Finite(v) || b->isStatic()) return false; b->velocity = v; return true; }

    core::Result<ConstraintId> AddDistance(const DistanceConstraint& c) {
        if (!Get(c.a) || !Get(c.b) || c.a == c.b) return core::Result<ConstraintId>(core::ErrorCode::InvalidArgument, "constraint needs two distinct live bodies");
        if (!(c.restLength >= 0) || !std::isfinite(c.restLength) || !(c.bias > 0 && c.bias <= 1)) return core::Result<ConstraintId>(core::ErrorCode::OutOfRange, "bad distance constraint parameters");
        ConstraintId id{nextConstraint_++}; distance_[id.value] = c; return id;
    }
    core::Result<ConstraintId> AddPin(const PinConstraint& c) {
        if (!Get(c.body)) return core::Result<ConstraintId>(core::ErrorCode::InvalidArgument, "pin needs a live body");
        if (!Finite(c.anchor) || !(c.restLength >= 0) || !std::isfinite(c.restLength) || !(c.bias > 0 && c.bias <= 1)) return core::Result<ConstraintId>(core::ErrorCode::OutOfRange, "bad pin constraint parameters");
        ConstraintId id{nextConstraint_++}; pins_[id.value] = c; return id;
    }
    bool RemoveConstraint(ConstraintId id) { return distance_.erase(id.value) + pins_.erase(id.value) > 0; }
    size_t ConstraintCount() const { return distance_.size() + pins_.size(); }

    // Advances by dt (> 0, finite, <= 1 s). Returns false and does nothing for invalid dt/settings.
    bool Step(float dt) {
        if (!(dt > 0) || !std::isfinite(dt) || dt > 1.0f || !settings.Validate()) return false;
        float h = dt / (float)settings.substeps;
        for (int s = 0; s < settings.substeps; ++s) SubStep(h);
        ++steps_;
        return true;
    }

    const PhysicsStats& Stats() const { return stats_; }
    std::uint64_t StepCount() const { return steps_; }
    float TotalKineticEnergy() const { float e = 0; for (auto& b : bodies_) if (b.alive) e += b.KineticEnergy(); return e; }
    Vec2 TotalMomentum() const { Vec2 m; for (auto& b : bodies_) if (b.alive && !b.isStatic()) m += b.Momentum(); return m; }
    std::uint64_t Hash() const {
        core::Hasher h; h.Value(steps_);
        for (size_t i = 0; i < bodies_.size(); ++i) if (bodies_[i].alive) { h.Value((std::uint32_t)i); h.Value(bodies_[i].position); h.Value(bodies_[i].velocity); }
        return h.Digest();
    }
    // Bodies whose AABB overlaps the query box (ascending slot index). Uses current positions.
    std::vector<BodyId> QueryAABB(const AABB& box) const {
        std::vector<BodyId> r;
        for (size_t i = 0; i < bodies_.size(); ++i) if (bodies_[i].alive && bodies_[i].Bounds().Overlaps(box)) r.push_back({(std::uint32_t)i, bodies_[i].generation});
        return r;
    }

private:
    struct Contact { std::uint32_t a, b; Manifold m; float e, mu; float jn = 0, jt = 0; float bounceVel = 0; };
    static bool Finite(Vec2 v) { return std::isfinite(v.x) && std::isfinite(v.y); }

    void SubStep(float dt) {
        // 1. forces -> velocities (semi-implicit Euler). Pre-integration velocities are kept for restitution so the
        //    bounce does not "see" this step's gravity increment (which would add g*dt of speed to every bounce).
        pre_.assign(bodies_.size(), Vec2{});
        for (size_t i = 0; i < bodies_.size(); ++i) pre_[i] = bodies_[i].velocity;
        for (auto& b : bodies_) {
            if (!b.alive || b.isStatic()) { b.force = {}; continue; }
            b.velocity += (settings.gravity * b.gravityScale + b.force * b.invMass) * dt;
            if (b.linearDamping > 0) b.velocity = b.velocity * (1.0f / (1.0f + b.linearDamping * dt));
            float sp = b.velocity.Length(); if (sp > settings.maxSpeed) b.velocity = b.velocity * (settings.maxSpeed / sp);
            b.force = {};
        }
        // 2. broad phase over swept AABBs
        SpatialHash hash(settings.cellSize);
        for (size_t i = 0; i < bodies_.size(); ++i) {
            const RigidBody& b = bodies_[i]; if (!b.alive) continue;
            AABB box = b.Bounds(); Vec2 m = b.velocity * dt;
            box = box.Union(AABB{box.min + m, box.max + m});
            hash.Insert((std::uint32_t)i, box.Expanded(0.01f));
        }
        auto pairs = hash.Pairs();
        // 3. narrow phase (sorted pair order = deterministic contact order)
        contacts_.clear();
        for (auto& pr : pairs) {
            RigidBody &a = bodies_[pr.first], &b = bodies_[pr.second];
            if (a.isStatic() && b.isStatic()) continue;
            if (!ShouldCollide(a.layer, a.mask, b.layer, b.mask)) continue;
            Manifold m;
            if (!Collide(a.shape, a.position, b.shape, b.position, m)) continue;
            Contact c; c.a = pr.first; c.b = pr.second; c.m = m;
            c.e = std::max(a.restitution, b.restitution); c.mu = std::sqrt(a.friction * b.friction);
            float vn = (pre_[pr.second] - pre_[pr.first]).Dot(m.normal);  // < 0: approaching
            c.bounceVel = vn < -settings.restitutionThreshold ? -c.e * vn : 0.0f;
            if (c.bounceVel == 0.0f) {  // resting contact: warm start from last step's accumulated impulses
                auto it = impulses_.find({c.a, c.b});
                if (it != impulses_.end()) {
                    c.jn = it->second.first; c.jt = it->second.second;
                    Vec2 P = m.normal * c.jn + m.normal.Perp() * c.jt;
                    a.velocity -= P * a.invMass; b.velocity += P * b.invMass;
                }
            }
            contacts_.push_back(c);
        }
        stats_.bodies = BodyCount(); stats_.pairs = pairs.size(); stats_.contacts = contacts_.size();
        EmitEvents();
        // 4. velocity solver: constraints + contacts, accumulated impulses
        for (int it = 0; it < settings.velocityIterations; ++it) {
            for (auto& kv : distance_) SolveDistance(kv.second, dt);
            for (auto& kv : pins_) SolvePin(kv.second, dt);
            // alternate sweep direction: stacks converge much faster than with a fixed bottom-up order
            if (it % 2 == 0) for (size_t i = 0; i < contacts_.size(); ++i) SolveContact(contacts_[i]);
            else for (size_t i = contacts_.size(); i-- > 0;) SolveContact(contacts_[i]);
        }
        impulses_.clear();
        for (auto& c : contacts_) impulses_[{c.a, c.b}] = {c.jn, c.jt};
        // 5. integrate positions
        for (auto& b : bodies_) if (b.alive && !b.isStatic()) b.position += b.velocity * dt;
        // 6. positional correction against remaining penetration
        for (int it = 0; it < settings.positionIterations; ++it)
            for (auto& c : contacts_) {
                if (c.bounceVel > 0) continue;  // the bounce itself separates the bodies; correcting too would inject energy
                RigidBody &a = bodies_[c.a], &b = bodies_[c.b]; Manifold m;
                if (!Collide(a.shape, a.position, b.shape, b.position, m)) continue;
                float w = a.invMass + b.invMass; if (w <= 0) continue;
                float corr = std::max(m.penetration - settings.penetrationSlop, 0.0f) * settings.correctionFraction / w;
                a.position -= m.normal * (corr * a.invMass); b.position += m.normal * (corr * b.invMass);
            }
    }
    void SolveContact(Contact& c) {
        RigidBody &a = bodies_[c.a], &b = bodies_[c.b];
        float w = a.invMass + b.invMass; if (w <= 0) return;
        Vec2 n = c.m.normal, t = n.Perp();
        // normal
        float vn = (b.velocity - a.velocity).Dot(n);
        float dj = -(vn - c.bounceVel) / w;
        float jn0 = c.jn; c.jn = std::max(jn0 + dj, 0.0f); dj = c.jn - jn0;
        Vec2 P = n * dj; a.velocity -= P * a.invMass; b.velocity += P * b.invMass;
        // friction (Coulomb cone from the accumulated normal impulse)
        float vt = (b.velocity - a.velocity).Dot(t);
        float djt = -vt / w, maxF = c.mu * c.jn;
        float jt0 = c.jt; c.jt = std::min(std::max(jt0 + djt, -maxF), maxF); djt = c.jt - jt0;
        Vec2 Pt = t * djt; a.velocity -= Pt * a.invMass; b.velocity += Pt * b.invMass;
    }
    void SolveDistance(const DistanceConstraint& c, float dt) {
        RigidBody *a = Get(c.a), *b = Get(c.b); if (!a || !b) return;
        float w = a->invMass + b->invMass; if (w <= 0) return;
        Vec2 d = b->position - a->position; float len = d.Length(); if (len < 1e-8f) return;
        Vec2 n = d * (1.0f / len); float err = len - c.restLength;
        if (c.rope && err < 0) return;
        float vn = (b->velocity - a->velocity).Dot(n);
        float lambda = -(vn + c.bias / dt * err) / w;
        Vec2 P = n * lambda; a->velocity -= P * a->invMass; b->velocity += P * b->invMass;
    }
    void SolvePin(const PinConstraint& c, float dt) {
        RigidBody* b = Get(c.body); if (!b || b->invMass <= 0) return;
        Vec2 d = b->position - c.anchor; float len = d.Length();
        Vec2 n = len > 1e-8f ? d * (1.0f / len) : Vec2{0, 1}; float err = len - c.restLength;
        float vn = b->velocity.Dot(n);
        float lambda = -(vn + c.bias / dt * err) / b->invMass;
        b->velocity += n * (lambda * b->invMass);
    }
    void EmitEvents() {
        std::set<std::pair<std::uint32_t, std::uint32_t>> now;
        for (auto& c : contacts_) now.insert({c.a, c.b});
        if (onContact)
            for (auto& c : contacts_)
                if (!prevContacts_.count({c.a, c.b}))
                    onContact(ContactEvent{{c.a, bodies_[c.a].generation}, {c.b, bodies_[c.b].generation}, c.m.normal, c.m.penetration, true});
        prevContacts_ = std::move(now);
    }

    std::vector<RigidBody> bodies_;
    std::set<std::uint32_t> free_;
    std::map<std::uint32_t, DistanceConstraint> distance_;
    std::map<std::uint32_t, PinConstraint> pins_;
    std::vector<Contact> contacts_;
    std::vector<Vec2> pre_;
    std::set<std::pair<std::uint32_t, std::uint32_t>> prevContacts_;
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::pair<float, float>> impulses_;  // warm-start cache (ordered: deterministic)
    PhysicsStats stats_;
    std::uint32_t nextConstraint_ = 1;
    std::uint64_t steps_ = 0;
};

}  // namespace ue::physics
