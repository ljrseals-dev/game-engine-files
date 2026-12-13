#pragma once
// Resource manager: typed, reference-counted, generational handles with a path cache.
//
//  * One load per (kind, path): loading again returns the SAME handle and bumps its reference count.
//  * Unload() drops one reference; at zero the slot is freed and its generation bumps, so stale handles are rejected
//    (never alias a newer resource that reuses the slot).
//  * Failed loads are never cached; they are recorded in Failures() and returned as an Error.
//  * Sources are pluggable (filesystem rooted at a directory, or in-memory), so tests run without touching disk.
//  * Supported kinds: Text, Scene (validated by a dry-run load), Material (key=value text), Mesh (procedural "proc:..."),
//    Image (PPM and stored-deflate PNG only; anything else is rejected, not guessed), Animation (text clip format).
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <variant>
#include <vector>
#include "animation/animation.hpp"
#include "core/result.hpp"
#include "eng/scene.hpp"
#include "graphics/image_io.hpp"
#include "graphics/materials.hpp"

namespace ue::resources {

enum class Kind : std::uint8_t { Text, Scene, Material, Mesh, Image, Animation };
inline const char* ToString(Kind k) {
    switch (k) { case Kind::Text: return "Text"; case Kind::Scene: return "Scene"; case Kind::Material: return "Material"; case Kind::Mesh: return "Mesh"; case Kind::Image: return "Image"; case Kind::Animation: return "Animation"; }
    return "?";
}

struct Handle {
    std::uint32_t index = 0, generation = 0;  // generation 0 is never issued => default Handle is invalid
    Kind kind = Kind::Text;
    bool operator==(const Handle& o) const { return index == o.index && generation == o.generation && kind == o.kind; }
    bool operator!=(const Handle& o) const { return !(*this == o); }
};

struct TextData { std::string text; };
struct SceneData { std::string text; size_t actorCount = 0; size_t viewCount = 0; };
struct MaterialData { graphics::Material material; };
struct MeshData { std::vector<core::Vec2> vertices; std::vector<std::uint32_t> indices; };  // triangle list; vertex 0 is the centre
struct ImageData { graphics::Image8 image; };
struct AnimationData { std::shared_ptr<anim::AnimationClip> clip; };

// ---------------- sources ----------------
class IAssetSource {
public:
    virtual ~IAssetSource() = default;
    virtual core::Result<std::vector<std::uint8_t>> Read(const std::string& path) = 0;
};

class MemorySource : public IAssetSource {
public:
    void Put(const std::string& path, const std::string& bytes) { files_[path] = std::vector<std::uint8_t>(bytes.begin(), bytes.end()); }
    void Put(const std::string& path, std::vector<std::uint8_t> bytes) { files_[path] = std::move(bytes); }
    bool Remove(const std::string& path) { return files_.erase(path) != 0; }
    int reads = 0;  // how many Read() calls were served (lets tests prove caching avoids re-reads)
    core::Result<std::vector<std::uint8_t>> Read(const std::string& path) override {
        ++reads;
        auto it = files_.find(path);
        if (it == files_.end()) return core::Result<std::vector<std::uint8_t>>(core::ErrorCode::NotFound, "no such asset '" + path + "'");
        return it->second;
    }
private:
    std::map<std::string, std::vector<std::uint8_t>> files_;
};

// Reads files under `root`. Absolute paths, backslashes and ".." components are rejected (no escaping the root).
class FileSource : public IAssetSource {
public:
    explicit FileSource(std::string root, std::uint64_t maxBytes = 64ull << 20) : root_(std::move(root)), max_(maxBytes) {}
    static bool SafeRelative(const std::string& p) {
        if (p.empty() || p[0] == '/' || p.find('\\') != std::string::npos || p.find('\0') != std::string::npos) return false;
        if (p.size() > 1 && p[1] == ':') return false;
        size_t i = 0;
        while (i <= p.size()) { size_t j = p.find('/', i); if (j == std::string::npos) j = p.size(); if (p.substr(i, j - i) == "..") return false; i = j + 1; }
        return true;
    }
    core::Result<std::vector<std::uint8_t>> Read(const std::string& path) override {
        using R = core::Result<std::vector<std::uint8_t>>;
        if (!SafeRelative(path)) return R(core::ErrorCode::InvalidArgument, "unsafe asset path '" + path + "'");
        std::ifstream f(root_ + "/" + path, std::ios::binary);
        if (!f) return R(core::ErrorCode::NotFound, "cannot open '" + path + "'");
        f.seekg(0, std::ios::end); std::streamoff n = f.tellg(); f.seekg(0);
        if (n < 0) return R(core::ErrorCode::IoError, "cannot size '" + path + "'");
        if ((std::uint64_t)n > max_) return R(core::ErrorCode::OutOfRange, "asset too large '" + path + "'");
        std::vector<std::uint8_t> b((size_t)n);
        if (n > 0) f.read(reinterpret_cast<char*>(b.data()), n);
        if (!f && n > 0) return R(core::ErrorCode::IoError, "short read on '" + path + "'");
        return b;
    }
private:
    std::string root_; std::uint64_t max_;
};

// ---------------- parsers (pure functions, individually testable) ----------------
namespace parse {

inline bool Num(const std::string& s, double& d) { if (s.empty()) return false; char* e = nullptr; d = std::strtod(s.c_str(), &e); return e == s.c_str() + s.size() && std::isfinite(d); }

// "key=value" tokens, '#' comments. Rejects unknown and duplicate keys.
inline core::Result<std::map<std::string, std::string>> KeyValues(const std::string& text, const std::set<std::string>& allowed) {
    using R = core::Result<std::map<std::string, std::string>>;
    std::map<std::string, std::string> kv; std::istringstream in(text); std::string line; int n = 0;
    while (std::getline(in, line)) {
        ++n; std::vector<std::string> tok; std::string err;
        if (!eng::Tokenize(line, tok, err)) return R(core::ErrorCode::ParseError, err, n);
        for (auto& t : tok) {
            size_t eq = t.find('=');
            if (eq == std::string::npos || eq == 0) return R(core::ErrorCode::ParseError, "expected key=value, got '" + t + "'", n);
            std::string k = eng::LowerStr(t.substr(0, eq));
            if (!allowed.count(k)) return R(core::ErrorCode::ParseError, "unknown key '" + k + "'", n);
            if (!kv.emplace(k, t.substr(eq + 1)).second) return R(core::ErrorCode::ParseError, "duplicate key '" + k + "'", n);
        }
    }
    return kv;
}

inline core::Result<graphics::Material> Material(const std::string& text) {
    using R = core::Result<graphics::Material>;
    auto kv = KeyValues(text, {"color", "alpha", "intensity", "blend", "depth_test", "depth_write"});
    if (!kv) return kv.status();
    graphics::Material m; auto& map = kv.value();
    auto num = [&](const char* k, float& out) -> bool { auto it = map.find(k); if (it == map.end()) return true; double d; if (!Num(it->second, d)) return false; out = (float)d; return true; };
    auto flag = [&](const char* k, bool& out) -> bool { auto it = map.find(k); if (it == map.end()) return true; if (it->second == "1" || it->second == "true") out = true; else if (it->second == "0" || it->second == "false") out = false; else return false; return true; };
    if (auto it = map.find("color"); it != map.end()) {
        double v[3]; size_t start = 0; std::string s = it->second;
        for (int i = 0; i < 3; ++i) {
            size_t c = s.find(',', start); std::string part = s.substr(start, c == std::string::npos ? std::string::npos : c - start);
            if (!Num(part, v[i]) || (i < 2 && c == std::string::npos) || (i == 2 && c != std::string::npos)) return R(core::ErrorCode::ParseError, "color must be r,g,b");
            start = c + 1;
        }
        m.r = (float)v[0]; m.g = (float)v[1]; m.b = (float)v[2];
    }
    if (!num("alpha", m.alpha) || !num("intensity", m.intensity)) return R(core::ErrorCode::ParseError, "alpha/intensity must be numbers");
    if (!flag("depth_test", m.depthTest) || !flag("depth_write", m.depthWrite)) return R(core::ErrorCode::ParseError, "depth_test/depth_write must be 0/1/true/false");
    if (auto it = map.find("blend"); it != map.end()) {
        std::string b = eng::LowerStr(it->second);
        if (b == "opaque") m.blend = graphics::BlendMode::Opaque; else if (b == "alpha") m.blend = graphics::BlendMode::Alpha; else if (b == "additive") m.blend = graphics::BlendMode::Additive;
        else return R(core::ErrorCode::ParseError, "blend must be opaque, alpha or additive");
    }
    if (!m.Valid()) return R(core::ErrorCode::OutOfRange, "material values out of range (rgb>=0, 0<=alpha<=1, intensity>=0)");
    return m;
}

// Procedural meshes: "proc:circle segments=N radius=R", "proc:rect w=W h=H", "proc:regular sides=N radius=R",
// "proc:star points=N outer=R inner=r". Output is a triangle fan around a centre vertex (index 0).
inline core::Result<MeshData> Mesh(const std::string& spec) {
    using R = core::Result<MeshData>;
    if (spec.rfind("proc:", 0) != 0) return R(core::ErrorCode::Unsupported, "only procedural meshes ('proc:...') are supported");
    std::vector<std::string> tok; std::string err;
    if (!eng::Tokenize(spec.substr(5), tok, err) || tok.empty()) return R(core::ErrorCode::ParseError, "bad mesh spec");
    std::string shape = eng::LowerStr(tok[0]); std::map<std::string, double> p;
    for (size_t i = 1; i < tok.size(); ++i) {
        size_t eq = tok[i].find('='); double d;
        if (eq == std::string::npos || !Num(tok[i].substr(eq + 1), d)) return R(core::ErrorCode::ParseError, "bad mesh parameter '" + tok[i] + "'");
        if (!p.emplace(eng::LowerStr(tok[i].substr(0, eq)), d).second) return R(core::ErrorCode::ParseError, "duplicate mesh parameter '" + tok[i].substr(0, eq) + "'");
    }
    auto take = [&](const char* k, double def) { auto it = p.find(k); if (it == p.end()) return def; double v = it->second; p.erase(it); return v; };
    MeshData m; m.vertices.push_back({0, 0});
    const float kTwoPi = 6.2831853f;
    auto ring = [&](int n, auto radiusAt) { for (int i = 0; i < n; ++i) { float a = kTwoPi * (float)i / (float)n; float r = radiusAt(i); m.vertices.push_back({std::cos(a) * r, std::sin(a) * r}); } };
    int ring_n = 0;
    if (shape == "circle" || shape == "regular") {
        double n = take(shape == "circle" ? "segments" : "sides", shape == "circle" ? 32 : 5), r = take("radius", 1);
        if (n != std::floor(n) || n < 3 || n > 4096 || !(r > 0)) return R(core::ErrorCode::OutOfRange, shape + ": need integer count in [3,4096] and radius > 0");
        ring_n = (int)n; ring(ring_n, [&](int) { return (float)r; });
    } else if (shape == "rect") {
        double w = take("w", 1), h = take("h", 1);
        if (!(w > 0) || !(h > 0)) return R(core::ErrorCode::OutOfRange, "rect: w and h must be > 0");
        ring_n = 4; float hw = (float)w / 2, hh = (float)h / 2;
        m.vertices.push_back({hw, hh}); m.vertices.push_back({-hw, hh}); m.vertices.push_back({-hw, -hh}); m.vertices.push_back({hw, -hh});
    } else if (shape == "star") {
        double n = take("points", 5), ro = take("outer", 1), ri = take("inner", 0.4);
        if (n != std::floor(n) || n < 3 || n > 2048 || !(ro > 0) || !(ri > 0) || ri >= ro) return R(core::ErrorCode::OutOfRange, "star: points in [3,2048], 0 < inner < outer");
        ring_n = (int)n * 2; ring(ring_n, [&](int i) { return (float)(i % 2 == 0 ? ro : ri); });
    } else return R(core::ErrorCode::Unsupported, "unknown procedural shape '" + shape + "'");
    if (!p.empty()) return R(core::ErrorCode::ParseError, "unknown mesh parameter '" + p.begin()->first + "'");
    for (int i = 0; i < ring_n; ++i) { m.indices.push_back(0); m.indices.push_back((std::uint32_t)i + 1); m.indices.push_back((std::uint32_t)((i + 1) % ring_n) + 1); }
    return m;
}

inline core::Result<ImageData> Image(const std::vector<std::uint8_t>& b) {
    core::Result<graphics::Image8> img = core::Status(core::ErrorCode::Unsupported, "unsupported image format (only PPM P6 and PNG are decoded)");
    if (b.size() >= 2 && b[0] == 'P' && b[1] == '6') img = graphics::DecodePpm(b);
    else if (b.size() >= 8 && b[0] == 0x89 && b[1] == 'P' && b[2] == 'N' && b[3] == 'G') img = graphics::DecodePng(b);
    if (!img) return img.status();
    return ImageData{img.value()};
}

// Animation text format (one statement per line, '#' comments):
//   clip name=Wave duration=2 loop=1                  (first statement, required)
//   float <channel> <t>:<v>[:step|linear|smooth|cubic] ...
//   vec3  <channel> <t>:<x>,<y>,<z>[:interp] ...
//   event <time> <name>
inline core::Result<AnimationData> Animation(const std::string& text) {
    using R = core::Result<AnimationData>;
    auto clip = std::make_shared<anim::AnimationClip>(); std::istringstream in(text); std::string line; int n = 0; bool haveClip = false;
    auto fail = [&](const std::string& m) { return R(core::ErrorCode::ParseError, m, n); };
    auto interp = [](const std::string& s, anim::Interp& out) { std::string l = eng::LowerStr(s); if (l == "step") out = anim::Interp::Step; else if (l == "linear") out = anim::Interp::Linear; else if (l == "smooth") out = anim::Interp::Smooth; else if (l == "cubic") out = anim::Interp::Cubic; else return false; return true; };
    auto split = [](const std::string& s, char c) { std::vector<std::string> r; size_t i = 0; for (;;) { size_t j = s.find(c, i); r.push_back(s.substr(i, j == std::string::npos ? std::string::npos : j - i)); if (j == std::string::npos) break; i = j + 1; } return r; };
    while (std::getline(in, line)) {
        ++n; std::vector<std::string> tok; std::string err;
        if (!eng::Tokenize(line, tok, err)) return fail(err);
        if (tok.empty()) continue;
        std::string cmd = eng::LowerStr(tok[0]);
        if (cmd == "clip") {
            if (haveClip) return fail("duplicate 'clip' statement");
            haveClip = true; std::set<std::string> seen;
            for (size_t i = 1; i < tok.size(); ++i) {
                size_t eq = tok[i].find('='); if (eq == std::string::npos) return fail("expected key=value");
                std::string k = eng::LowerStr(tok[i].substr(0, eq)), v = tok[i].substr(eq + 1); double d;
                if (!seen.insert(k).second) return fail("duplicate key '" + k + "'");
                if (k == "name") clip->name = v;
                else if (k == "duration") { if (!Num(v, d) || d <= 0 || d > 3600) return fail("duration must be in (0, 3600]"); clip->SetDuration((float)d); }
                else if (k == "loop") { if (v == "1" || v == "true") clip->loop = true; else if (v == "0" || v == "false") clip->loop = false; else return fail("loop must be 0/1"); }
                else return fail("unknown key '" + k + "'");
            }
        } else if (!haveClip) return fail("first statement must be 'clip'");
        else if (cmd == "float" || cmd == "vec3") {
            if (tok.size() < 3) return fail("usage: " + cmd + " <channel> <t>:<value>[:interp]...");
            for (size_t i = 2; i < tok.size(); ++i) {
                auto parts = split(tok[i], ':'); double t;
                if (parts.size() < 2 || parts.size() > 3 || !Num(parts[0], t)) return fail("bad key '" + tok[i] + "'");
                anim::Interp ip = anim::Interp::Linear; if (parts.size() == 3 && !interp(parts[2], ip)) return fail("unknown interpolation '" + parts[2] + "'");
                core::Status st;
                if (cmd == "float") { double v; if (!Num(parts[1], v)) return fail("bad value '" + parts[1] + "'"); st = clip->floatTracks[tok[1]].AddKey((float)t, (float)v, ip); }
                else { auto c = split(parts[1], ','); double v[3]; if (c.size() != 3 || !Num(c[0], v[0]) || !Num(c[1], v[1]) || !Num(c[2], v[2])) return fail("bad vec3 '" + parts[1] + "'"); st = clip->vec3Tracks[tok[1]].AddKey((float)t, core::Vec3{(float)v[0], (float)v[1], (float)v[2]}, ip); }
                if (!st) return fail(st.error().message);
            }
        } else if (cmd == "event") {
            double t; if (tok.size() != 3 || !Num(tok[1], t)) return fail("usage: event <time> <name>");
            auto st = clip->AddEvent((float)t, tok[2]); if (!st) return fail(st.error().message);
        } else return fail("unknown statement '" + tok[0] + "'");
    }
    if (!haveClip) return R(core::ErrorCode::ParseError, "empty animation file");
    auto v = clip->Validate(); if (!v) return v;
    return AnimationData{clip};
}

}  // namespace parse

// ---------------- manager ----------------
struct Failure { Kind kind; std::string path; std::string message; };
struct ResourceStats { size_t live = 0, loads = 0, cacheHits = 0, failures = 0, unloads = 0; };

class ResourceManager {
public:
    using Payload = std::variant<std::monostate, TextData, SceneData, MaterialData, MeshData, ImageData, AnimationData>;

