#pragma once
// Software-rendered editor prototype (headless-testable; no native window).
//
// The scene text IS the document model: every structural/property edit re-serializes the scene, patches it, and
// loads the result into a fresh World through the strict transactional loader. A rejected edit therefore changes
// nothing, and Play/Stop/Undo are snapshot restores. Selection is tracked by actor name across rebuilds.
//
// Features: hierarchy, selection (by name/id or mouse pick), inspector (transform + component properties with
// validate-then-commit editing), load/save, undo/redo, play / pause / stop, and a rendered editor frame.
#include <algorithm>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include "eng/canvas.hpp"
#include "graphics/image_io.hpp"
#include "input/input.hpp"
#include "scene/scene.hpp"

namespace ue::editor {

enum class Mode { Edit, Play, Paused };

struct HierarchyRow { eng::ActorId id; std::string name; int depth; bool selected; };
struct Property { int component; std::string type; std::string key; std::string value; };
struct InspectorData { bool hasSelection = false; std::string name; pa::Vec3 position; int viewport = 0; std::string parent; std::vector<Property> properties; };

class Editor {
public:
    Editor() { NewScene(); }

    // ---- document
    void NewScene() { world_ = std::make_unique<eng::World>(); desc_ = eng::SceneDesc{}; BaseView(); selected_.clear(); undo_.clear(); redo_.clear(); mode_ = Mode::Edit; dirty_ = false; }
    core::Status LoadText(const std::string& text) {
        auto w = std::make_unique<eng::World>(); eng::SceneDesc d;
        auto st = scene::Load(*w, loader_, text, d); if (!st) return st;
        Commit(std::move(w), std::move(d), false); selected_.clear(); undo_.clear(); redo_.clear(); dirty_ = false; return core::Status::Ok();
    }
    core::Status LoadFile(const std::string& path) {
        auto w = std::make_unique<eng::World>(); eng::SceneDesc d;
        auto st = scene::LoadFile(*w, loader_, path, d); if (!st) return st;
        Commit(std::move(w), std::move(d), false); selected_.clear(); undo_.clear(); redo_.clear(); dirty_ = false; path_ = path; return core::Status::Ok();
    }
    core::Status Save(const std::string& path = "") {
        if (mode_ != Mode::Edit) return core::Status(core::ErrorCode::InvalidState, "stop play mode before saving");
        std::string p = path.empty() ? path_ : path; if (p.empty()) return core::Status(core::ErrorCode::InvalidArgument, "no path");
        auto st = scene::SaveFile(*world_, desc_, p); if (st) { path_ = p; dirty_ = false; } return st;
    }
    core::Result<std::string> Text() const { return scene::Serialize(*world_, desc_); }
    bool Dirty() const { return dirty_; }
    const eng::World& World() const { return *world_; }
    const eng::SceneDesc& Desc() const { return desc_; }

    // ---- hierarchy / selection
    std::vector<HierarchyRow> Hierarchy() const {
        std::vector<HierarchyRow> rows; auto all = world_->Actors();
        std::function<void(eng::Actor*, int)> walk = [&](eng::Actor* a, int depth) {
            rows.push_back({a->Id(), a->name, depth, a->name == selected_});
            for (auto* c : world_->Children(a->Id())) walk(c, depth + 1);
        };
        for (auto* a : all) if (a->Parent() == eng::kInvalidActor) walk(a, 0);
        return rows;
    }
    bool SelectByName(const std::string& n) { if (!world_->Find(n)) return false; selected_ = n; return true; }
    bool Select(eng::ActorId id) { auto* a = world_->FindById(id); if (!a) return false; selected_ = a->name; return true; }
    void ClearSelection() { selected_.clear(); }
    eng::Actor* Selected() const { return selected_.empty() ? nullptr : world_->Find(selected_); }

