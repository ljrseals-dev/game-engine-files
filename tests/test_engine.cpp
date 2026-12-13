// Engine-layer tests: lifecycle, tick groups, fixed timestep, deferred spawn/destroy, renderer, GIF, components.
#include <cstdio>
#include <string>
#include "eng/eng.hpp"
using namespace eng;

static int g_fail = 0, g_n = 0;
#define CHECK(c) do { ++g_n; if (!(c)) { ++g_fail; std::printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static bool Near(float a, float b, float t = 1e-3f) { return std::fabs(a - b) <= t; }

static std::vector<std::string> g_log;

struct Probe : Component {
    std::string tag;
    explicit Probe(std::string t, TickGroup g = TickGroup::Physics) : tag(std::move(t)) { tickGroup = g; }
    void BeginPlay() override { g_log.push_back(tag + ":begin"); }
    void Tick(float) override { g_log.push_back(tag + ":tick"); }
    void EndPlay() override { g_log.push_back(tag + ":end"); }
};

struct Spawner : Component {
    int spawned = 0;
    void Tick(float) override { if (spawned == 0) { GetOwner()->GetWorld()->Spawn("Child").AddComponent<Probe>("child"); ++spawned; } }
};

struct Killer : Component {
    void Tick(float) override { GetOwner()->Destroy(); }
};