    explicit ResourceManager(std::shared_ptr<IAssetSource> source = nullptr) : source_(std::move(source)) {}

    // Loads (or re-references) a resource. Same kind+path => same handle, reference count +1, source not read again.
    core::Result<Handle> Load(Kind kind, const std::string& path) {
        if (path.empty()) return Fail(kind, path, core::ErrorCode::InvalidArgument, "empty resource path");
        auto key = std::make_pair(kind, path);
        if (auto it = byPath_.find(key); it != byPath_.end()) { ++slots_[it->second].refs; ++stats_.cacheHits; return MakeHandle(it->second); }
        Payload payload;
        core::Status st = Build(kind, path, payload);
        if (!st) return Fail(kind, path, st.error().code, st.error().message, st.error().line);
        size_t idx = Allocate(); Slot& s = slots_[idx];
        s.alive = true; s.kind = kind; s.path = path; s.refs = 1; s.data = std::move(payload);
        byPath_[key] = idx; ++stats_.live; ++stats_.loads;
        return MakeHandle(idx);
    }

    // Registers in-memory data under a unique name (e.g. generated images). Fails if (kind, name) already exists.
    core::Result<Handle> Add(Kind kind, const std::string& name, Payload data) {
        if (name.empty()) return Fail(kind, name, core::ErrorCode::InvalidArgument, "empty resource name");
        if (!Matches(kind, data)) return Fail(kind, name, core::ErrorCode::InvalidArgument, "payload type does not match kind");
        auto key = std::make_pair(kind, name);
        if (byPath_.count(key)) return Fail(kind, name, core::ErrorCode::AlreadyExists, "resource '" + name + "' already exists");
        size_t idx = Allocate(); Slot& s = slots_[idx];
        s.alive = true; s.kind = kind; s.path = name; s.refs = 1; s.data = std::move(data);
        byPath_[key] = idx; ++stats_.live; ++stats_.loads;
        return MakeHandle(idx);
    }

