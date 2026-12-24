#pragma once
// Unreal-style runtime core: World > Actor > Component, fixed-timestep ticking in tick groups,
// deferred spawn/destroy, BeginPlay/EndPlay lifecycle. Pure C++17.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include "eng/canvas.hpp"
#include "pa/pa.hpp"

namespace eng {

class Actor;
class World;

// Stable actor identity: assigned by World::Spawn, strictly increasing, never reused within a World.
// 0 is the invalid id. Raw Actor* are valid only until the end of the step in which the actor is destroyed;
// keep an ActorId and call World::FindById() when a reference must survive across steps.
using ActorId = uint64_t;
constexpr ActorId kInvalidActor = 0;

enum class TickGroup : int { PrePhysics = 0, Physics = 1, PostPhysics = 2 };
constexpr int kTickGroupCount = 3;

struct Transform {
    pa::Vec3 position;
    pa::Quat rotation;
    pa::Vec3 scale{1, 1, 1};
};

class Component {
public:
    virtual ~Component() = default;
    virtual void BeginPlay() {}
    virtual void Tick(float /*fixedDt*/) {}
    virtual void EndPlay() {}
    virtual void Draw(Canvas& /*cv*/, const View& /*view*/) {}
    // Fingerprint of simulation-relevant internal state, used by determinism tests (0 = not implemented).
    virtual uint64_t StateHash() const { return 0; }

    Actor* GetOwner() const { return owner_; }
    TickGroup tickGroup = TickGroup::Physics;
    bool tickEnabled = true;

private:
    friend class Actor;
    friend class World;
    Actor* owner_ = nullptr;
    bool begun_ = false;
};

class Actor {
public:
    std::string name;
    Transform transform;
    int viewport = 0;  // which View this actor is drawn into

    World* GetWorld() const { return world_; }
    ActorId Id() const { return id_; }
    ActorId Parent() const { return parent_; }
    void Destroy() { pendingKill_ = true; }  // removed (EndPlay called) at the end of the current step
    bool IsPendingKill() const { return pendingKill_; }

    template <class T, class... Args>
    T& AddComponent(Args&&... args) {
        static_assert(std::is_base_of<Component, T>::value, "T must derive from eng::Component");
        auto c = std::make_unique<T>(std::forward<Args>(args)...);
        T& ref = *c;
        c->owner_ = this;
        comps_.push_back(std::move(c));
        return ref;
    }
    template <class T>
    T* GetComponent() const {
        for (auto& c : comps_) if (auto* t = dynamic_cast<T*>(c.get())) return t;
        return nullptr;
    }
    template <class T>
    std::vector<T*> GetComponents() const {
        std::vector<T*> r;
        for (auto& c : comps_) if (auto* t = dynamic_cast<T*>(c.get())) r.push_back(t);
        return r;
    }
    // Detach one owned component. Structural removal is refused during world traversal.
    // A component that began receives EndPlay exactly once before ownership is released.
    bool RemoveComponent(Component* component);
    template <class T>
    bool RemoveComponent() {
        for (auto& c : comps_)
            if (dynamic_cast<T*>(c.get())) return RemoveComponent(c.get());
        return false;
    }
    // Components in attach order (the actor owns them; pointers stay valid while the actor lives).
    std::vector<Component*> Components() const {
        std::vector<Component*> r;
        r.reserve(comps_.size());
        for (auto& c : comps_) r.push_back(c.get());
        return r;
    }
    size_t ComponentCount() const { return comps_.size(); }

private:
    friend class World;
    std::vector<std::unique_ptr<Component>> comps_;
    World* world_ = nullptr;
    ActorId id_ = kInvalidActor;
    ActorId parent_ = kInvalidActor;
    bool pendingKill_ = false;
};

class World {
public:
    float fixedDt = 1.0f / 60.0f;
    int maxSubSteps = 8;  // spiral-of-death guard

    World() = default;
    World(const World&) = delete;
    World& operator=(const World&) = delete;
    ~World() { EndEverything(); }

