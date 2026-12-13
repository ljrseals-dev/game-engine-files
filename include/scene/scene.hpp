#pragma once
// Scene IO on top of eng::SceneLoader: Status-based load, deterministic text serialization and file save.
//
// Serialize() emits exactly the dialect the loader accepts, so Load(Serialize(x)) reproduces the same actors,
// components, parents, views and settings. Floats are written with %.9g (exact float round trip).
// Only state expressible in the scene format is saved (initial configuration, not live simulation state).
#include <cstdio>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>
#include "core/result.hpp"
#include "eng/scene.hpp"

namespace ue::scene {

struct LoadedScene { eng::SceneDesc desc; };

namespace detail {
inline std::string F(float v) { char b[48]; std::snprintf(b, sizeof b, "%.9g", (double)v); return b; }
inline std::string V(const pa::Vec3& v) { return F(v.x) + "," + F(v.y) + "," + F(v.z); }
inline std::string B(bool b) { return b ? "1" : "0"; }
inline std::string Q(const std::string& s) {
    std::string o = "\"";
    for (char c : s) { if (c == '"' || c == '\\') o += '\\'; o += c; }
    return o + "\"";
}
inline std::string Name(const std::string& s) {  // bare token when safe, otherwise quoted
    bool bare = !s.empty();
    for (char c : s) if (std::isspace((unsigned char)c) || c == '"' || c == '#' || c == '=' || c == '\\') bare = false;
    return bare ? s : Q(s);
}
// Returns the "component ..." line for a known component type, or "" if the type has no scene representation.
inline std::string Describe(const eng::Component& base) {
    using namespace eng;
    std::ostringstream o;
    if (auto* c = dynamic_cast<const BallComponent*>(&base))
        o << "Ball gravity=" << F(c->gravity) << " restitution=" << F(c->restitution) << " floor=" << F(c->floorY) << " radius=" << F(c->radius)
          << " min_bounce=" << F(c->minBounce) << " launch_speed=" << F(c->launchSpeed) << " x_min=" << F(c->xMin) << " x_max=" << F(c->xMax) << " vel=" << V(c->vel);
    else if (auto* c = dynamic_cast<const TailComponent*>(&base))
        o << "Tail segments=" << c->segments << " iterations=" << c->iterations << " seg_len=" << F(c->segLen) << " damping=" << F(c->damping) << " gravity=" << V(c->gravity);
    else if (auto* c = dynamic_cast<const FlockComponent*>(&base))
        o << "Flock count=" << c->count << " seed=" << (long long)c->seed << " bounds=" << V(c->bounds) << " max_speed=" << F(c->params.maxSpeed)
          << " radius=" << F(c->params.radius) << " sep_radius=" << F(c->params.sepRadius);
    else if (auto* c = dynamic_cast<const WalkerComponent*>(&base))
        o << "Walker speed=" << F(c->speed) << " stride=" << F(c->stride) << " stance_frac=" << F(c->stanceFrac) << " step_height=" << F(c->stepHeight)
          << " hip_height=" << F(c->hipHeight) << " body_x=" << F(c->bodyX) << " thigh=" << F(c->legParams.thigh) << " calf=" << F(c->legParams.calf)
          << " ankle_height=" << F(c->legParams.ankleHeight);
    else if (auto* c = dynamic_cast<const LissajousMover*>(&base))
        o << "Lissajous center=" << V(c->center) << " ax=" << F(c->ax) << " ay=" << F(c->ay) << " fx=" << F(c->fx) << " fy=" << F(c->fy) << " phase=" << F(c->phase);
    else if (auto* c = dynamic_cast<const HudComponent*>(&base)) {
        o << "Hud title=" << Q(c->title);
        for (auto& l : c->staticLines) o << " line=" << Q(l);
    } else if (auto* c = dynamic_cast<const CharacterComponent*>(&base))
        o << "Character gravity=" << F(c->gravity) << " move_speed=" << F(c->moveSpeed) << " jump_speed=" << F(c->jumpSpeed) << " floor=" << F(c->floorY)
          << " radius=" << F(c->radius) << " attach_tail=" << B(c->attachTail) << " tail_segments=" << c->tailSegments << " tail_seg_len=" << F(c->tailSegLen)
          << " tail_damping=" << F(c->tailDamping);
    else return "";
    return o.str();
}
}  // namespace detail

// Text form of a world + scene description. Fails (without output) if an actor carries a component that cannot be
// represented in the scene format, so nothing is ever silently dropped.
inline core::Result<std::string> Serialize(const eng::World& world, const eng::SceneDesc& desc) {
    using namespace detail;
    std::ostringstream o;
    o << "# Unrealistic Engine scene (generated)\n";
    o << "world fixed_dt=" << F(world.fixedDt) << " max_substeps=" << world.maxSubSteps << "\n";
    const eng::RenderSettings& r = desc.render;
    o << "render width=" << r.width << " height=" << r.height << " frames=" << r.frames << " steps=" << r.simStepsPerFrame << " delay=" << r.delayCs;
    if (!desc.title.empty()) o << " title=" << Q(desc.title);
    o << "\n";
    for (size_t i = 0; i < desc.views.size(); ++i) {
        const eng::View& v = desc.views[i];
        o << "view " << i << " x=" << v.x << " y=" << v.y << " w=" << v.w << " h=" << v.h << " cx=" << F(v.cx) << " cy=" << F(v.cy) << " ppu=" << F(v.ppu) << " grid=" << B(v.grid) << "\n";
    }
    // Parents before children, otherwise by id.
    std::vector<eng::Actor*> all = world.Actors(), order;
    std::set<eng::ActorId> done;
    std::function<void(eng::Actor*)> emit = [&](eng::Actor* a) {
        if (done.count(a->Id())) return;
        if (a->Parent() != eng::kInvalidActor) if (auto* p = world.FindById(a->Parent())) emit(p);
        done.insert(a->Id()); order.push_back(a);
    };
    for (auto* a : all) emit(a);
    std::set<std::string> names;
    for (auto* a : order) {
        if (!names.insert(a->name).second) return core::Result<std::string>(core::ErrorCode::InvalidState, "duplicate actor name '" + a->name + "' cannot be saved");
        o << "actor " << Name(a->name) << " pos=" << V(a->transform.position) << " viewport=" << a->viewport;
        if (a->Parent() != eng::kInvalidActor) if (auto* p = world.FindById(a->Parent())) o << " parent=" << Name(p->name);
        o << "\n";
        for (auto& c : a->Components()) {
            std::string d = Describe(*c);
            if (d.empty()) return core::Result<std::string>(core::ErrorCode::Unsupported, "actor '" + a->name + "' has a component with no scene representation");
            o << "  component " << d << "\n";
        }
    }
    return o.str();
}

inline core::Status Load(eng::World& world, const eng::SceneLoader& loader, const std::string& text, eng::SceneDesc& desc) {
    std::string err;
    if (loader.LoadString(world, text, desc, err)) return core::Status::Ok();
    int line = 0;
    if (err.rfind("line ", 0) == 0) { line = std::atoi(err.c_str() + 5); size_t c = err.find(": "); if (c != std::string::npos) err = err.substr(c + 2); }
    return core::Status(core::ErrorCode::ParseError, err, line);
}

inline core::Status LoadFile(eng::World& world, const eng::SceneLoader& loader, const std::string& path, eng::SceneDesc& desc) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return core::Status(core::ErrorCode::IoError, "cannot open '" + path + "'");
    std::ostringstream ss; ss << f.rdbuf();
    if (f.bad()) return core::Status(core::ErrorCode::IoError, "read error on '" + path + "'");
    return Load(world, loader, ss.str(), desc);
}

// Writes to `path`.tmp then renames, so a failed write never truncates an existing scene.
inline core::Status SaveFile(const eng::World& world, const eng::SceneDesc& desc, const std::string& path) {
    auto text = Serialize(world, desc);
    if (!text) return text.status();
    std::string tmp = path + ".tmp";
    { std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
      if (!f) return core::Status(core::ErrorCode::IoError, "cannot write '" + tmp + "'");
      f << text.value(); f.flush();
      if (!f) { f.close(); std::remove(tmp.c_str()); return core::Status(core::ErrorCode::IoError, "write failed for '" + tmp + "'"); } }
    std::remove(path.c_str());
    if (std::rename(tmp.c_str(), path.c_str()) != 0) { std::remove(tmp.c_str()); return core::Status(core::ErrorCode::IoError, "cannot rename onto '" + path + "'"); }
    return core::Status::Ok();
}

}  // namespace ue::scene
