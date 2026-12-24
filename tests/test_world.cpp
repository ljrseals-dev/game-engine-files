// World / Actor / Component: identity, lifetime, deferred structural change, iteration safety, hierarchy.
#include <limits>
#include <string>
#include <vector>
#include "test_util.hpp"
#include "eng/eng.hpp"
using namespace eng;

static std::vector<std::string> g_log;
struct Probe : Component {
    std::string tag;
    explicit Probe(std::string t = "p") : tag(std::move(t)) {}
    void BeginPlay() override { g_log.push_back(tag + ":begin"); }
    void Tick(float) override { g_log.push_back(tag + ":tick"); }
    void EndPlay() override { g_log.push_back(tag + ":end"); }
};
struct SpawnOnEnd : Component {  // spawns a replacement while being destroyed
    void EndPlay() override { if (GetOwner()->name == "mortal") GetOwner()->GetWorld()->Spawn("heir").AddComponent<Probe>("heir"); }
};
struct KillAll : Component {  // destroys every actor while the world iterates
    void Tick(float) override { for (Actor* a : GetOwner()->GetWorld()->Actors()) a->Destroy(); }
};
struct SpawnMany : Component {
    int n = 0;
    void Tick(float) override { if (n++ < 3) for (int i = 0; i < 5; ++i) GetOwner()->GetWorld()->Spawn("kid" + std::to_string(n) + "_" + std::to_string(i)); }
};
struct Reenter : Component { bool refused = false; void Tick(float) override { auto* w = GetOwner()->GetWorld(); auto f = w->Frame(); w->Step(); refused = w->Frame() == f && !w->Clear(); } };