    // Ownership: the World owns every Actor; an Actor owns its Components. Structural changes made while the world
    // is stepping (Spawn, Destroy, Clear) are deferred to the end of the step, so iteration is always safe.
    Actor& Spawn(const std::string& name, pa::Vec3 pos = {}, int viewport = 0) {
        auto a = std::make_unique<Actor>();
        a->name = name; a->transform.position = pos; a->viewport = viewport; a->world_ = this; a->id_ = nextId_++;
        Actor& ref = *a;
        (ticking_ ? pending_ : actors_).push_back(std::move(a));  // safe to spawn from inside Tick/EndPlay
        return ref;
    }
    Actor* Find(const std::string& name) const {
        for (auto& a : actors_) if (a->name == name && !a->pendingKill_) return a.get();
        for (auto& a : pending_) if (a->name == name && !a->pendingKill_) return a.get();
        return nullptr;
    }
    // nullptr for kInvalidActor, unknown ids, destroyed actors and actors already marked for destruction.
    Actor* FindById(ActorId id) const {
        if (id == kInvalidActor) return nullptr;
        for (auto& a : actors_) if (a->id_ == id) return a->pendingKill_ ? nullptr : a.get();
        for (auto& a : pending_) if (a->id_ == id) return a->pendingKill_ ? nullptr : a.get();
        return nullptr;
    }
    bool IsAlive(ActorId id) const { return FindById(id) != nullptr; }
    // Marks the actor (and, at the end of the step, its descendants) for deferred destruction.
    bool Destroy(ActorId id) {
        Actor* a = FindById(id);
        if (!a) return false;
        a->Destroy();
        return true;
    }
    // Live actors in spawn order (== ascending id). Deterministic across runs.
    std::vector<Actor*> Actors() const {
        std::vector<Actor*> r;
        r.reserve(actors_.size() + pending_.size());
        for (auto& a : actors_) if (!a->pendingKill_) r.push_back(a.get());
        for (auto& a : pending_) if (!a->pendingKill_) r.push_back(a.get());
        return r;
    }

    // ---- hierarchy (grouping + cascade destroy + world transform query) ----
    // Actor::transform stores a local transform. WorldTransform() composes it with every ancestor.
    // Returns false on unknown ids, self-parenting or cycles.
    bool SetParent(ActorId child, ActorId parent) {
        Actor* c = FindById(child);
        if (!c) return false;
        if (parent != kInvalidActor) {
            if (!FindById(parent) || parent == child) return false;
            for (ActorId p = parent; p != kInvalidActor;) {  // walk up: child must not be an ancestor of parent
                if (p == child) return false;
                Actor* pa_ = FindById(p);
                p = pa_ ? pa_->parent_ : kInvalidActor;
            }
        }
        c->parent_ = parent;
        return true;
    }

    // Reparent while preserving the actor's composed world-space TRS transform.
    // A parent with a zero/non-finite scale cannot be inverted and is rejected without mutation.
    bool SetParentKeepWorld(ActorId child, ActorId parent) {
        Actor* c = FindById(child);
        if (!c) return false;
        Actor* p = nullptr;
        if (parent != kInvalidActor) {
            p = FindById(parent);
            if (!p || parent == child) return false;
            for (ActorId ancestor = parent; ancestor != kInvalidActor;) {
                if (ancestor == child) return false;
                Actor* current = FindById(ancestor);
                ancestor = current ? current->parent_ : kInvalidActor;
            }
        }

        const auto finiteVec = [](const pa::Vec3& v) {
            return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
        };
        const auto finiteQuat = [](const pa::Quat& q) {
            return std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(q.z) && std::isfinite(q.w);
        };
        const Transform world = WorldTransform(*c);
        if (!finiteVec(world.position) || !finiteVec(world.scale) || !finiteQuat(world.rotation)) return false;
        Transform local = world;
        if (p) {
            const Transform parentWorld = WorldTransform(*p);
            if (!finiteVec(parentWorld.position) || !finiteVec(parentWorld.scale) || !finiteQuat(parentWorld.rotation)) return false;
            const pa::Vec3 s = parentWorld.scale;
            const auto invertible = [](float v) { return std::isfinite(v) && std::fabs(v) > 1e-8f; };
            if (!invertible(s.x) || !invertible(s.y) || !invertible(s.z)) return false;
            const pa::Quat parentRotation = parentWorld.rotation.Normalized();
            local.position = parentRotation.Conjugate().Rotate(world.position - parentWorld.position);
            local.position = {local.position.x / s.x, local.position.y / s.y, local.position.z / s.z};
            local.rotation = (parentRotation.Conjugate() * world.rotation).Normalized();
            local.scale = {world.scale.x / s.x, world.scale.y / s.y, world.scale.z / s.z};
        }
        if (!finiteVec(local.position) || !finiteVec(local.scale) || !finiteQuat(local.rotation)) return false;
        c->parent_ = parent;
        c->transform = local;
        return true;
    }