    bool IsValid(Handle h) const { return Resolve(h) != nullptr; }
    size_t RefCount(Handle h) const { auto* s = Resolve(h); return s ? s->refs : 0; }
    // Adds a reference to an already-valid handle (for a second owner).
    core::Status AddRef(Handle h) { auto* s = ResolveMut(h); if (!s) return Stale(); ++s->refs; return core::Status::Ok(); }
    // Drops one reference; frees at zero. Stale/double unloads are errors, never silent.
    core::Status Unload(Handle h) {
        Slot* s = ResolveMut(h); if (!s) return Stale();
        if (--s->refs > 0) return core::Status::Ok();
        byPath_.erase(std::make_pair(s->kind, s->path));
        s->data = Payload{}; s->alive = false; s->path.clear(); ++s->generation; if (s->generation == 0) s->generation = 1;
        freeList_.push_back(h.index); --stats_.live; ++stats_.unloads;
        return core::Status::Ok();
    }
    // Force-frees everything regardless of reference counts (shutdown). Returns how many resources were still alive.
    size_t UnloadAll() {
        size_t n = stats_.live;
        for (size_t i = 0; i < slots_.size(); ++i) if (slots_[i].alive) { slots_[i].refs = 1; Unload(MakeHandle(i)); }
        return n;
    }

