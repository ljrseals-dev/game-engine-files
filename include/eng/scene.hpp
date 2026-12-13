#pragma once
// Flat-text scene loader: build a World (actors + components + views + render settings) from a file.
//
//   # comment
//   world  fixed_dt=0.0166667 max_substeps=8
//   render width=800 height=480 frames=90 steps=2 delay=3 title="MY SCENE"
//   view 0 x=0 y=30 w=400 h=225 cx=0 cy=2.8 ppu=34 grid=1
//   actor Ball pos=-3,5.2,0 viewport=0
//     component Ball restitution=0.82
//     component Hud title="BALL" line="RESTITUTION: 0.82"
//
// Strict by design: unknown statements, component types, or keys are errors (typos fail loudly).
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "eng/components.hpp"
#include "eng/engine.hpp"

namespace eng {

struct SceneDesc {
    std::vector<View> views;
    RenderSettings render;
    std::string title;
};

// Key/value properties of one statement. Every read marks the key used; leftovers are reported as errors.
class Props {
public:
    // Duplicate keys are an error, except the repeatable "line" key (HUD text lines).
    void Add(std::string k, std::string v) {
        if (k != "line" && Has(k) && err_.empty()) err_ = "duplicate key '" + k + "'";
        kv_.emplace_back(std::move(k), std::move(v)); used_.push_back(false);
    }
    bool Has(const std::string& k) const { for (auto& p : kv_) if (p.first == k) return true; return false; }

    void Float(const char* k, float& out) { if (auto* s = Find(k)) { double d = 0.0; if (Num(*s, d)) out = (float)d; else Fail(k, *s, "a number"); } }
    void Int(const char* k, int& out) {
        if (auto* s = Find(k)) { double d = 0.0; if (Num(*s, d) && d == std::floor(d) && std::fabs(d) < 2e9) out = (int)d; else Fail(k, *s, "an integer"); }
    }
    void Bool(const char* k, bool& out) {
        if (auto* s = Find(k)) {
            if (*s == "1" || *s == "true") out = true; else if (*s == "0" || *s == "false") out = false; else Fail(k, *s, "true/false/0/1");
        }
    }
    void Str(const char* k, std::string& out) { if (auto* s = Find(k)) out = *s; }
    void Vec(const char* k, pa::Vec3& out) {  // "x,y,z"
        if (auto* s = Find(k)) {
            float v[3]; size_t start = 0; int n = 0; bool ok = true;
            while (ok && n < 3) {
                size_t comma = s->find(',', start);
                std::string part = s->substr(start, comma == std::string::npos ? std::string::npos : comma - start);
                double d = 0.0;  // initialise to silence -Wmaybe-uninitialized
                ok = Num(part, d); v[n++] = (float)d;
                if (comma == std::string::npos) { ok = ok && n == 3; break; }
                start = comma + 1;
            }
            if (ok && n == 3) out = {v[0], v[1], v[2]}; else Fail(k, *s, "x,y,z");
        }
    }
    std::vector<std::string> All(const char* k) {
        std::vector<std::string> r;
        for (size_t i = 0; i < kv_.size(); ++i) if (kv_[i].first == k) { used_[i] = true; r.push_back(kv_[i].second); }
        return r;
    }
    void Check(bool ok, const std::string& msg) { if (!ok && err_.empty()) err_ = msg; }
    const std::string& Error() const { return err_; }
    std::string Unused() const { for (size_t i = 0; i < kv_.size(); ++i) if (!used_[i]) return kv_[i].first; return ""; }

private:
    const std::string* Find(const char* k) {
        const std::string* r = nullptr;
        for (size_t i = 0; i < kv_.size(); ++i) if (kv_[i].first == k) { used_[i] = true; if (!r) r = &kv_[i].second; }
        return r;
    }
    static bool Num(const std::string& s, double& d) {
        if (s.empty()) return false;
        char* end = nullptr; d = std::strtod(s.c_str(), &end);
        return end == s.c_str() + s.size() && std::isfinite(d);
    }
    void Fail(const char* k, const std::string& v, const char* want) { if (err_.empty()) err_ = std::string("bad value '") + v + "' for '" + k + "' (expected " + want + ")"; }
    std::vector<std::pair<std::string, std::string>> kv_;
    std::vector<bool> used_;
    std::string err_;
};

inline std::string LowerStr(std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; }

// Splits a line into tokens; "quoted values" may contain spaces and '#'; '#' outside quotes starts a comment.
inline bool Tokenize(const std::string& line, std::vector<std::string>& out, std::string& err) {
    out.clear();
    std::string cur; bool inQ = false, have = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (inQ) {
            if (c == '\\' && i + 1 < line.size() && (line[i + 1] == '"' || line[i + 1] == '\\')) cur += line[++i];
            else if (c == '"') inQ = false;
            else cur += c;
        } else if (c == '"') { inQ = true; have = true; }
        else if (c == '#') break;
        else if (std::isspace((unsigned char)c)) { if (have) { out.push_back(cur); cur.clear(); have = false; } }
        else { cur += c; have = true; }
    }
    if (inQ) { err = "unterminated quote"; return false; }
    if (have) out.push_back(cur);
    return true;
}