    // ---- inspector
    InspectorData Inspect() const {
        InspectorData d; auto* a = Selected(); if (!a) return d;
        d.hasSelection = true; d.name = a->name; d.position = a->transform.position; d.viewport = a->viewport;
        if (auto* p = world_->FindById(a->Parent())) d.parent = p->name;
        int i = 0;
        for (auto* c : a->Components()) {
            std::string line = scene::detail::Describe(*c); std::vector<std::string> tok; std::string e; eng::Tokenize(line, tok, e);
            for (size_t k = 1; k < tok.size(); ++k) { size_t eq = tok[k].find('='); if (eq != std::string::npos) d.properties.push_back({i, tok[0], tok[k].substr(0, eq), tok[k].substr(eq + 1)}); }
            ++i;
        }
        return d;
    }
    // Validate-then-commit: returns the loader's error and leaves the document untouched if the value is rejected.
    core::Status SetProperty(int component, const std::string& key, const std::string& value) {
        if (mode_ != Mode::Edit) return Busy();
        auto* a = Selected(); if (!a) return core::Status(core::ErrorCode::InvalidState, "nothing selected");
        auto comps = a->Components(); if (component < 0 || component >= (int)comps.size()) return core::Status(core::ErrorCode::OutOfRange, "component index out of range");
        std::string line = scene::detail::Describe(*comps[(size_t)component]);
        std::vector<std::string> tok; std::string e; eng::Tokenize(line, tok, e);
        bool found = false; std::string out = tok[0];
        for (size_t k = 1; k < tok.size(); ++k) {
            size_t eq = tok[k].find('='); std::string kk = tok[k].substr(0, eq);
            if (kk == key) { found = true; if (key == "line" || key == "title") { out += " " + kk + "=" + scene::detail::Q(value); continue; } out += " " + kk + "=" + Quote(value); }
            else out += " " + kk + "=" + Quote(tok[k].substr(eq + 1));
        }
        if (!found) return core::Status(core::ErrorCode::NotFound, "no property '" + key + "'");
        return Patch([&](std::vector<std::string>& lines) { return ReplaceComponentLine(lines, a->name, component, "  component " + out); });
    }
    core::Status SetPosition(const pa::Vec3& p) {
        if (mode_ != Mode::Edit) return Busy();
        auto* a = Selected(); if (!a) return core::Status(core::ErrorCode::InvalidState, "nothing selected");
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return core::Status(core::ErrorCode::InvalidArgument, "position must be finite");
        PushUndo(); a->transform.position = p; dirty_ = true; return core::Status::Ok();
    }
    core::Status Rename(const std::string& newName) {
        if (mode_ != Mode::Edit) return Busy();
        auto* a = Selected(); if (!a) return core::Status(core::ErrorCode::InvalidState, "nothing selected");
        if (newName.empty()) return core::Status(core::ErrorCode::InvalidArgument, "empty name");
        if (newName != a->name && world_->Find(newName)) return core::Status(core::ErrorCode::AlreadyExists, "name in use");
        PushUndo(); a->name = newName; selected_ = newName; dirty_ = true; return core::Status::Ok();
    }
    core::Status AddActor(const std::string& name, const pa::Vec3& pos) {
        if (mode_ != Mode::Edit) return Busy();
        if (name.empty() || world_->Find(name)) return core::Status(core::ErrorCode::AlreadyExists, "empty or duplicate name");
        if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(pos.z)) return core::Status(core::ErrorCode::InvalidArgument, "position must be finite");
        auto st = Patch([&](std::vector<std::string>& lines) { lines.push_back("actor " + scene::detail::Name(name) + " pos=" + scene::detail::V(pos) + " viewport=0"); return true; });
        if (st) { selected_ = name; }
        return st;
    }
    core::Status DeleteSelected() {
        if (mode_ != Mode::Edit) return Busy();
        auto* a = Selected(); if (!a) return core::Status(core::ErrorCode::InvalidState, "nothing selected");
        std::set<std::string> doomed; std::function<void(eng::ActorId)> collect = [&](eng::ActorId id) { if (auto* x = world_->FindById(id)) { doomed.insert(x->name); for (auto* c : world_->Children(id)) collect(c->Id()); } };
        collect(a->Id());
        auto st = Patch([&](std::vector<std::string>& lines) {
            std::vector<std::string> keep; bool skip = false;
            for (auto& l : lines) {
                if (l.rfind("actor ", 0) == 0) { std::vector<std::string> tok; std::string e; eng::Tokenize(l, tok, e); skip = tok.size() >= 2 && doomed.count(tok[1]); }
                if (!skip) keep.push_back(l);
            }
            lines = keep; return true; });
        if (st) { selected_.clear(); }
        return st;
    }
    bool Undo() { if (mode_ != Mode::Edit || undo_.empty()) return false; redo_.push_back(CurrentText()); Restore(undo_.back()); undo_.pop_back(); dirty_ = true; return true; }
    bool Redo() { if (mode_ != Mode::Edit || redo_.empty()) return false; undo_.push_back(CurrentText()); Restore(redo_.back()); redo_.pop_back(); dirty_ = true; return true; }