    const std::string* Path(Handle h) const { auto* s = Resolve(h); return s ? &s->path : nullptr; }
    const TextData* Text(Handle h) const { return Get<TextData>(h, Kind::Text); }
    const SceneData* Scene(Handle h) const { return Get<SceneData>(h, Kind::Scene); }
    const MaterialData* Material(Handle h) const { return Get<MaterialData>(h, Kind::Material); }
    const MeshData* Mesh(Handle h) const { return Get<MeshData>(h, Kind::Mesh); }
    const ImageData* Image(Handle h) const { return Get<ImageData>(h, Kind::Image); }
    const AnimationData* Animation(Handle h) const { return Get<AnimationData>(h, Kind::Animation); }

    const ResourceStats& Stats() const { return stats_; }
    const std::vector<Failure>& Failures() const { return failures_; }

    // The loader used to validate Scene resources (so custom component types can be registered).
    eng::SceneLoader& SceneValidator() { return sceneLoader_; }

private:
    struct Slot { std::uint32_t generation = 1; bool alive = false; Kind kind = Kind::Text; std::string path; size_t refs = 0; Payload data; };

    static bool Matches(Kind k, const Payload& p) {
        switch (k) { case Kind::Text: return std::holds_alternative<TextData>(p); case Kind::Scene: return std::holds_alternative<SceneData>(p); case Kind::Material: return std::holds_alternative<MaterialData>(p);
                     case Kind::Mesh: return std::holds_alternative<MeshData>(p); case Kind::Image: return std::holds_alternative<ImageData>(p); case Kind::Animation: return std::holds_alternative<AnimationData>(p); }
        return false;
    }
    static core::Status Stale() { return core::Status(core::ErrorCode::InvalidState, "stale or invalid resource handle"); }
    core::Result<Handle> Fail(Kind k, const std::string& path, core::ErrorCode c, const std::string& msg, int line = 0) {
        ++stats_.failures; if (failures_.size() >= 256) failures_.erase(failures_.begin());
        failures_.push_back({k, path, msg});
        return core::Result<Handle>(c, std::string(ToString(k)) + " '" + path + "': " + msg, line);
    }
    size_t Allocate() { if (!freeList_.empty()) { size_t i = freeList_.back(); freeList_.pop_back(); return i; } slots_.emplace_back(); return slots_.size() - 1; }
    Handle MakeHandle(size_t i) const { return Handle{(std::uint32_t)i, slots_[i].generation, slots_[i].kind}; }
    const Slot* Resolve(Handle h) const { if (h.generation == 0 || h.index >= slots_.size()) return nullptr; const Slot& s = slots_[h.index]; return s.alive && s.generation == h.generation && s.kind == h.kind ? &s : nullptr; }
    Slot* ResolveMut(Handle h) { return const_cast<Slot*>(Resolve(h)); }
    template <class T> const T* Get(Handle h, Kind k) const { auto* s = Resolve(h); return s && s->kind == k ? std::get_if<T>(&s->data) : nullptr; }