int main() {
    // Stable identity: strictly increasing, never reused, 0 invalid
    {
        World w;
        Actor& a = w.Spawn("A"); Actor& b = w.Spawn("B");
        ActorId ia = a.Id(), ib = b.Id();
        CHECK(ia != kInvalidActor && ib == ia + 1);
        CHECK(w.FindById(ia) == &a && w.FindById(ib) == &b && w.FindById(kInvalidActor) == nullptr && w.FindById(999) == nullptr);
        CHECK(w.IsAlive(ia) && !w.IsAlive(999));
        CHECK(w.Destroy(ia) && !w.IsAlive(ia) && w.FindById(ia) == nullptr && w.Find("A") == nullptr);  // pending kill is already invisible
        CHECK(!w.Destroy(12345) && !w.Destroy(kInvalidActor));
        w.Step();
        CHECK(w.ActorCount() == 1 && !w.IsAlive(ia));
        Actor& c = w.Spawn("A");  // same name, new identity
        CHECK(c.Id() > ib && !w.IsAlive(ia) && w.IsAlive(c.Id()));
        auto all = w.Actors(); CHECK(all.size() == 2 && all[0]->Id() < all[1]->Id());
    }
    // Component creation, ownership and lookup
    {
        World w; Actor& a = w.Spawn("A");
        auto& p1 = a.AddComponent<Probe>("one"); auto& p2 = a.AddComponent<Probe>("two"); a.AddComponent<BallComponent>();
        CHECK(a.ComponentCount() == 3 && p1.GetOwner() == &a && p2.GetOwner() == &a);
        CHECK(a.GetComponents<Probe>().size() == 2 && a.GetComponents<Probe>()[0] == &p1 && a.GetComponents<TailComponent>().empty());
        auto cs = a.Components(); CHECK(cs.size() == 3 && cs[0] == &p1 && cs[1] == &p2);
        CHECK(a.GetWorld() == &w);
    }
    // Component detachment refuses traversal mutation and balances lifecycle callbacks.
    {
        g_log.clear();
        World w; Actor& a = w.Spawn("detach");
        a.AddComponent<Probe>("first");
        a.AddComponent<Probe>("second");
        w.Step(); g_log.clear();
        CHECK(a.RemoveComponent<Probe>());
        CHECK(a.ComponentCount() == 1);
        CHECK((g_log == std::vector<std::string>{"first:end"}));
        CHECK(a.RemoveComponent<Probe>());
        CHECK(a.ComponentCount() == 0);
        CHECK((g_log == std::vector<std::string>{"first:end", "second:end"}));
        CHECK(!a.RemoveComponent<Probe>());

        Actor& fresh = w.Spawn("remove-before-begin");
        fresh.AddComponent<Probe>("never-begun");
        CHECK(fresh.RemoveComponent<Probe>());
        CHECK(fresh.ComponentCount() == 0);

        bool removedDuringTick = true;
        struct RemoveDuringTick : Component {
            bool* result;
            explicit RemoveDuringTick(bool* out) : result(out) {}
            void Tick(float) override { *result = GetOwner()->RemoveComponent<Probe>(); }
        };
        Actor& guarded = w.Spawn("guarded");
        guarded.AddComponent<RemoveDuringTick>(&removedDuringTick);
        guarded.AddComponent<Probe>("guarded-probe");
        w.Step();
        CHECK(!removedDuringTick && guarded.ComponentCount() == 2);
    }
    // Reparenting preserves world-space position, rotation and scale across hierarchy changes.
    {
        World w;
        Actor& oldParent = w.Spawn("old-parent", {4, -2, 1});
        oldParent.transform.rotation = pa::Quat::FromAxisAngle({0, 0, 1}, 0.35f);
        oldParent.transform.scale = {2, 2, 2};
        Actor& newParent = w.Spawn("new-parent", {-3, 5, 0});
        newParent.transform.rotation = pa::Quat::FromAxisAngle({0, 0, 1}, -0.6f);
        newParent.transform.scale = {0.5f, 1.5f, 0.75f};
        Actor& child = w.Spawn("preserved-child", {1, 2, 3});
        child.transform.rotation = pa::Quat::FromAxisAngle({0, 1, 0}, 0.2f);
        child.transform.scale = {1.5f, 0.75f, 2.0f};
        CHECK(w.SetParent(child.Id(), oldParent.Id()));
        const Transform before = w.WorldTransform(child);
        CHECK(w.SetParentKeepWorld(child.Id(), newParent.Id()));
        const Transform after = w.WorldTransform(child);
        CHECK(child.Parent() == newParent.Id());
        CHECK((after.position - before.position).Length() < 1e-4f);
        CHECK((after.scale - before.scale).Length() < 1e-4f);
        CHECK(std::fabs(std::fabs(after.rotation.Dot(before.rotation)) - 1.0f) < 1e-4f);
        CHECK(w.SetParentKeepWorld(child.Id(), kInvalidActor));
        const Transform detached = w.WorldTransform(child);
        CHECK(child.Parent() == kInvalidActor);
        CHECK((detached.position - before.position).Length() < 1e-4f);
        CHECK((detached.scale - before.scale).Length() < 1e-4f);
        CHECK(std::fabs(std::fabs(detached.rotation.Dot(before.rotation)) - 1.0f) < 1e-4f);

        Actor& singular = w.Spawn("singular-parent");
        singular.transform.scale = {1, 0, 1};
        const ActorId originalParent = child.Parent();
        const Transform originalLocal = child.transform;
        CHECK(!w.SetParentKeepWorld(child.Id(), singular.Id()));
        CHECK(child.Parent() == originalParent);
        CHECK((child.transform.position - originalLocal.position).Length() == 0.0f);
        CHECK(!w.SetParentKeepWorld(child.Id(), 999999));
        CHECK(!w.SetParentKeepWorld(child.Id(), child.Id()));
        Actor& nonfinite = w.Spawn("nonfinite-parent");
        nonfinite.transform.position.x = std::numeric_limits<float>::infinity();
        const Transform beforeInvalid = child.transform;
        CHECK(!w.SetParentKeepWorld(child.Id(), nonfinite.Id()));
        CHECK(child.Parent() == originalParent);
        CHECK((child.transform.position - beforeInvalid.position).Length() == 0.0f);
    }
    // Lifecycle: BeginPlay lazily, once; EndPlay once; world destruction ends begun components only
    {
        g_log.clear();
        {
            World w; w.Spawn("A").AddComponent<Probe>("a"); w.Spawn("B").AddComponent<Probe>("b");
            CHECK(g_log.empty());
            w.Step(); w.Step();
            CHECK(std::count(g_log.begin(), g_log.end(), std::string("a:begin")) == 1 && std::count(g_log.begin(), g_log.end(), std::string("a:tick")) == 2);
            w.Spawn("C").AddComponent<Probe>("never-begun");
        }
        CHECK(std::count(g_log.begin(), g_log.end(), std::string("a:end")) == 1 && std::count(g_log.begin(), g_log.end(), std::string("b:end")) == 1);
        CHECK(std::count(g_log.begin(), g_log.end(), std::string("never-begun:end")) == 0);
    }
    // Deferred destruction: actor survives until end of step, siblings still tick, EndPlay after all ticks
    {
        g_log.clear();
        World w; Actor& a = w.Spawn("A"); a.AddComponent<Probe>("a"); w.Spawn("B").AddComponent<Probe>("b");
        w.Step(); g_log.clear();
        a.Destroy();
        CHECK(a.IsPendingKill() && w.ActorCount() == 2);
        w.Step();
        CHECK(std::count(g_log.begin(), g_log.end(), std::string("a:tick")) == 0 && g_log.back() == "a:end" && w.ActorCount() == 1);
    }
    // Iteration safety: destroying everything / spawning dozens from inside Tick never invalidates the loop
    {
        World w;
        for (int i = 0; i < 10; ++i) w.Spawn("x" + std::to_string(i)).AddComponent<Probe>("x");
        w.Spawn("killer").AddComponent<KillAll>();
        w.Step();
        CHECK(w.ActorCount() == 0);
        World s; s.Spawn("spawner").AddComponent<SpawnMany>();
        for (int i = 0; i < 6; ++i) s.Step();
        CHECK(s.ActorCount() == 1 + 15);
        // spawned actors begin on the NEXT step, not mid-iteration
        g_log.clear(); World t; t.Spawn("p").AddComponent<Probe>("p");
        struct SpawnProbe : Component { void Tick(float) override { if (!done) { done = true; GetOwner()->GetWorld()->Spawn("late").AddComponent<Probe>("late"); } } bool done = false; };
        t.Spawn("sp").AddComponent<SpawnProbe>(); t.Step();
        CHECK(std::count(g_log.begin(), g_log.end(), std::string("late:begin")) == 0 && t.Find("late") != nullptr);
        t.Step(); CHECK(std::count(g_log.begin(), g_log.end(), std::string("late:tick")) == 1);
    }
    // Spawning from EndPlay (used to invalidate the reap loop) is safe, in Step and in ~World
    {
        g_log.clear(); World w;
        w.Spawn("mortal").AddComponent<SpawnOnEnd>();
        w.Step(); w.Find("mortal")->Destroy(); w.Step();
        CHECK(w.Find("mortal") == nullptr && w.Find("heir") != nullptr && w.ActorCount() == 1);
        w.Step(); CHECK(std::count(g_log.begin(), g_log.end(), std::string("heir:tick")) == 1);
        { World d; d.Spawn("mortal").AddComponent<SpawnOnEnd>(); d.Step(); }  // ~World with EndPlay that spawns: no crash/leak (ASan)
        CHECK(true);
    }
    // Spawn+destroy inside the same step: vanishes without EndPlay (never began)
    {
        g_log.clear(); World w;
        struct Flash : Component { void Tick(float) override { auto& a = GetOwner()->GetWorld()->Spawn("flash"); a.AddComponent<Probe>("flash"); a.Destroy(); } };
        w.Spawn("f").AddComponent<Flash>(); w.Step();
        CHECK(w.Find("flash") == nullptr && w.ActorCount() == 1 && std::count(g_log.begin(), g_log.end(), std::string("flash:end")) == 0);
    }
    // Deterministic update order: spawn order inside a tick group, groups in order
    {
        g_log.clear(); World w;
        w.Spawn("A").AddComponent<Probe>("A"); auto& b = w.Spawn("B").AddComponent<Probe>("B"); b.tickGroup = TickGroup::PrePhysics;
        w.Spawn("C").AddComponent<Probe>("C"); w.Step(); g_log.erase(std::remove_if(g_log.begin(), g_log.end(), [](const std::string& s) { return s.find("tick") == std::string::npos; }), g_log.end());
        CHECK((g_log == std::vector<std::string>{"B:tick", "A:tick", "C:tick"}));
    }
    // Clear(): EndPlay everything, reset clock, keep ids unique; refused while stepping; re-entrant Step ignored
    {
        g_log.clear(); World w;
        w.Spawn("A").AddComponent<Probe>("a"); w.Step(); w.Step();
        ActorId old = w.Find("A")->Id();
        CHECK(w.Clear() && w.ActorCount() == 0 && w.Frame() == 0 && w.Time() == 0 && g_log.back() == "a:end");
        CHECK(!w.IsAlive(old) && w.Spawn("A").Id() > old);
        World r; auto& re = r.Spawn("r").AddComponent<Reenter>(); r.Step();
        CHECK(re.refused && r.Frame() == 1 && !r.IsStepping());
    }
    // Fixed timestep driver: junk input ignored, backlog capped, alpha
    {
        World w;
        CHECK(w.Tick(std::numeric_limits<float>::quiet_NaN()) == 0 && w.Tick(-1) == 0 && w.Tick(std::numeric_limits<float>::infinity()) == 0);
        CHECK(w.Tick(w.fixedDt) == 1);  // accumulator not poisoned by NaN
        w.Tick(w.fixedDt * 0.5f); CHECK(std::fabs(w.Alpha() - 0.5f) < 1e-3f);
        World z; z.fixedDt = 0; CHECK(z.Tick(1.0f) == 0);
        World m; m.maxSubSteps = 0; CHECK(m.Tick(1.0f) == 0);
        World big; big.maxSubSteps = 3; CHECK(big.Tick(100.0f) == 3 && big.Tick(0.0f) == 0);
    }
    // Exceptions inside Step leave the world usable
    {
        struct Boom : Component { void Tick(float) override { throw 1; } };
        World w; w.Spawn("b").AddComponent<Boom>();
        bool threw = false; try { w.Step(); } catch (int) { threw = true; }
        CHECK(threw && !w.IsStepping() && w.Clear());
    }
    // Hierarchy: parent links, cycle rejection, cascade destroy, world transform
    {
        World w;
        Actor& root = w.Spawn("root", {10, 0, 0}); Actor& mid = w.Spawn("mid", {1, 0, 0}); Actor& leaf = w.Spawn("leaf", {0, 2, 0});
        CHECK(w.SetParent(mid.Id(), root.Id()) && w.SetParent(leaf.Id(), mid.Id()));
        CHECK(!w.SetParent(root.Id(), leaf.Id()) && !w.SetParent(root.Id(), root.Id()) && !w.SetParent(root.Id(), 777) && !w.SetParent(777, root.Id()));
        CHECK(root.Parent() == kInvalidActor && leaf.Parent() == mid.Id());
        CHECK(w.Children(root.Id()).size() == 1 && w.Children(root.Id())[0] == &mid && w.Children(kInvalidActor).empty());
        Transform t = w.WorldTransform(leaf);
        CHECK(std::fabs(t.position.x - 11) < 1e-5f && std::fabs(t.position.y - 2) < 1e-5f);
        root.transform.rotation = pa::Quat::FromAxisAngle({0, 0, 1}, pa::kPi / 2); root.transform.scale = {2, 2, 2};
        Transform r = w.WorldTransform(mid);  // (1,0,0) scaled x2 then rotated 90deg about z -> (0,2,0), + (10,0,0)
        CHECK(std::fabs(r.position.x - 10) < 1e-4f && std::fabs(r.position.y - 2) < 1e-4f && std::fabs(r.scale.x - 2) < 1e-6f);
        CHECK(w.SetParent(leaf.Id(), kInvalidActor) && leaf.Parent() == kInvalidActor);
        w.SetParent(leaf.Id(), mid.Id());
        g_log.clear(); leaf.AddComponent<Probe>("leaf"); w.Step(); root.Destroy(); w.Step();
        CHECK(w.ActorCount() == 0 && g_log.back() == "leaf:end");  // children die with the parent, EndPlay called
        // destroying only a leaf keeps the rest
        World v; Actor& p = v.Spawn("p"); Actor& c = v.Spawn("c"); v.SetParent(c.Id(), p.Id()); c.Destroy(); v.Step(); CHECK(v.ActorCount() == 1);
    }
    // Destroy() from a component callback stops later components on that same actor immediately.
    {
        g_log.clear();
        struct DestroySelf : Component {
            void Tick(float) override { GetOwner()->Destroy(); }
        };
        World w; Actor& a = w.Spawn("self-destroy");
        a.AddComponent<DestroySelf>();
        a.AddComponent<Probe>("must-not-tick");
        w.Step();
        CHECK(w.ActorCount() == 0);
        CHECK(std::find(g_log.begin(), g_log.end(), std::string("must-not-tick:tick")) == g_log.end());
        CHECK(std::find(g_log.begin(), g_log.end(), std::string("must-not-tick:begin")) != g_log.end());
        CHECK(std::find(g_log.begin(), g_log.end(), std::string("must-not-tick:end")) != g_log.end());
    }
    // Destruction during BeginPlay prevents later components from entering their lifecycle.
    {
        g_log.clear();
        struct DestroyInBegin : Component { void BeginPlay() override { GetOwner()->Destroy(); } };
        World w; Actor& a = w.Spawn("begin-destroy");
        a.AddComponent<DestroyInBegin>();
        a.AddComponent<Probe>("after-begin-destroy");
        w.Step();
        CHECK(w.ActorCount() == 0);
        CHECK(std::find(g_log.begin(), g_log.end(), std::string("after-begin-destroy:begin")) == g_log.end());
    }
    // An actor destroyed before its first step never enters the component lifecycle.
    {
        g_log.clear(); World w;
        Actor& a = w.Spawn("never-started"); a.AddComponent<Probe>("never-started");
        a.Destroy(); w.Step();
        CHECK(w.ActorCount() == 0 && g_log.empty());
    }
    // Deep hierarchy propagation is not truncated at an arbitrary ancestor count.
    {
        World w; ActorId parent = kInvalidActor; constexpr int depth = 2048;
        for (int i = 0; i < depth; ++i) {
            Actor& a = w.Spawn("deep-" + std::to_string(i), {1, 0, 0});
            if (parent != kInvalidActor) CHECK(w.SetParent(a.Id(), parent));
            parent = a.Id();
        }
        Actor* leaf = w.FindById(parent); CHECK(leaf != nullptr);
        Transform world = w.WorldTransform(*leaf);
        CHECK(std::fabs(world.position.x - static_cast<float>(depth)) < 1e-3f);
        CHECK(w.Destroy(1)); w.Step();
        CHECK(w.ActorCount() == 0);
    }
    // Invalid fixed-step configuration cannot advance components.
    {
        World w; int ticks = 0;
        struct Count : Component { int* p; explicit Count(int* q):p(q){} void Tick(float) override { ++*p; } };
        w.fixedDt = std::numeric_limits<float>::infinity();
        w.Spawn("invalid-clock").AddComponent<Count>(&ticks);
        CHECK(w.Tick(1.0f) == 0 && ticks == 0);
    }
    return tu::Finish("world");
}
