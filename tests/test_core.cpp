// Core module: result, logging, math, RNG determinism, time stepper, configuration.
#include <limits>
#include "test_util.hpp"
#include "core/configuration.hpp"
#include "core/logging.hpp"
#include "core/math.hpp"
#include "core/result.hpp"
#include "core/time.hpp"
#include "core/types.hpp"
using namespace ue::core;

int main() {
    // Result / Status
    {
        Status ok; CHECK(ok.ok() && ok.ToString() == "Ok");
        Status bad(ErrorCode::ParseError, "oops", 7);
        CHECK(!bad.ok() && bad.ToString() == "line 7: ParseError: oops");
        Result<int> r = 5; CHECK(r.ok() && r.value() == 5 && r.ValueOr(9) == 5);
        Result<int> f = Result<int>(ErrorCode::NotFound, "nope"); CHECK(!f.ok() && f.ValueOr(9) == 9 && f.status().error().code == ErrorCode::NotFound);
        Result<int> g = bad; CHECK(!g.ok() && g.status().error().line == 7);
    }
    // Logging: level filter, sinks, capture
    {
        Logger lg; lg.ClearSinks();
        LogCapture cap; lg.AddSink(cap.Sink());
        lg.SetLevel(LogLevel::Warning);
        lg.Info("a", "hidden"); lg.Warn("a", "w"); lg.Error("b", "e");
        CHECK(cap.Records().size() == 2 && cap.Count(LogLevel::Error) == 1 && cap.Records()[0].channel == "a");
        lg.SetLevel(LogLevel::Off); lg.Error("b", "x"); CHECK(cap.Records().size() == 2);
        lg.SetLevel(LogLevel::Trace); lg.Debug("c", "d"); CHECK(cap.Records().size() == 3);
        // a sink that logs again must not deadlock
        Logger l2; l2.ClearSinks(); int calls = 0;
        l2.AddSink([&](const LogRecord&) { if (calls++ == 0) l2.Warn("re", "again"); });
        l2.Warn("x", "y"); CHECK(calls == 2);
    }
    // Math: Vec2, AABB, Mat3 round trip
    {
        Vec2 a{3, 4}; CHECK_NEAR(a.Length(), 5, 1e-6); CHECK(Vec2{}.Normalized() == Vec2{});
        CHECK_NEAR(a.Cross({1, 0}), -4, 1e-6); CHECK_NEAR(a.Perp().Dot(a), 0, 1e-6);
        AABB b = AABB::FromCenter({0, 0}, {1, 2});
        CHECK(b.Valid() && b.Contains({1, 2}) && !b.Contains({1.01f, 0}) && b.Overlaps({{1, 2}, {3, 3}}) && !b.Overlaps({{2, 0}, {3, 1}}));
        CHECK((AABB{{1, 1}, {0, 0}}).Valid() == false);
        Mat3 m = Mat3::Translation({5, -2}) * Mat3::Rotation(0.7f) * Mat3::Scale({2, 3});
        Mat3 inv; CHECK(m.Inverse(inv));
        Vec2 p{1.25f, -0.5f}, q = inv.Apply(m.Apply(p));
        CHECK_NEAR(q.x, p.x, 1e-4); CHECK_NEAR(q.y, p.y, 1e-4);
        Mat3 sing = Mat3::Scale({0, 1}); Mat3 untouched; untouched.tx = 42; CHECK(!sing.Inverse(untouched) && untouched.tx == 42);
        CHECK(NearlyEqual(1e6f, 1e6f + 0.5f) && !NearlyEqual(1.0f, 1.1f));
        CHECK(Sanitize(std::numeric_limits<float>::quiet_NaN(), 3) == 3 && Sanitize(2) == 2 && !IsFinite(std::numeric_limits<float>::infinity()));
        CHECK_NEAR(RadToDeg(DegToRad(37)), 37, 1e-4);
    }
    // RNG: reference vectors (PCG32 demo seed 42, stream 54) and determinism
    {
        Rng r(42, 54);
        const std::uint32_t expect[6] = {0xa15c02b7u, 0x7b47f409u, 0xba1d3330u, 0x83d2f293u, 0xbfa4784bu, 0xcbed606eu};
        bool ref = true; for (auto e : expect) ref = ref && r.NextU32() == e;
        CHECK(ref);
        Rng a(7), b(7), c(8);
        bool same = true, diff = false;
        for (int i = 0; i < 200; ++i) { auto x = a.NextU32(), y = b.NextU32(), z = c.NextU32(); same = same && x == y; diff = diff || x != z; }
        CHECK(same && diff);
        Rng u(1); bool inRange = true; float mn = 1, mx = 0;
        for (int i = 0; i < 10000; ++i) { float f = u.NextFloat01(); inRange = inRange && f >= 0 && f < 1; mn = std::min(mn, f); mx = std::max(mx, f); }
        CHECK(inRange && mn < 0.01f && mx > 0.99f);
        int counts[6] = {}; Rng d(3); for (int i = 0; i < 6000; ++i) counts[d.Below(6)]++;
        bool balanced = true; for (int c6 : counts) balanced = balanced && c6 > 850 && c6 < 1150;
        CHECK(balanced && d.Below(0) == 0);
        Rng re(5); auto s1 = re.NextU32(); re.Seed(5); CHECK(re.NextU32() == s1);
    }
    // FixedStepper: exact step counting, catch-up cap, bad input
    {
        FixedStepper s; s.fixedDt = 0.01; s.maxCatchUpSteps = 4; s.maxFrameTime = 1.0;
        CHECK(s.Advance(0.01) == 1 && s.Advance(0.005) == 0 && s.Advance(0.005) == 1);
        FixedStepper t; t.fixedDt = 1.0 / 60.0; long total = 0;
        for (int i = 0; i < 6000; ++i) total += t.Advance(1.0 / 60.0);  // exactly one step per frame, no drift
        CHECK(total == 6000 && t.TotalSteps() == 6000);
        FixedStepper u; u.fixedDt = 0.01; u.maxCatchUpSteps = 3; u.maxFrameTime = 10;
        CHECK(u.Advance(1.0) == 3 && u.CapHits() == 1 && u.DroppedSeconds() > 0.9 && u.Accumulator() < u.fixedDt);
        CHECK(u.Advance(0.0) == 0);  // backlog was dropped, nothing left
        FixedStepper w; w.fixedDt = 0.01; w.maxFrameTime = 0.05; w.maxCatchUpSteps = 100;
        CHECK(w.Advance(5.0) == 5);  // clamped to maxFrameTime
        CHECK(w.Advance(std::numeric_limits<double>::quiet_NaN()) == 0 && w.Advance(-1) == 0 && w.Advance(std::numeric_limits<double>::infinity()) == 0);
        FixedStepper bad; bad.fixedDt = 0; CHECK(!bad.Valid() && bad.Advance(1) == 0 && bad.Alpha() == 0);
        FixedStepper al; al.fixedDt = 0.1; al.Advance(0.05); CHECK_NEAR(al.Alpha(), 0.5, 1e-9);
        ManualClock mc; mc.Advance(1.5); mc.Advance(-3); mc.Advance(std::numeric_limits<double>::quiet_NaN()); CHECK(mc.Now() == 1.5);
        SteadyClock sc; double t0 = sc.Now(), t1 = sc.Now(); CHECK(t1 >= t0);
    }
    // Hasher
    {
        Hasher a, b; a.Value(1); a.Value(2.0f); b.Value(1); b.Value(2.0f); CHECK(a.Digest() == b.Digest());
        b.Value(1); CHECK(a.Digest() != b.Digest());
        CHECK(Hasher().Digest() == 14695981039346656037ull);
    }
    // Configuration: strict parsing, ranges, unknown keys
    {
        auto c = Config::Parse("# comment\nfixed_dt = 0.02  # inline\nseed=12\n\nmax_catchup_steps=3\n");
        CHECK(c.ok() && c.value().Size() == 3);
        auto e = EngineConfig::FromConfig(c.value());
        CHECK(e.ok() && e.value().fixedDt == 0.02 && e.value().seed == 12 && e.value().maxCatchUpSteps == 3);
        auto dup = Config::Parse("a=1\nb=2\na=3"); CHECK(!dup.ok() && dup.status().error().line == 3 && dup.status().error().code == ErrorCode::AlreadyExists);
        auto nokv = Config::Parse("a=1\njunk"); CHECK(!nokv.ok() && nokv.status().error().line == 2);
        CHECK(!Config::Parse("=5").ok());
        CHECK(!EngineConfig::FromConfig(Config::Parse("fixed_dt=0").value()).ok());
        CHECK(!EngineConfig::FromConfig(Config::Parse("fixed_dt=abc").value()).ok());
        CHECK(!EngineConfig::FromConfig(Config::Parse("max_catchup_steps=2.5").value()).ok());
        CHECK(!EngineConfig::FromConfig(Config::Parse("seed=-1").value()).ok());
        CHECK(!EngineConfig::FromConfig(Config::Parse("sede=1").value()).ok());
        CHECK(!EngineConfig::FromConfig(Config::Parse("max_frame_time=nan").value()).ok());
        CHECK(EngineConfig{}.Validate().ok());
        EngineConfig bad; bad.maxCatchUpSteps = 0; CHECK(!bad.Validate().ok());
        CHECK(std::string(ue::VersionString()) == "0.4.0");
    }
    return tu::Finish("core");
}