int main() {
    // Lifecycle: BeginPlay once before first Tick; EndPlay on destroy
    {
        g_log.clear();
        World w;
        w.Spawn("A").AddComponent<Probe>("a");
        CHECK(g_log.empty());  // nothing runs before the first step
        w.Step(); w.Step();
        CHECK(g_log.size() == 3 && g_log[0] == "a:begin" && g_log[1] == "a:tick" && g_log[2] == "a:tick");
        w.Find("A")->Destroy();
        w.Step();
        CHECK(g_log.back() == "a:end" && w.ActorCount() == 0 && w.Find("A") == nullptr);
    }
    // Tick groups run group-major across actors, regardless of spawn order
    {
        g_log.clear();
        World w;
        w.Spawn("Late").AddComponent<Probe>("post", TickGroup::PostPhysics);
        w.Spawn("Mid").AddComponent<Probe>("phys", TickGroup::Physics);
        w.Spawn("Early").AddComponent<Probe>("pre", TickGroup::PrePhysics);
        w.Step();
        std::vector<std::string> ticks;
        for (auto& s : g_log) if (s.find(":tick") != std::string::npos) ticks.push_back(s);
        CHECK(ticks.size() == 3 && ticks[0] == "pre:tick" && ticks[1] == "phys:tick" && ticks[2] == "post:tick");
    }
    // Disabled ticking is respected
    {
        g_log.clear();
        World w;
        auto& p = w.Spawn("A").AddComponent<Probe>("a");
        p.tickEnabled = false;
        w.Step();
        CHECK(g_log.size() == 1 && g_log[0] == "a:begin");
    }
    // Spawn from inside Tick: appears after the step, begins next step
    {
        g_log.clear();
        World w;
        w.Spawn("S").AddComponent<Spawner>();
        w.Step();
        CHECK(w.ActorCount() == 2 && w.Find("Child") != nullptr && g_log.empty());
        w.Step();
        CHECK(g_log.size() == 2 && g_log[0] == "child:begin" && g_log[1] == "child:tick");
    }
    // Destroy from inside Tick: removed at end of that step, EndPlay called
    {
        g_log.clear();
        World w;
        auto& a = w.Spawn("K");
        a.AddComponent<Killer>();
        a.AddComponent<Probe>("k");
        w.Step();
        CHECK(w.ActorCount() == 0 && g_log.back() == "k:end");
    }
    // World destruction ends begun components
    {
        g_log.clear();
        {
            World w;
            w.Spawn("A").AddComponent<Probe>("a");
            w.Step();
        }
        CHECK(g_log.back() == "a:end");
    }
    // Component lookup
    {
        World w;
        Actor& a = w.Spawn("A");
        a.AddComponent<BallComponent>();
        CHECK(a.GetComponent<BallComponent>() != nullptr && a.GetComponent<TailComponent>() == nullptr);
    }
    // Fixed timestep: Tick() accumulates; caps sub-steps; deterministic vs. manual Step()
    {
        World w;
        CHECK(w.Tick(w.fixedDt) == 1);
        CHECK(w.Tick(w.fixedDt * 0.5f) == 0 && w.Tick(w.fixedDt * 0.5f) == 1);
        World big;
        CHECK(big.Tick(10.0f) == big.maxSubSteps);
        CHECK(big.Tick(0.0f) == 0);  // backlog dropped, no spiral

        World a, b;
        for (World* x : {&a, &b}) { x->Spawn("Ball", {0, 5, 0}).AddComponent<BallComponent>(); }
        int steps = 0;
        const float dts[] = {0.004f, 0.03f, 0.016f, 0.05f, 0.011f, 0.02f};
        for (int i = 0; i < 300; ++i) steps += b.Tick(dts[i % 6]);
        for (int i = 0; i < steps; ++i) a.Step();
        pa::Vec3 pa_ = a.Find("Ball")->transform.position, pb = b.Find("Ball")->transform.position;
        CHECK(a.Frame() == b.Frame() && pa_.y == pb.y && pa_.x == pb.x);
    }

    // Canvas: clipping, coverage, text
    {
        Canvas cv(40, 40);
        cv.Clear(RGB(0, 0, 0));
        cv.SetClip({10, 10, 20, 20});
        cv.FillRect(0, 0, 40, 40, RGB(255, 0, 0));
        uint8_t r, g, b;
        cv.Pixel(15, 15, r, g, b); CHECK(r == 255 && g == 0);
        cv.Pixel(5, 5, r, g, b);   CHECK(r == 0);
        cv.Pixel(25, 25, r, g, b); CHECK(r == 0);
        cv.ResetClip();
        cv.FillCircle(30, 30, 4, RGB(0, 255, 0));
        cv.Pixel(30, 30, r, g, b); CHECK(g == 255);
        cv.Pixel(30, 36, r, g, b); CHECK(g == 0);
        cv.Line(2, 35, 12, 35, 2, RGB(0, 0, 255));
        cv.Pixel(6, 35, r, g, b); CHECK(b > 200);
        cv.Triangle(2, 2, 8, 2, 2, 8, RGB(255, 255, 255));
        cv.Pixel(3, 3, r, g, b); CHECK(r == 255);
        cv.Pixel(8, 8, r, g, b); CHECK(r == 0);  // far corner, outside the hypotenuse
        Canvas t(60, 12);
        t.Clear(RGB(0, 0, 0)); t.Text(1, 1, "AB 12", 1, RGB(255, 255, 255));
        int lit = 0;
        for (int y = 0; y < 12; ++y) for (int x = 0; x < 60; ++x) { t.Pixel(x, y, r, g, b); lit += r > 128; }
        CHECK(lit > 15);
        CHECK(Canvas::TextWidth("AB", 2) == 14 && Canvas::TextWidth("", 2) == 0);
    }

    // GIF: structure, palette quantization error bound, dimensions
    {
        Canvas cv(16, 8);
        cv.Clear(col::Bg());
        cv.FillCircle(8, 4, 3, col::Coral());
        GifEncoder g;
        g.Begin(16, 8);
        g.AddFrame(cv.Data(), 5); g.AddFrame(cv.Data(), 5);
        g.End();
        CHECK(g.Frames() == 2);
        CHECK(std::string((const char*)g.bytes.data(), 6) == "GIF89a");
        CHECK(g.bytes[6] == 16 && g.bytes[8] == 8 && g.bytes.back() == 0x3B);
        uint8_t pal[768]; GifPalette(pal);
        int worst = 0;  // squared RGB distance; the cube alone bounds it by 3 * 25.5^2
        for (int i = 0; i < 4000; ++i) {
            int r = (int)(pa::Hash01((uint32_t)i * 3) * 255), gg = (int)(pa::Hash01((uint32_t)i * 3 + 1) * 255), b = (int)(pa::Hash01((uint32_t)i * 3 + 2) * 255);
            int q = GifQuantize(r, gg, b);
            int dr = pal[q * 3] - r, dg = pal[q * 3 + 1] - gg, db = pal[q * 3 + 2] - b;
            worst = std::max(worst, dr * dr + dg * dg + db * db);
        }
        CHECK(worst <= 3 * 26 * 26);
        // background maps to the smooth dark ramp, not the coarse cube
        int bq = GifQuantize(24, 28, 34);
        CHECK(bq >= 216 && std::abs(pal[bq * 3] - 24) <= 2 && std::abs(pal[bq * 3 + 2] - 34) <= 2);
    }

    // RenderGif end to end writes a file with the requested frame count
    {
        World w;
        w.Spawn("Ball", {0, 3, 0}).AddComponent<BallComponent>();
        std::vector<View> views(1);
        views[0].w = 64; views[0].h = 48; views[0].ppu = 8;
        RenderSettings rs; rs.width = 64; rs.height = 48; rs.frames = 4;
        CHECK(RenderGif(w, views, rs, "test_render.gif"));
        FILE* f = std::fopen("test_render.gif", "rb");
        CHECK(f != nullptr);
        if (f) { char h[6]; CHECK(std::fread(h, 1, 6, f) == 6 && std::string(h, 6) == "GIF89a"); std::fclose(f); std::remove("test_render.gif"); }
        CHECK(w.Frame() == 8);
    }

    // Ball: stays above floor and inside walls, deformation bounded
    {
        World w;
        auto& bc = w.Spawn("Ball", {0, 5, 0}).AddComponent<BallComponent>();
        bool ok = true;
        float minDef = 9, maxDef = 0;
        for (int i = 0; i < 1800; ++i) {
            w.Step();
            auto& p = w.Find("Ball")->transform.position;
            ok = ok && p.y >= bc.floorY + bc.radius - 1e-3f && p.x >= bc.xMin - 1e-3f && p.x <= bc.xMax + 1e-3f && std::isfinite(p.y);
            minDef = std::min(minDef, bc.deform); maxDef = std::max(maxDef, bc.deform);
        }
        CHECK(ok && minDef > 0.4f && maxDef < 2.0f);
    }

    // Tail: segment lengths preserved while the root moves; first node pinned to the actor
    {
        World w;
        Actor& a = w.Spawn("Tail");
        auto& mv = a.AddComponent<LissajousMover>(); mv.ax = 2; mv.ay = 1;
        auto& tc = a.AddComponent<TailComponent>();
        bool ok = true;
        for (int i = 0; i < 600; ++i) {
            w.Step();
            for (size_t k = 1; k < tc.chain.p.size(); ++k) ok = ok && Near((tc.chain.p[k] - tc.chain.p[k - 1]).Length(), tc.segLen, 2e-3f);
            ok = ok && (tc.chain.p[0] - a.transform.position).Length() < 1e-4f;
        }
        CHECK(ok);
    }

    // Flock: soft walls keep the swarm near its box; speeds capped
    {
        World w;
        auto& fc = w.Spawn("Flock").AddComponent<FlockComponent>();
        for (int i = 0; i < 900; ++i) w.Step();
        bool ok = true;
        for (auto& b : fc.boids) ok = ok && std::fabs(b.p.x) < fc.bounds.x * 1.6f && std::fabs(b.p.y) < fc.bounds.y * 1.6f && b.v.Length() <= fc.params.maxSpeed + 1e-3f && b.p.z == 0;
        CHECK(ok && (int)fc.boids.size() == fc.count);
    }

    // Walker: legs keep bone lengths; planted soles stay put and sit on the terrain; pelvis stays within limits
    {
        World w;
        auto& wk = w.Spawn("Walker").AddComponent<WalkerComponent>();
        bool lengths = true, onGround = true, planted = true, pelvisOk = true;
        int reachedCount = 0, total = 0;
        WalkerComponent::Foot prev[2];
        bool havePrev = false;
        for (int i = 0; i < 1500; ++i) {  // > one full lap of the 12-unit loop
            w.Step();
            pelvisOk = pelvisOk && wk.PelvisOffset() >= -wk.pelvis.maxDrop - 1e-3f && wk.PelvisOffset() <= wk.pelvis.maxRise + 1e-3f;
            for (int f = 0; f < 2; ++f) {
                const auto& ft = wk.feet[f];
                ++total;
                lengths = lengths && Near((ft.leg.knee - wk.hip).Length(), wk.legParams.thigh, 2e-3f) && Near((ft.leg.ankle - ft.leg.knee).Length(), wk.legParams.calf, 2e-3f);
                if (!ft.leg.reached) continue;
                ++reachedCount;
                onGround = onGround && ft.sole.y >= WalkerComponent::Terrain(ft.sole.x) - 0.03f;
                if (havePrev && ft.stance && prev[f].stance && prev[f].leg.reached) planted = planted && std::fabs(std::remainder(ft.sole.x - prev[f].sole.x, 12.0f)) < 1e-3f && std::fabs(ft.sole.y - WalkerComponent::Terrain(ft.sole.x)) < 0.02f;
                prev[f] = ft;
            }
            havePrev = true;
        }
        CHECK(lengths && onGround && planted && pelvisOk);
        CHECK(reachedCount > total * 97 / 100);
        CHECK(WalkerComponent::Terrain(-6.0f) == WalkerComponent::Terrain(6.0f) || Near(WalkerComponent::Terrain(-6.0f), WalkerComponent::Terrain(6.0f), 1e-4f));
    }

    std::printf("%d/%d engine checks passed\n", g_n - g_fail, g_n);
    return g_fail ? 1 : 0;
}