    // ---- play mode
    Mode GetMode() const { return mode_; }
    core::Status Play() {
        if (mode_ == Mode::Paused) { mode_ = Mode::Play; return core::Status::Ok(); }
        if (mode_ == Mode::Play) return core::Status::Ok();
        auto t = Text(); if (!t) return t.status();
        snapshot_ = t.value(); mode_ = Mode::Play; playTime_ = 0; return core::Status::Ok();
    }
    void Pause() { if (mode_ == Mode::Play) mode_ = Mode::Paused; }
    core::Status Stop() {
        if (mode_ == Mode::Edit) return core::Status::Ok();
        auto w = std::make_unique<eng::World>(); eng::SceneDesc d; auto st = scene::Load(*w, loader_, snapshot_, d);
        if (!st) return st;
        world_ = std::move(w); desc_ = std::move(d); mode_ = Mode::Edit; return core::Status::Ok();
    }
    void Update(float dt) { if (mode_ == Mode::Play && std::isfinite(dt) && dt > 0) { world_->Tick(dt); playTime_ += dt; } }
    float PlayTime() const { return playTime_; }

    // ---- viewport picking and input
    // Returns the id of the actor nearest to window pixel (px,py) inside the viewport, or kInvalidActor.
    eng::ActorId Pick(float px, float py, float radiusPx = 18.0f) const {
        eng::ActorId best = eng::kInvalidActor; float bd = radiusPx * radiusPx;
        for (auto* a : world_->Actors()) {
            if (a->viewport < 0 || (size_t)a->viewport >= desc_.views.size()) continue;
            const eng::View& v = ViewRect(a->viewport);
            if (px < v.x || py < v.y || px >= v.x + v.w || py >= v.y + v.h) continue;
            pa::Vec3 wp = a->transform.position;
            float dx = v.SX(wp.x) - px, dy = v.SY(wp.y) - py, d = dx * dx + dy * dy;
            if (d <= bd) { bd = d; best = a->Id(); }
        }
        return best;
    }
    // Call once per input step after InputSystem::BeginStep(): left click selects; Delete removes; Space toggles play.
    void ProcessInput(const input::InputSystem& in) {
        if (in.Mouse().Pressed(input::MouseButton::Left)) { auto id = Pick(in.Mouse().x, in.Mouse().y); if (id != eng::kInvalidActor) Select(id); else ClearSelection(); }
        if (in.Keyboard().Pressed(input::Key::Delete) && mode_ == Mode::Edit && Selected()) DeleteSelected();
        if (in.Keyboard().Pressed(input::Key::Space)) { if (mode_ == Mode::Edit) Play(); else if (mode_ == Mode::Play) Pause(); else Play(); }
        if (in.Keyboard().Pressed(input::Key::Escape)) Stop();
    }

