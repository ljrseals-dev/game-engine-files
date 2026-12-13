#pragma once
// eng::World integration: PhysicsWorldComponent owns a physics::PhysicsWorld and steps it every fixed tick;
// RigidBodyComponent mirrors one body into its actor's transform and draws it.
#include <memory>
#include "eng/components.hpp"
#include "physics/physics_world.hpp"

namespace ue::physics {

class PhysicsWorldComponent : public eng::Component {
public:
    std::shared_ptr<PhysicsWorld> world = std::make_shared<PhysicsWorld>();
    PhysicsWorldComponent() { tickGroup = eng::TickGroup::Physics; }
    void Tick(float dt) override { world->Step(dt); }
    std::uint64_t StateHash() const override { return world->Hash(); }
};

class RigidBodyComponent : public eng::Component {
public:
    BodyDesc desc;                      // position is taken from the actor at BeginPlay
    eng::Color color = eng::col::Coral();
    bool contact = false;               // true during steps in which a begin-contact involved this body
    BodyId id;

    RigidBodyComponent() { tickGroup = eng::TickGroup::PostPhysics; }
    void BeginPlay() override { TryAttach(); }
    void EndPlay() override {
        if (auto w = world_.lock()) w->RemoveBody(id);
        id = BodyId{};
    }
    void Tick(float) override {
        if (!Attached()) TryAttach();
        if (auto w = world_.lock()) {
            if (const RigidBody* b = w->Get(id)) { auto& p = GetOwner()->transform.position; p.x = b->position.x; p.y = b->position.y; }
        }
    }
    bool Attached() const { return !world_.expired() && id.Valid(); }
    std::shared_ptr<PhysicsWorld> World() const { return world_.lock(); }
    const RigidBody* Body() const { auto w = world_.lock(); return w ? w->Get(id) : nullptr; }

    void Draw(eng::Canvas& cv, const eng::View& v) override {
        const RigidBody* b = Body(); if (!b) return;
        float sx = v.SX(b->position.x), sy = v.SY(b->position.y);
        if (b->shape.type == ShapeType::Circle) {
            cv.FillCircle(sx, sy, b->shape.radius * v.ppu, b->isStatic() ? eng::col::Dim() : color);
            cv.RingCircle(sx, sy, b->shape.radius * v.ppu, 1.5f, eng::col::Bg(), 0.5f);
        } else {
            int x = (int)std::lround(sx - b->shape.half.x * v.ppu), y = (int)std::lround(sy - b->shape.half.y * v.ppu);
            int w = std::max(1, (int)std::lround(2 * b->shape.half.x * v.ppu)), h = std::max(1, (int)std::lround(2 * b->shape.half.y * v.ppu));
            cv.FillRect(x, y, w, h, b->isStatic() ? eng::col::Dim() : eng::Mix(color, eng::col::Gold(), 0.5f), b->isStatic() ? 0.6f : 1.0f);
            cv.StrokeRect(x, y, w, h, eng::col::Bg(), 0.5f);
        }
    }
    std::uint64_t StateHash() const override {
        core::Hasher h; if (const RigidBody* b = Body()) { h.Value(b->position); h.Value(b->velocity); } return h.Digest();
    }

private:
    void TryAttach() {
        if (!GetOwner() || !GetOwner()->GetWorld()) return;
        for (eng::Actor* a : GetOwner()->GetWorld()->Actors())
            if (auto* pw = a->GetComponent<PhysicsWorldComponent>()) {
                BodyDesc d = desc; d.position = {GetOwner()->transform.position.x, GetOwner()->transform.position.y};
                auto r = pw->world->AddBody(d);
                if (r) { id = r.value(); world_ = pw->world; }
                return;
            }
    }
    std::weak_ptr<PhysicsWorld> world_;
};

}  // namespace ue::physics