    std::vector<Actor*> Children(ActorId parent) const {
        std::vector<Actor*> r;
        for (Actor* a : Actors()) if (a->parent_ == parent && parent != kInvalidActor) r.push_back(a);
        return r;
    }
    // Local transform composed with all ancestors (scale * rotate * translate).
    Transform WorldTransform(const Actor& a) const {
        Transform t = a.transform;
        // SetParent() enforces an acyclic graph, so valid deep hierarchies have no arbitrary depth limit.
        for (ActorId p = a.parent_; p != kInvalidActor;) {
            const Actor* pa_ = FindById(p);
            if (!pa_) break;
            const Transform& pt = pa_->transform;
            pa::Vec3 scaled{t.position.x * pt.scale.x, t.position.y * pt.scale.y, t.position.z * pt.scale.z};
            t.position = pt.position + pt.rotation.Rotate(scaled);
            t.rotation = (pt.rotation * t.rotation).Normalized();
            t.scale = {t.scale.x * pt.scale.x, t.scale.y * pt.scale.y, t.scale.z * pt.scale.z};
            p = pa_->parent_;
        }
        return t;
    }

    // Removes every actor immediately (EndPlay is called for begun components) and resets the clock.
    // Ids keep counting up, so stale ActorIds can never alias a new actor. Refused (false) while stepping.
    bool Clear() {
        if (ticking_) return false;
        EndEverything();
        actors_.clear(); pending_.clear();
        acc_ = 0; time_ = 0; frame_ = 0;
        return true;
    }

    // One fixed simulation step: BeginPlay new components, tick group by group, then flush spawns/destroys.
    // Re-entrant calls (Step from inside a component) are ignored.
    void Step() {
        if (ticking_) return;
        ticking_ = true;
        struct Reset { bool& f; ~Reset() { f = false; } } reset{ticking_};  // exception safety: never stay "stepping"
        for (size_t i = 0; i < actors_.size(); ++i)
            if (!actors_[i]->pendingKill_) BeginAll(*actors_[i]);
        for (int g = 0; g < kTickGroupCount; ++g)
            for (size_t i = 0; i < actors_.size(); ++i) {
                Actor& a = *actors_[i];
                if (a.pendingKill_) continue;
                for (size_t k = 0; k < a.comps_.size(); ++k) {
                    Component& c = *a.comps_[k];
                    if (a.pendingKill_) break;  // Destroy() takes effect for the remainder of this traversal.
                    if (c.tickEnabled && c.begun_ && (int)c.tickGroup == g) c.Tick(fixedDt);
                }
            }
        Reap();  // still "ticking": actors spawned from EndPlay are queued, never inserted mid-iteration
        time_ += fixedDt;
        ++frame_;
    }

    // Variable-rate driver: accumulates real time, runs whole fixed steps. Returns steps run.
    // Non-finite or negative dt is ignored; a backlog beyond maxSubSteps is dropped (no spiral of death).
    int Tick(float dt) {
        if (!(fixedDt > 0.0f) || !std::isfinite(fixedDt) || maxSubSteps < 1) return 0;
        if (std::isfinite(dt) && dt > 0) acc_ += dt;
        int n = 0;
        while (acc_ >= fixedDt - 1e-6f && n < maxSubSteps) { Step(); acc_ -= fixedDt; ++n; }
        if (acc_ >= fixedDt) acc_ = 0;  // hit the cap: drop the backlog instead of spiraling
        if (acc_ < 0) acc_ = 0;
        return n;
    }
    // Fraction of the next fixed step already accumulated, for render interpolation.
    float Alpha() const { return fixedDt > 0 ? std::min(1.0f, std::max(0.0f, acc_ / fixedDt)) : 0.0f; }