    // ---- rendering: scene viewports on the left, hierarchy + inspector panel on the right.
    eng::Canvas Render(int width = 960, int height = 540) const {
        eng::Canvas cv(std::max(width, 320), std::max(height, 200));
        cv.Clear({0.08f, 0.08f, 0.1f});
        const int panelW = 260; int sceneW = cv.Width() - panelW;
        std::vector<eng::View> views;
        for (size_t i = 0; i < desc_.views.size(); ++i) views.push_back(ViewRect((int)i));
        for (auto& v : views) { cv.SetClip({v.x, v.y, v.x + v.w, v.y + v.h}); }
        cv.ResetClip();
        world_->Draw(cv, views);
        if (auto* a = Selected()) if (a->viewport >= 0 && (size_t)a->viewport < views.size()) {
            const eng::View& v = views[(size_t)a->viewport]; pa::Vec3 wp = a->transform.position;
            cv.RingCircle(v.SX(wp.x), v.SY(wp.y), 16, 2, {1, 0.85f, 0.2f});
        }
        cv.FillRect(sceneW, 0, panelW, cv.Height(), {0.12f, 0.12f, 0.15f});
        cv.FillRect(sceneW, 0, 1, cv.Height(), {0.3f, 0.3f, 0.35f});
        const char* ms = mode_ == Mode::Edit ? "EDIT" : mode_ == Mode::Play ? "PLAY" : "PAUSED";
        cv.FillRect(sceneW + 1, 0, panelW - 1, 18, mode_ == Mode::Edit ? eng::Color{0.15f, 0.25f, 0.4f} : mode_ == Mode::Play ? eng::Color{0.15f, 0.4f, 0.2f} : eng::Color{0.45f, 0.35f, 0.1f});
        cv.Text(sceneW + 8, 5, std::string("MODE ") + ms + (dirty_ ? " *" : ""), 1, {1, 1, 1});
        int y = 26; cv.Text(sceneW + 8, y, "HIERARCHY", 1, {0.6f, 0.7f, 0.9f}); y += 12;
        for (auto& r : Hierarchy()) {
            if (y > cv.Height() / 2) break;
            if (r.selected) cv.FillRect(sceneW + 4, y - 2, panelW - 8, 10, {0.25f, 0.3f, 0.5f});
            cv.Text(sceneW + 8 + r.depth * 8, y, Upper(r.name), 1, {0.9f, 0.9f, 0.9f}); y += 11;
        }
        y = cv.Height() / 2 + 6; cv.Text(sceneW + 8, y, "INSPECTOR", 1, {0.6f, 0.7f, 0.9f}); y += 12;
        auto d = Inspect();
        if (!d.hasSelection) cv.Text(sceneW + 8, y, "NOTHING SELECTED", 1, {0.6f, 0.6f, 0.6f});
        else {
            char b[96]; std::snprintf(b, sizeof b, "POS %.2f %.2f %.2f", d.position.x, d.position.y, d.position.z);
            cv.Text(sceneW + 8, y, Upper(d.name), 1, {1, 1, 1}); y += 11; cv.Text(sceneW + 8, y, b, 1, {0.8f, 0.8f, 0.8f}); y += 11;
            for (auto& p : d.properties) { if (y > cv.Height() - 10) break; cv.Text(sceneW + 8, y, Upper(p.key + " " + p.value).substr(0, 60), 1, {0.7f, 0.8f, 0.7f}); y += 10; }
        }
        return cv;
    }
    core::Status SavePng(const std::string& path, int w = 960, int h = 540) const {
        eng::Canvas cv = Render(w, h); graphics::Image8 im; im.width = cv.Width(); im.height = cv.Height(); im.rgb.assign(cv.Data(), cv.Data() + (size_t)cv.Width() * cv.Height() * 3);
        auto png = graphics::EncodePng(im); if (!png) return png.status(); return graphics::WriteFile(path, png.value());
    }
    eng::SceneLoader& Loader() { return loader_; }

private:
    static std::string Upper(std::string s) { for (auto& c : s) c = (char)std::toupper((unsigned char)c); return s; }
    static std::string Quote(const std::string& v) { bool bare = !v.empty(); for (char c : v) if (std::isspace((unsigned char)c) || c == '"' || c == '#' || c == '\\') bare = false; return bare ? v : scene::detail::Q(v); }
    static core::Status Busy() { return core::Status(core::ErrorCode::InvalidState, "editing is disabled outside Edit mode"); }
    void BaseView() { eng::View v; v.x = 0; v.y = 0; v.w = 700; v.h = 540; v.cx = 0; v.cy = 3; v.ppu = 40; desc_.views.assign(1, v); desc_.render.width = 960; desc_.render.height = 540; }
    // Views are laid out inside the editor's scene area (everything left of the panel) regardless of scene size.
    eng::View ViewRect(int i) const { eng::View v = desc_.views[(size_t)i]; if (desc_.views.size() == 1) { v.x = 0; v.y = 0; v.w = 700; v.h = 540; } return v; }
    // History entries are scene text plus a trailing "#@sel <name>" comment line recording the selection.
    std::string CurrentText() const { auto t = Text(); return t ? t.value() + "#@sel " + selected_ + "\n" : std::string(); }
    void PushUndo() { auto t = CurrentText(); if (!t.empty()) { undo_.push_back(t); if (undo_.size() > 100) undo_.erase(undo_.begin()); redo_.clear(); } }
    void Restore(const std::string& text) {
        auto w = std::make_unique<eng::World>(); eng::SceneDesc d;
        if (!scene::Load(*w, loader_, text, d)) return;
        world_ = std::move(w); desc_ = std::move(d);
        size_t k = text.rfind("#@sel "); selected_.clear();
        if (k != std::string::npos) { size_t e = text.find('\n', k); std::string n = text.substr(k + 6, e == std::string::npos ? std::string::npos : e - k - 6); if (world_->Find(n)) selected_ = n; }
    }
    void Commit(std::unique_ptr<eng::World> w, eng::SceneDesc d, bool) { world_ = std::move(w); desc_ = std::move(d); mode_ = Mode::Edit; }
    // Applies `edit` to the serialized lines and loads the result; only a successful load replaces the document.
    template <class F> core::Status Patch(F edit) {
        auto t = Text(); if (!t) return t.status();
        std::vector<std::string> lines; { size_t i = 0; const std::string& s = t.value(); while (i < s.size()) { size_t j = s.find('\n', i); if (j == std::string::npos) j = s.size(); lines.push_back(s.substr(i, j - i)); i = j + 1; } }
        if (!edit(lines)) return core::Status(core::ErrorCode::Internal, "could not locate component in document");
        std::string joined; for (auto& l : lines) joined += l + "\n";
        auto w = std::make_unique<eng::World>(); eng::SceneDesc d; auto st = scene::Load(*w, loader_, joined, d); if (!st) return st;
        { std::string cur = CurrentText(); undo_.push_back(cur); if (undo_.size() > 100) undo_.erase(undo_.begin()); } redo_.clear(); world_ = std::move(w); desc_ = std::move(d); dirty_ = true; return core::Status::Ok();
    }
    static bool ReplaceComponentLine(std::vector<std::string>& lines, const std::string& actor, int comp, const std::string& newLine) {
        int idx = -1; bool in = false;
        for (auto& l : lines) {
            if (l.rfind("actor ", 0) == 0) { std::vector<std::string> tok; std::string e; eng::Tokenize(l, tok, e); in = tok.size() >= 2 && tok[1] == actor; idx = -1; continue; }
            if (in && l.rfind("  component ", 0) == 0 && ++idx == comp) { l = newLine; return true; }
        }
        return false;
    }

    eng::SceneLoader loader_;
    std::unique_ptr<eng::World> world_; eng::SceneDesc desc_;
    std::string selected_, path_, snapshot_; std::vector<std::string> undo_, redo_;
    Mode mode_ = Mode::Edit; bool dirty_ = false; float playTime_ = 0;
};

}  // namespace ue::editor