    core::Status Build(Kind kind, const std::string& path, Payload& out) {
        if (kind == Kind::Mesh) { auto m = parse::Mesh(path); if (!m) return m.status(); out = std::move(m.value()); return core::Status::Ok(); }
        if (!source_) return core::Status(core::ErrorCode::InvalidState, "no asset source configured");
        auto bytes = source_->Read(path); if (!bytes) return bytes.status();
        std::string text(bytes.value().begin(), bytes.value().end());
        switch (kind) {
            case Kind::Text: out = TextData{std::move(text)}; return core::Status::Ok();
            case Kind::Scene: {
                eng::World scratch; eng::SceneDesc d; std::string err;
                if (!sceneLoader_.LoadString(scratch, text, d, err)) { int line = 0; if (err.rfind("line ", 0) == 0) line = std::atoi(err.c_str() + 5); return core::Status(core::ErrorCode::ParseError, err, line); }
                out = SceneData{std::move(text), scratch.Actors().size(), d.views.size()}; return core::Status::Ok();
            }
            case Kind::Material: { auto m = parse::Material(text); if (!m) return m.status(); out = MaterialData{m.value()}; return core::Status::Ok(); }
            case Kind::Image: { auto i = parse::Image(bytes.value()); if (!i) return i.status(); out = std::move(i.value()); return core::Status::Ok(); }
            case Kind::Animation: { auto a = parse::Animation(text); if (!a) return a.status(); out = std::move(a.value()); return core::Status::Ok(); }
            default: break;
        }
        return core::Status(core::ErrorCode::Internal, "unhandled kind");
    }

    std::shared_ptr<IAssetSource> source_;
    std::vector<Slot> slots_; std::vector<size_t> freeList_;
    std::map<std::pair<Kind, std::string>, size_t> byPath_;
    ResourceStats stats_; std::vector<Failure> failures_;
    eng::SceneLoader sceneLoader_;
};

}  // namespace ue::resources