class SceneLoader {
public:
    using Factory = std::function<void(Actor&, Props&)>;

    SceneLoader() { RegisterBuiltins(); }
    void Register(const std::string& type, Factory f) { factories_[LowerStr(type)] = std::move(f); }

    // Transactional: the text is first parsed into a scratch World. Only if that succeeds is it replayed onto `world`;
    // a failed load therefore leaves `world` (actors, fixedDt, maxSubSteps) and `out` untouched/empty.
    // Loading appends actors to `world`; actor names must be unique within the loaded text.
    bool LoadString(World& world, const std::string& text, SceneDesc& out, std::string& err) const {
        out = SceneDesc{};
        if (world.IsStepping()) { err = "cannot load a scene while the world is stepping"; return false; }
        World scratch; scratch.fixedDt = world.fixedDt; scratch.maxSubSteps = world.maxSubSteps;
        SceneDesc probe;
        if (!Parse(scratch, text, probe, err)) return false;
        if (!Parse(world, text, out, err)) { out = SceneDesc{}; return false; }  // deterministic: cannot differ from the probe
        return true;
    }

private:
    bool Parse(World& world, const std::string& text, SceneDesc& out, std::string& err) const {
        out = SceneDesc{};
        std::vector<bool> defined;
        std::set<std::string> names; std::map<std::string, ActorId> ids;
        bool seenWorld = false, seenRender = false;
        struct Use { std::string name; int view; int line; };
        std::vector<Use> uses;
        Actor* cur = nullptr;
        std::istringstream in(text);
        std::string line;
        int n = 0;
        auto fail = [&](int ln, const std::string& m) { err = "line " + std::to_string(ln) + ": " + m; return false; };

        while (std::getline(in, line)) {
            ++n;
            std::vector<std::string> tok; std::string terr;
            if (!Tokenize(line, tok, terr)) return fail(n, terr);
            if (tok.empty()) continue;
            std::string cmd = LowerStr(tok[0]);
            std::vector<std::string> pos; Props props;
            for (size_t i = 1; i < tok.size(); ++i) {
                size_t eq = tok[i].find('=');
                if (eq == std::string::npos) pos.push_back(tok[i]);
                else if (eq == 0) return fail(n, "missing key before '='");
                else props.Add(LowerStr(tok[i].substr(0, eq)), tok[i].substr(eq + 1));
            }
            auto finish = [&](const std::string& what) -> bool {
                if (!props.Error().empty()) return fail(n, props.Error());
                std::string u = props.Unused();
                if (!u.empty()) return fail(n, "unknown key '" + u + "' for " + what);
                return true;
            };

            if (cmd == "world") {
                if (seenWorld) return fail(n, "duplicate 'world' statement");
                seenWorld = true;
                props.Float("fixed_dt", world.fixedDt); props.Int("max_substeps", world.maxSubSteps);
                props.Check(world.fixedDt > 1e-4f && world.fixedDt < 1.0f, "fixed_dt must be in (0.0001, 1)");
                props.Check(world.maxSubSteps >= 1 && world.maxSubSteps <= 1000, "max_substeps must be in [1, 1000]");
                if (!finish("world")) return false;
            } else if (cmd == "render") {
                if (seenRender) return fail(n, "duplicate 'render' statement");
                seenRender = true;
                RenderSettings& r = out.render;
                props.Int("width", r.width); props.Int("height", r.height); props.Int("frames", r.frames);
                props.Int("steps", r.simStepsPerFrame); props.Int("delay", r.delayCs); props.Str("title", out.title);
                props.Check(r.width >= 8 && r.width <= 4096 && r.height >= 8 && r.height <= 4096, "width/height must be in [8, 4096]");
                props.Check(r.frames >= 1 && r.frames <= 100000, "frames must be in [1, 100000]");
                props.Check(r.simStepsPerFrame >= 1 && r.simStepsPerFrame <= 100, "steps must be in [1, 100]");
                props.Check(r.delayCs >= 1 && r.delayCs <= 1000, "delay must be in [1, 1000]");
                if (!finish("render")) return false;
            } else if (cmd == "view") {
                int idx = -1;
                if (pos.size() != 1) return fail(n, "usage: view <index> key=value...");
                { Props t; t.Add("i", pos[0]); t.Int("i", idx); if (!t.Error().empty()) return fail(n, "view index must be an integer"); }
                if (idx < 0 || idx > 15) return fail(n, "view index must be in [0, 15]");
                if ((size_t)idx >= out.views.size()) { out.views.resize((size_t)idx + 1); defined.resize((size_t)idx + 1, false); }
                if (defined[(size_t)idx]) return fail(n, "view " + std::to_string(idx) + " defined twice");
                View& v = out.views[(size_t)idx];
                bool grid = true;
                props.Int("x", v.x); props.Int("y", v.y); props.Int("w", v.w); props.Int("h", v.h);
                props.Float("cx", v.cx); props.Float("cy", v.cy); props.Float("ppu", v.ppu); props.Bool("grid", grid);
                v.grid = grid;
                props.Check(v.w > 0 && v.h > 0, "view needs w > 0 and h > 0");
                props.Check(v.ppu > 0, "ppu must be > 0");
                if (!finish("view")) return false;
                defined[(size_t)idx] = true;
            } else if (cmd == "actor") {
                if (pos.size() != 1) return fail(n, "usage: actor <name> key=value...");
                pa::Vec3 p; int vp = 0; std::string parent;
                props.Vec("pos", p); props.Int("viewport", vp); props.Str("parent", parent);
                props.Check(vp >= 0 && vp <= 15, "viewport must be in [0, 15]");
                props.Check(!parent.empty() ? ids.count(parent) != 0 : true, "parent '" + parent + "' must be an actor defined earlier");
                if (!finish("actor")) return false;
                if (!names.insert(pos[0]).second) return fail(n, "duplicate actor name '" + pos[0] + "'");
                cur = &world.Spawn(pos[0], p, vp);
                ids[pos[0]] = cur->Id();
                if (!parent.empty() && !world.SetParent(cur->Id(), ids[parent])) return fail(n, "cannot parent '" + pos[0] + "' to '" + parent + "'");
                uses.push_back({pos[0], vp, n});
            } else if (cmd == "component") {
                if (!cur) return fail(n, "component must follow an actor statement");
                if (pos.size() != 1) return fail(n, "usage: component <Type> key=value...");
                auto it = factories_.find(LowerStr(pos[0]));
                if (it == factories_.end()) return fail(n, "unknown component type '" + pos[0] + "'");
                it->second(*cur, props);
                if (!finish("component " + pos[0])) return false;
            } else {
                return fail(n, "unknown statement '" + tok[0] + "'");
            }
        }
        for (size_t i = 0; i < defined.size(); ++i)
            if (!defined[i]) { err = "view " + std::to_string(i) + " is never defined"; return false; }
        for (auto& u : uses)
            if ((size_t)u.view >= out.views.size()) {
                err = "line " + std::to_string(u.line) + ": actor '" + u.name + "' uses undefined view " + std::to_string(u.view);
                return false;
            }
        err.clear();
        return true;
    }

public:
    bool LoadFile(World& world, const std::string& path, SceneDesc& out, std::string& err) const {
        std::ifstream f(path, std::ios::binary);
        if (!f) { err = "cannot open '" + path + "'"; return false; }
        std::ostringstream ss; ss << f.rdbuf();
        return LoadString(world, ss.str(), out, err);
    }

private:
    void RegisterBuiltins() {
        Register("Ball", [](Actor& a, Props& p) {
            auto& c = a.AddComponent<BallComponent>();
            p.Float("gravity", c.gravity); p.Float("restitution", c.restitution); p.Float("floor", c.floorY);
            p.Float("radius", c.radius); p.Float("min_bounce", c.minBounce); p.Float("launch_speed", c.launchSpeed);
            p.Float("x_min", c.xMin); p.Float("x_max", c.xMax); p.Vec("vel", c.vel);
            p.Check(c.radius > 0, "radius must be > 0");
            p.Check(c.restitution >= 0 && c.restitution <= 1.5f, "restitution must be in [0, 1.5]");
            p.Check(c.xMin < c.xMax, "x_min must be < x_max");
        });
        Register("Tail", [](Actor& a, Props& p) {
            auto& c = a.AddComponent<TailComponent>();
            p.Int("segments", c.segments); p.Int("iterations", c.iterations); p.Float("seg_len", c.segLen);
            p.Float("damping", c.damping); p.Vec("gravity", c.gravity);
            p.Check(c.segments >= 1 && c.segments <= 256, "segments must be in [1, 256]");
            p.Check(c.iterations >= 1 && c.iterations <= 64, "iterations must be in [1, 64]");
            p.Check(c.segLen > 0, "seg_len must be > 0");
            p.Check(c.damping > 0 && c.damping <= 1, "damping must be in (0, 1]");
        });
        Register("Flock", [](Actor& a, Props& p) {
            auto& c = a.AddComponent<FlockComponent>();
            int seed = (int)c.seed;
            p.Int("count", c.count); p.Int("seed", seed); p.Vec("bounds", c.bounds);
            p.Float("max_speed", c.params.maxSpeed); p.Float("radius", c.params.radius); p.Float("sep_radius", c.params.sepRadius);
            p.Check(seed >= 0, "seed must be >= 0");
            c.seed = (uint32_t)std::max(seed, 0);
            p.Check(c.count >= 0 && c.count <= 5000, "count must be in [0, 5000]");
            p.Check(c.params.maxSpeed > 0, "max_speed must be > 0");
            p.Check(c.bounds.x > 0 && c.bounds.y > 0, "bounds x and y must be > 0");
        });
        Register("Walker", [](Actor& a, Props& p) {
            auto& c = a.AddComponent<WalkerComponent>();
            p.Float("speed", c.speed); p.Float("stride", c.stride); p.Float("stance_frac", c.stanceFrac);
            p.Float("step_height", c.stepHeight); p.Float("hip_height", c.hipHeight); p.Float("body_x", c.bodyX);
            p.Float("thigh", c.legParams.thigh); p.Float("calf", c.legParams.calf); p.Float("ankle_height", c.legParams.ankleHeight);
            p.Check(c.speed >= 0, "speed must be >= 0");
            p.Check(c.stride > 0, "stride must be > 0");
            p.Check(c.stanceFrac > 0.1f && c.stanceFrac < 0.9f, "stance_frac must be in (0.1, 0.9)");
            p.Check(c.legParams.thigh > 0 && c.legParams.calf > 0, "thigh and calf must be > 0");
        });
        Register("Lissajous", [](Actor& a, Props& p) {
            auto& c = a.AddComponent<LissajousMover>();
            p.Vec("center", c.center); p.Float("ax", c.ax); p.Float("ay", c.ay);
            p.Float("fx", c.fx); p.Float("fy", c.fy); p.Float("phase", c.phase);
        });
        Register("Hud", [](Actor& a, Props& p) {
            auto& c = a.AddComponent<HudComponent>();
            p.Str("title", c.title);
            for (auto& s : p.All("line")) { c.staticLines.push_back(s); c.lines.push_back([s] { return s; }); }
        });
        Register("Character", [](Actor& a, Props& p) {
            auto& c = a.AddComponent<CharacterComponent>();
            p.Float("gravity", c.gravity);
            p.Float("move_speed", c.moveSpeed);
            p.Float("jump_speed", c.jumpSpeed);
            p.Float("floor", c.floorY);
            p.Float("radius", c.radius);
            p.Bool("attach_tail", c.attachTail);
            p.Int("tail_segments", c.tailSegments);
            p.Float("tail_seg_len", c.tailSegLen);
            p.Float("tail_damping", c.tailDamping);
            p.Check(c.radius > 0, "radius must be > 0");
            p.Check(c.moveSpeed >= 0, "move_speed must be >= 0");
        });
    }
    std::map<std::string, Factory> factories_;
public:
    bool Knows(const std::string& type) const { return factories_.count(LowerStr(type)) != 0; }
};

}  // namespace eng