    void Draw(Canvas& cv, const std::vector<View>& views) const {
        for (size_t i = 0; i < views.size(); ++i) {
            const View& v = views[i];
            cv.ResetClip();
            cv.FillRect(v.x, v.y, v.w, v.h, v.bg);
            cv.SetClip({v.x, v.y, v.x + v.w, v.y + v.h});
            if (v.grid) DrawGrid(cv, v);
            for (auto& a : actors_)
                if (a->viewport == (int)i && !a->pendingKill_)
                    for (auto& c : a->comps_) c->Draw(cv, v);
            cv.ResetClip();
            cv.StrokeRect(v.x, v.y, v.w, v.h, col::Grid(), 0.25f);
        }
    }

    double Time() const { return time_; }
    uint64_t Frame() const { return frame_; }
    size_t ActorCount() const { return actors_.size(); }
    bool IsStepping() const { return ticking_; }

private:
    static void BeginAll(Actor& a) {
        for (size_t k = 0; k < a.comps_.size() && !a.pendingKill_; ++k) {
            Component& c = *a.comps_[k];
            if (!c.begun_) { c.begun_ = true; c.BeginPlay(); }
        }
    }
    static void EndAll(Actor& a) {
        for (auto& c : a.comps_) if (c->begun_) { c->begun_ = false; c->EndPlay(); }
    }
    void EndEverything() {
        ticking_ = true;  // spawns made from EndPlay are queued; they were never begun so need no EndPlay
        struct Reset { bool& f; ~Reset() { f = false; } } reset{ticking_};
        for (size_t i = 0; i < actors_.size(); ++i) EndAll(*actors_[i]);
        for (size_t i = 0; i < pending_.size(); ++i) EndAll(*pending_[i]);
    }
    // Cascade destroy to descendants, EndPlay dying actors, erase them, then admit queued spawns.
    void Reap() {
        for (bool changed = true; changed;) {  // fixpoint: killing a parent kills its children
            changed = false;
            for (size_t i = 0; i < actors_.size(); ++i) {
                Actor& a = *actors_[i];
                if (a.pendingKill_ || a.parent_ == kInvalidActor) continue;
                Actor* p = nullptr;
                for (auto& q : actors_) if (q->id_ == a.parent_) { p = q.get(); break; }
                if (!p) for (auto& q : pending_) if (q->id_ == a.parent_) { p = q.get(); break; }
                if (p && p->pendingKill_) { a.pendingKill_ = true; changed = true; }
            }
        }
        for (size_t i = 0; i < actors_.size(); ++i) if (actors_[i]->pendingKill_) EndAll(*actors_[i]);
        actors_.erase(std::remove_if(actors_.begin(), actors_.end(), [](const std::unique_ptr<Actor>& a) { return a->pendingKill_; }), actors_.end());
        // Queued spawns (from Tick or EndPlay). Ones destroyed before ever beginning vanish without EndPlay.
        for (auto& p : pending_) if (!p->pendingKill_) actors_.push_back(std::move(p));
        pending_.clear();
    }

    std::vector<std::unique_ptr<Actor>> actors_, pending_;
    float acc_ = 0;
    double time_ = 0;
    uint64_t frame_ = 0;
    ActorId nextId_ = 1;
    bool ticking_ = false;
};


inline bool Actor::RemoveComponent(Component* component) {
    if (!component || !world_ || world_->IsStepping()) return false;
    auto it = std::find_if(comps_.begin(), comps_.end(),
                           [component](const std::unique_ptr<Component>& owned) { return owned.get() == component; });
    if (it == comps_.end()) return false;
    std::unique_ptr<Component> detached = std::move(*it);
    comps_.erase(it);
    if (detached->begun_) {
        detached->begun_ = false;
        detached->EndPlay();
    }
    detached->owner_ = nullptr;
    return true;
}

}  // namespace eng
