// Physics: collision, gravity, restitution, friction, stability, constraints, layers, handles, reproducibility.
#include <cmath>
#include <random>
#include "test_util.hpp"
#include "physics/components.hpp"
#include "physics/physics_world.hpp"
using namespace ue::physics;

static BodyDesc Ball(Vec2 p, float r = 0.5f, float m = 1, float e = 0.5f) { BodyDesc d; d.position = p; d.shape = Shape::Circle(r); d.mass = m; d.restitution = e; return d; }
static BodyDesc Floor(float y = 0, float hx = 50) { BodyDesc d; d.position = {0, y - 1}; d.shape = Shape::Box(hx, 1); d.mass = 0; d.friction = 0.5f; d.restitution = 0; return d; }
static BodyDesc Crate(Vec2 p, float h = 0.5f) { BodyDesc d; d.position = p; d.shape = Shape::Box(h, h); d.mass = 1; d.restitution = 0; d.friction = 0.6f; return d; }
static constexpr float kDt = 1.0f / 120.0f;

int main() {
    // Narrow phase
    {
        Manifold m;
        // Narrow-phase entry points reject malformed geometry before arithmetic can create NaNs.
        CHECK(!CircleCircle({0, 0}, -1, {0, 0}, 1, m));
        CHECK(!CircleCircle({NAN, 0}, 1, {0, 0}, 1, m));
        CHECK(!BoxBox({0, 0}, {-1, 1}, {0, 0}, {1, 1}, m));
        CHECK(!BoxBox({0, 0}, {1, 1}, {INFINITY, 0}, {1, 1}, m));
        CHECK(!CircleBox({0, 0}, 0, {0, 0}, {1, 1}, m));
        CHECK(!CircleBox({0, 0}, 1, {0, 0}, {NAN, 1}, m));
        CHECK(!Collide(Shape::Circle(-1), {0, 0}, Shape::Box(1, 1), {0, 0}, m));
        CHECK(!Collide(Shape::Circle(1), {NAN, 0}, Shape::Circle(1), {0, 0}, m));
        CHECK(CircleCircle({0, 0}, 1, {1.5f, 0}, 1, m) && std::fabs(m.penetration - 0.5f) < 1e-6f && m.normal.x == 1);
        CHECK(!CircleCircle({0, 0}, 1, {2, 0}, 1, m) && !CircleCircle({0, 0}, 1, {3, 0}, 1, m));  // touching exactly: no contact
        CHECK(CircleCircle({0, 0}, 1, {0, 0}, 1, m) && m.normal.y == 1 && m.penetration == 2);   // coincident centres, deterministic normal
        CHECK(BoxBox({0, 0}, {1, 1}, {1.5f, 0.2f}, {1, 1}, m) && m.normal.x == 1 && std::fabs(m.penetration - 0.5f) < 1e-6f);
        CHECK(BoxBox({0, 0}, {1, 1}, {0.2f, -1.5f}, {1, 1}, m) && m.normal.y == -1);
        CHECK(!BoxBox({0, 0}, {1, 1}, {2, 0}, {1, 1}, m));
        CHECK(CircleBox({0, 1.4f}, 0.5f, {0, 0}, {1, 1}, m) && m.normal.y == -1 && std::fabs(m.penetration - 0.1f) < 1e-5f);  // circle above box: normal circle->box points down
        CHECK(!CircleBox({0, 1.6f}, 0.5f, {0, 0}, {1, 1}, m));
        CHECK(CircleBox({1.3f, 1.3f}, 0.5f, {0, 0}, {1, 1}, m) && m.normal.x < 0 && m.normal.y < 0 && std::fabs(m.normal.Length() - 1) < 1e-5f);  // corner
        CHECK(!CircleBox({1.5f, 1.5f}, 0.5f, {0, 0}, {1, 1}, m));  // corner distance 0.707 > r
        CHECK(CircleBox({0.9f, 0.1f}, 0.2f, {0, 0}, {1, 1}, m) && m.normal.x == -1 && m.penetration > 0.2f);  // centre inside: exit via nearest face
        Shape c = Shape::Circle(0.5f), b = Shape::Box(1, 1);
        Manifold m1, m2; bool r1 = Collide(c, {0, 1.4f}, b, {0, 0}, m1), r2 = Collide(b, {0, 0}, c, {0, 1.4f}, m2);
        CHECK(r1 && r2 && m1.normal.y == -1 && m2.normal.y == 1 && std::fabs(m1.penetration - m2.penetration) < 1e-6f);
        CHECK(ShouldCollide(1, 0xFF, 2, 0xFF) && !ShouldCollide(1, 0x1, 2, 0xFF) && !ShouldCollide(1, 0xFF, 2, 0x4) && !ShouldCollide(1, 0, 2, 0xFF));
        CHECK(Shape::Circle(1).Valid() && !Shape::Circle(0).Valid() && !Shape::Circle(NAN).Valid() && !Shape::Box(1, -1).Valid() && !Shape::Box(INFINITY, 1).Valid());
        CHECK(Shape::Box(1, 2).Area() == 8 && std::fabs(Shape::Circle(1).Area() - 3.14159f) < 1e-4f);
    }
    // Ray queries use world-space distances, handle inside origins, and reject malformed input.
    {
        RayHit2 hit;
        CHECK(RayAABB({{-3, 0}, {10, 0}}, {{-1, -1}, {1, 1}}, hit));
        CHECK_NEAR(hit.distance, 2.0f, 1e-6f);
        CHECK_NEAR(hit.point.x, -1.0f, 1e-6f);
        CHECK(hit.normal.x == -1.0f && hit.normal.y == 0.0f);
        CHECK(RayAABB({{0, 0}, {0, 1}}, {{-1, -1}, {1, 1}}, hit));
        CHECK(hit.distance == 0.0f);
        CHECK(!RayAABB({{-3, 2}, {1, 0}}, {{-1, -1}, {1, 1}}, hit));
        CHECK(!RayAABB({{-3, 0}, {0, 0}}, {{-1, -1}, {1, 1}}, hit));
        CHECK(!RayAABB({{-3, 0}, {1, 0}}, {{NAN, -1}, {1, 1}}, hit));
        CHECK(!RayAABB({{-3, 0}, {1, 0}}, {{-1, -1}, {1, 1}}, hit, 1.0f));
        CHECK(RayCircle({{-3, 0}, {5, 0}}, {0, 0}, 1.0f, hit));
        CHECK_NEAR(hit.distance, 2.0f, 1e-6f);
        CHECK_NEAR(hit.point.x, -1.0f, 1e-6f);
        CHECK(hit.normal.x == -1.0f);
        CHECK(RayCircle({{0, 0}, {1, 0}}, {0, 0}, 1.0f, hit) && hit.distance == 0.0f);
        CHECK(!RayCircle({{-3, 2}, {1, 0}}, {0, 0}, 1.0f, hit));
        CHECK(!RayCircle({{-3, 0}, {0, 0}}, {0, 0}, 1.0f, hit));
        CHECK(!RayCircle({{-3, 0}, {1, 0}}, {0, 0}, -1.0f, hit));
        Shape invalid; invalid.type = static_cast<ShapeType>(255);
        CHECK(!invalid.Valid());
    }
    // Spatial hash: equals brute force, deterministic, handles huge boxes and junk
    {
        std::mt19937 rng(5); std::uniform_real_distribution<float> U(-30, 30), S(0.2f, 2.5f);
        std::vector<ue::core::AABB> boxes; SpatialHash h(2.0f);
        for (int i = 0; i < 300; ++i) { ue::core::AABB b = ue::core::AABB::FromCenter({U(rng), U(rng)}, {S(rng), S(rng)}); boxes.push_back(b); h.Insert((std::uint32_t)i, b); }
        boxes.push_back({{-1000, -0.1f}, {1000, 0.1f}}); h.Insert(300, boxes.back());  // wall spanning thousands of cells
        auto pairs = h.Pairs(); std::vector<std::pair<std::uint32_t, std::uint32_t>> brute;
        for (size_t i = 0; i < boxes.size(); ++i) for (size_t j = i + 1; j < boxes.size(); ++j) if (boxes[i].Overlaps(boxes[j])) brute.emplace_back((std::uint32_t)i, (std::uint32_t)j);
        CHECK(pairs == brute && !pairs.empty());
        auto q = h.Query({{-1, -1}, {1, 1}}); bool ok = std::is_sorted(q.begin(), q.end()); for (auto id : q) ok = ok && boxes[id].Overlaps({{-1, -1}, {1, 1}}); CHECK(ok);
        CHECK(!h.Insert(9, {{NAN, 0}, {1, 1}}) && !h.Insert(9, {{1, 1}, {0, 0}}) && h.Size() == 301 && h.Query({{NAN, 0}, {1, 1}}).empty());
        CHECK(!h.Insert(0, boxes[0]) && h.Size() == 301);  // IDs are unique object identities
        h.SetCellSize(-5); CHECK(h.CellSize() == 2.0f && h.Size() == 0); h.Clear();
        SpatialHash far(1.0f); far.Insert(1, {{1e30f, 1e30f}, {1e30f, 1e30f}}); far.Insert(2, {{-1e30f, 0}, {-1e30f, 0}}); CHECK(far.Pairs().empty());
    }
    // Body validation and handles
    {
        PhysicsWorld w; BodyDesc d = Ball({0, 0});
        CHECK(w.AddBody(d).ok());
        BodyDesc bad = d; bad.position.x = NAN; CHECK(!w.AddBody(bad).ok());
        bad = d; bad.mass = -1; CHECK(!w.AddBody(bad).ok()); bad = d; bad.mass = 1e-9f; CHECK(!w.AddBody(bad).ok());
        bad = d; bad.restitution = 1.5f; CHECK(!w.AddBody(bad).ok()); bad = d; bad.friction = -1; CHECK(!w.AddBody(bad).ok());
        bad = d; bad.shape = Shape::Circle(-1); CHECK(!w.AddBody(bad).ok()); bad = d; bad.linearDamping = NAN; CHECK(!w.AddBody(bad).ok());
        bad = d; bad.velocity.y = INFINITY; CHECK(!w.AddBody(bad).ok());
        CHECK(w.BodyCount() == 1);
        BodyId a = w.AddBody(d).value(); CHECK(w.Get(a) != nullptr && w.BodyCount() == 2);
        CHECK(w.RemoveBody(a) && w.Get(a) == nullptr && !w.RemoveBody(a) && w.BodyCount() == 1);
        BodyId reuse = w.AddBody(d).value(); CHECK(reuse.index == a.index && reuse.generation != a.generation && w.Get(a) == nullptr && w.Get(reuse) != nullptr);  // stale id must not alias
        CHECK(w.Get(BodyId{}) == nullptr && w.Get(BodyId{999, 1}) == nullptr && !w.ApplyForce(a, {1, 1}) && !w.ApplyImpulse(a, {1, 1}) && !w.SetPosition(a, {0, 0}));
        CHECK(!w.ApplyImpulse(reuse, {NAN, 0}) && !w.SetVelocity(reuse, {INFINITY, 0}) && !w.SetPosition(reuse, {NAN, 0}));
        CHECK(!w.Step(0) && !w.Step(-1) && !w.Step(NAN) && !w.Step(5.0f) && w.StepCount() == 0 && w.Step(kDt) && w.StepCount() == 1);
        w.settings.substeps = 0; CHECK(!w.Step(kDt)); w.settings.substeps = 1; w.settings.velocityIterations = 0; CHECK(!w.Step(kDt)); w.settings.velocityIterations = 10;
        BodyDesc st = d; st.mass = 0; st.velocity = {5, 5}; BodyId s = w.AddBody(st).value(); CHECK(w.Get(s)->isStatic() && w.Get(s)->velocity.x == 0 && w.ApplyImpulse(s, {10, 0}) && w.Get(s)->velocity.x == 0 && !w.SetVelocity(s, {1, 1}));
        CHECK(w.Bodies().size() == w.BodyCount());
    }
    // Gravity: exact semi-implicit Euler closed form y = y0 + g*dt^2*n(n+1)/2
    {
        PhysicsWorld w; w.settings.gravity = {0, -10}; BodyId id = w.AddBody(Ball({0, 100})).value();
        const int n = 120; for (int i = 0; i < n; ++i) w.Step(kDt);
        double expect = 100 + -10.0 * (double)kDt * kDt * n * (n + 1) / 2.0;
        CHECK_NEAR(w.Get(id)->position.y, expect, 2e-3); CHECK_NEAR(w.Get(id)->velocity.y, -10.0 * n * kDt, 1e-3);
        PhysicsWorld z; z.settings.gravity = {0, -10}; BodyDesc g0 = Ball({0, 0}); g0.gravityScale = 0; BodyId f = z.AddBody(g0).value(); for (int i = 0; i < 60; ++i) { z.Step(kDt); } CHECK(z.Get(f)->position.y == 0);
        // linear damping slows motion exponentially-ish; force accumulates once per step
        PhysicsWorld dmp; dmp.settings.gravity = {}; BodyDesc dd = Ball({0, 0}); dd.velocity = {10, 0}; dd.linearDamping = 2; BodyId di = dmp.AddBody(dd).value();
        for (int i = 0; i < 120; ++i) { dmp.Step(kDt); } CHECK(dmp.Get(di)->velocity.x < 10 * std::exp(-2.0f) * 1.1f && dmp.Get(di)->velocity.x > 10 * std::exp(-2.0f) * 0.9f);
        PhysicsWorld fo; fo.settings.gravity = {}; BodyId fi = fo.AddBody(Ball({0, 0}, 0.5f, 2)).value(); fo.ApplyForce(fi, {4, 0}); fo.Step(0.5f); fo.Step(0.5f);
        CHECK_NEAR(fo.Get(fi)->velocity.x, 1.0, 1e-5);  // force applied for exactly one step: a = 2, dt = .5 -> v = 1
    }
    // Impulses: v += J / m ; momentum conserved in a zero-gravity elastic head-on collision of equal masses
    {
        PhysicsWorld w; w.settings.gravity = {}; BodyId a = w.AddBody(Ball({0, 0}, 0.5f, 2)).value(); w.ApplyImpulse(a, {6, 0}); CHECK_NEAR(w.Get(a)->velocity.x, 3, 1e-6);
        PhysicsWorld e; e.settings.gravity = {};
        BodyDesc l = Ball({-3, 0}, 0.5f, 1, 1.0f); l.velocity = {4, 0}; l.friction = 0; BodyDesc r = Ball({3, 0}, 0.5f, 1, 1.0f); r.velocity = {-2, 0}; r.friction = 0;
        BodyId il = e.AddBody(l).value(), ir = e.AddBody(r).value(); Vec2 p0 = e.TotalMomentum(); float ke0 = e.TotalKineticEnergy();
        for (int i = 0; i < 400; ++i) e.Step(kDt);
        CHECK_NEAR(e.Get(il)->velocity.x, -2, 0.05); CHECK_NEAR(e.Get(ir)->velocity.x, 4, 0.05);
        CHECK_NEAR(e.TotalMomentum().x, p0.x, 1e-3); CHECK_NEAR(e.TotalKineticEnergy(), ke0, ke0 * 0.01);
        // perfectly inelastic: both end with the common velocity
        PhysicsWorld ie; ie.settings.gravity = {}; l.restitution = 0; r.restitution = 0; BodyId a2 = ie.AddBody(l).value(), b2 = ie.AddBody(r).value();
        for (int i = 0; i < 400; ++i) { ie.Step(kDt); } CHECK_NEAR(ie.Get(a2)->velocity.x, 1, 0.05); CHECK_NEAR(ie.Get(b2)->velocity.x, 1, 0.05);
        // heavy vs light: light bounces off nearly-static heavy body with ~2*v
        PhysicsWorld hv; hv.settings.gravity = {}; BodyDesc H = Ball({0, 0}, 1, 1000, 1); H.friction = 0; BodyDesc L = Ball({5, 0}, 0.25f, 1, 1); L.velocity = {-3, 0}; L.friction = 0;
        hv.AddBody(H); BodyId li = hv.AddBody(L).value(); for (int i = 0; i < 400; ++i) { hv.Step(kDt); } CHECK(hv.Get(li)->velocity.x > 2.9f);
    }
    // Restitution: rebound speed = e * impact speed; e=0 stays put; never gains energy
    {
        auto drop = [](float e) {
            PhysicsWorld w; w.AddBody(Floor()); BodyDesc b = Ball({0, 5}, 0.5f, 1, e); b.friction = 0; BodyId id = w.AddBody(b).value();
            float maxUp = 0, impact = 0, prevVy = 0; bool bounced = false;
            for (int i = 0; i < 720 && !bounced; ++i) { w.Step(kDt); float vy = w.Get(id)->velocity.y; if (prevVy < -1 && vy > prevVy + 0.5f) { impact = -prevVy; maxUp = vy; bounced = true; } prevVy = vy; }
            return std::make_pair(impact, maxUp);
        };
        auto e8 = drop(0.8f); CHECK(e8.first > 8 && std::fabs(e8.second / e8.first - 0.8f) < 0.05f);
        auto e5 = drop(0.5f); CHECK(std::fabs(e5.second / e5.first - 0.5f) < 0.05f);
        auto e0 = drop(0.0f); CHECK(e0.second < 0.2f * std::max(e0.first, 1.0f) || e0.first == 0);
        PhysicsWorld w; w.AddBody(Floor()); BodyDesc b = Ball({0, 4}, 0.5f, 1, 1.0f); b.friction = 0; BodyId id = w.AddBody(b).value();
        float e0v = w.TotalKineticEnergy() + 9.81f * (w.Get(id)->position.y), worst = 0; for (int i = 0; i < 1200; ++i) { w.Step(kDt); worst = std::max(worst, w.TotalKineticEnergy() + 9.81f * w.Get(id)->position.y - e0v); }
        CHECK(worst < 0.5f);  // bounded energy drift for e = 1
        // max(restitution) rule: bouncy ball on dead floor still bounces
        PhysicsWorld m; BodyDesc fl = Floor(); fl.restitution = 0; m.AddBody(fl); BodyDesc bb = Ball({0, 3}, 0.5f, 1, 0.9f); bb.friction = 0; BodyId mi = m.AddBody(bb).value();
        float apex = 0; bool hit = false; for (int i = 0; i < 600; ++i) { m.Step(kDt); if (m.Get(mi)->velocity.y > 0) hit = true; if (hit) apex = std::max(apex, m.Get(mi)->position.y); } CHECK(hit && apex > 1.5f);
    }
    // Friction: sliding box decelerates at mu*g and stops; frictionless keeps speed
    {
        auto slide = [](float mu) {
            PhysicsWorld w; BodyDesc f = Floor(); f.friction = mu; w.AddBody(f); BodyDesc c = Crate({0, 0.5f}); c.friction = mu; c.velocity = {5, 0}; BodyId id = w.AddBody(c).value();
            for (int i = 0; i < 60; ++i) w.Step(kDt);  // 0.5 s
            return w.Get(id)->velocity.x;
        };
        CHECK_NEAR(slide(0.5f), 5 - 0.5f * 9.81f * 0.5f, 0.15); CHECK_NEAR(slide(0.0f), 5, 0.02);
        PhysicsWorld w; w.AddBody(Floor()); BodyDesc c = Crate({0, 0.5f}); c.velocity = {3, 0}; BodyId id = w.AddBody(c).value(); for (int i = 0; i < 600; ++i) w.Step(kDt);
        CHECK(std::fabs(w.Get(id)->velocity.x) < 0.01f);
    }
    // Stability: a 6-crate tower stays put; a pile of circles in a bin stays inside, finite and settles
    {
        PhysicsWorld w; w.AddBody(Floor()); std::vector<BodyId> tower;
        for (int i = 0; i < 6; ++i) tower.push_back(w.AddBody(Crate({0, 0.5f + i * 1.0f})).value());
        for (int i = 0; i < 1200; ++i) w.Step(kDt);
        float drift = 0, speed = 0; for (int i = 0; i < 6; ++i) { drift = std::max(drift, std::fabs(w.Get(tower[(size_t)i])->position.y - (0.5f + i))); drift = std::max(drift, std::fabs(w.Get(tower[(size_t)i])->position.x)); speed = std::max(speed, w.Get(tower[(size_t)i])->velocity.Length()); }
        CHECK(drift < 0.06f && speed < 0.05f);
        PhysicsWorld bin; bin.AddBody(Floor(0, 6));
        BodyDesc wl = Floor(); wl.position = {-6.5f, 5}; wl.shape = Shape::Box(0.5f, 6); bin.AddBody(wl); wl.position.x = 6.5f; bin.AddBody(wl);
        std::vector<BodyId> balls; for (int i = 0; i < 60; ++i) balls.push_back(bin.AddBody(Ball({-4.0f + (i % 8) * 1.1f, 1 + (i / 8) * 1.1f}, 0.45f, 1, 0.2f)).value());
        for (int i = 0; i < 1800; ++i) bin.Step(kDt);
        bool inside = true, fin = true; for (auto id : balls) { auto p = bin.Get(id)->position; fin = fin && std::isfinite(p.x) && std::isfinite(p.y); inside = inside && p.x > -6 && p.x < 6 && p.y > -0.2f && p.y < 12; }
        CHECK(fin && inside && bin.TotalKineticEnergy() < 5.0f && bin.Stats().contacts > 20);
        // heavy-on-light mass ratio 100:1 does not explode
        PhysicsWorld r; r.AddBody(Floor()); BodyId lo = r.AddBody(Crate({0, 0.5f})).value(); BodyDesc hv = Crate({0, 1.5f}); hv.mass = 100; BodyId hi = r.AddBody(hv).value();
        for (int i = 0; i < 1200; ++i) { r.Step(kDt); } CHECK(std::isfinite(r.Get(hi)->position.y) && r.Get(hi)->position.y > 1.2f && r.Get(lo)->position.y > 0.3f && r.Get(hi)->velocity.Length() < 0.1f);
        // dropped from very high: speed cap holds
        PhysicsWorld fall; fall.settings.maxSpeed = 30; BodyId fb = fall.AddBody(Ball({0, 1e5f})).value(); for (int i = 0; i < 2400; ++i) { fall.Step(kDt); } CHECK(fall.Get(fb)->velocity.Length() <= 30.001f);
    }
    // Layers and masks
    {
        PhysicsWorld w; w.AddBody(Floor());  // layer 1
        BodyDesc ghost = Ball({0, 3}); ghost.layer = 2; ghost.mask = 4; BodyId g = w.AddBody(ghost).value();      // collides only with layer 4
        BodyDesc solid = Ball({3, 3}); BodyId s = w.AddBody(solid).value();
        for (int i = 0; i < 360; ++i) w.Step(kDt);
        CHECK(w.Get(g)->position.y < -5 && w.Get(s)->position.y > 0.4f && w.Get(s)->position.y < 0.7f);
        BodyDesc oneWay = Ball({6, 3}); oneWay.mask = 0; PhysicsWorld w2; w2.AddBody(Floor()); BodyId o = w2.AddBody(oneWay).value(); for (int i = 0; i < 360; ++i) { w2.Step(kDt); } CHECK(w2.Get(o)->position.y < -5);
    }
    // Constraints
    {
        PhysicsWorld w; BodyId bob = w.AddBody(Ball({3, 0})).value();
        auto pin = w.AddPin({bob, {0, 0}, 3.0f, 0.2f}); CHECK(pin.ok() && w.ConstraintCount() == 1);
        float minL = 9, maxL = 0, minY = 9; for (int i = 0; i < 1200; ++i) { w.Step(kDt); float l = w.Get(bob)->position.Length(); minL = std::min(minL, l); maxL = std::max(maxL, l); minY = std::min(minY, w.Get(bob)->position.y); }
        CHECK(minL > 2.9f && maxL < 3.1f && minY < -2.5f);  // swings through the bottom of the arc
        CHECK(w.RemoveConstraint(pin.value()) && !w.RemoveConstraint(pin.value()) && w.ConstraintCount() == 0);
        PhysicsWorld r; BodyDesc a = Ball({0, 5}); a.mass = 0; BodyId ra = r.AddBody(a).value(); std::vector<BodyId> chain{ra};
        for (int i = 1; i <= 5; ++i) { chain.push_back(r.AddBody(Ball({i * 0.8f, 5}, 0.2f)).value()); CHECK(r.AddDistance({chain[(size_t)i - 1], chain[(size_t)i], 0.8f, 0.2f, false}).ok()); }
        for (int i = 0; i < 1200; ++i) r.Step(kDt);
        float worst = 0; for (size_t i = 1; i < chain.size(); ++i) { worst = std::max(worst, std::fabs((r.Get(chain[i])->position - r.Get(chain[i - 1])->position).Length() - 0.8f)); } CHECK(worst < 0.1f);
        // rope is one-sided: slack allowed
        PhysicsWorld rp; rp.settings.gravity = {}; BodyId p1 = rp.AddBody(Ball({0, 0}, 0.1f)).value(), p2 = rp.AddBody(Ball({1, 0}, 0.1f)).value();
        rp.AddDistance({p1, p2, 3.0f, 0.2f, true}); rp.ApplyImpulse(p1, {0.5f, 0}); for (int i = 0; i < 30; ++i) { rp.Step(kDt); } CHECK(rp.Get(p1)->velocity.x > 0.4f);  // slack: no pull yet
        CHECK(!r.AddDistance({ra, ra, 1, 0.2f, false}).ok() && !r.AddDistance({ra, BodyId{99, 1}, 1, 0.2f, false}).ok() && !r.AddDistance({chain[1], chain[2], -1, 0.2f, false}).ok() && !r.AddDistance({chain[1], chain[2], 1, 0, false}).ok());
        CHECK(!r.AddPin({BodyId{}, {0, 0}, 1, 0.2f}).ok() && !r.AddPin({chain[1], {NAN, 0}, 1, 0.2f}).ok());
        size_t before = r.ConstraintCount(); r.RemoveBody(chain[3]); CHECK(r.ConstraintCount() == before - 2);  // constraints die with their body
        for (int i = 0; i < 60; ++i) { r.Step(kDt); } CHECK(std::isfinite(r.Get(chain[5])->position.x));
    }
    // Contact events fire once per new contact, ordered
    {
        PhysicsWorld w; w.AddBody(Floor()); BodyId b = w.AddBody(Ball({0, 1.5f})).value(); int begins = 0; BodyId other;
        w.onContact = [&](const ContactEvent& e) { ++begins; other = e.a; CHECK(e.begin && e.penetration >= 0); };
        for (int i = 0; i < 600; ++i) w.Step(kDt);
        CHECK(begins >= 1 && begins <= 10 && w.Get(b) != nullptr);
    }
    // Reproducibility: identical runs -> identical hashes; a tiny perturbation changes them; order of construction fixed
    {
        auto run = [](float perturb) {
            PhysicsWorld w; w.AddBody(Floor(0, 8)); BodyDesc wl = Floor(); wl.shape = Shape::Box(0.5f, 6); wl.position = {-8.5f, 5}; w.AddBody(wl); wl.position.x = 8.5f; w.AddBody(wl);
            for (int i = 0; i < 40; ++i) w.AddBody(i % 3 == 0 ? Crate({-6 + (i % 10) * 1.3f + (i == 6 ? perturb : 0), 1 + (i / 10) * 1.3f}, 0.4f) : Ball({-6 + (i % 10) * 1.3f, 1 + (i / 10) * 1.3f}, 0.4f));
            for (int i = 0; i < 900; ++i) w.Step(kDt);
            return w.Hash();
        };
        CHECK(run(0) == run(0) && run(0) != run(1e-4f));
    }
    // Substeps improve stacking accuracy and keep determinism
    {
        PhysicsWorld w; w.settings.substeps = 4; w.AddBody(Floor()); BodyId c = w.AddBody(Crate({0, 3})).value(); for (int i = 0; i < 600; ++i) w.Step(1.0f / 60);
        CHECK(std::fabs(w.Get(c)->position.y - 0.5f) < 0.03f);
        CHECK(w.QueryAABB({{-1, 0}, {1, 1}}).size() == 2 && w.QueryAABB({{-1, 50}, {1, 51}}).empty());
    }
    // eng integration: components step the physics, mirror transforms, survive teardown in any order
    {
        eng::World world;
        auto& pw = world.Spawn("Physics").AddComponent<PhysicsWorldComponent>();
        BodyDesc fl = Floor(); eng::Actor& fa = world.Spawn("Floor"); fa.AddComponent<RigidBodyComponent>().desc = fl; fa.transform.position = {0, -1, 0};
        eng::Actor& ba = world.Spawn("Ball", {0, 4, 0}); auto& rb = ba.AddComponent<RigidBodyComponent>(); rb.desc = Ball({0, 0});
        for (int i = 0; i < 240; ++i) world.Step();
        CHECK(rb.Attached() && ba.transform.position.y > 0.4f && ba.transform.position.y < 0.7f && pw.world->BodyCount() == 2 && pw.StateHash() != 0 && rb.StateHash() != 0);
        eng::Canvas cv(80, 60); eng::View v; v.w = 80; v.h = 60; v.ppu = 10; world.Draw(cv, {v});  // draws without crashing
        ba.Destroy(); world.Step(); CHECK(pw.world->BodyCount() == 1);
        // body spawned before the physics world exists attaches once it appears
        eng::World late; auto& lrb = late.Spawn("B", {0, 2, 0}).AddComponent<RigidBodyComponent>(); lrb.desc = Ball({0, 0}); late.Step(); CHECK(!lrb.Attached());
        late.Spawn("Physics").AddComponent<PhysicsWorldComponent>(); late.Step(); late.Step(); CHECK(lrb.Attached());
        // physics actor destroyed first: bodies must not touch freed memory (ASan) and report detached
        eng::World td; td.Spawn("Physics").AddComponent<PhysicsWorldComponent>(); auto& t1 = td.Spawn("B").AddComponent<RigidBodyComponent>(); t1.desc = Ball({0, 0}); td.Step(); td.Step();
        td.Find("Physics")->Destroy(); td.Step(); CHECK(!t1.Attached() && t1.Body() == nullptr); td.Step();
    }
    return tu::Finish("physics");
}
