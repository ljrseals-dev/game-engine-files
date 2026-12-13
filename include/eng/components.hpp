#pragma once
// Ready-made components that wrap the pa:: procedural modules and know how to draw themselves.
#include <cstdio>
#include <deque>
#include <functional>
#include "core/types.hpp"
#include "eng/core.hpp"

namespace eng {

inline std::string Fmt(const char* f, double v) { char b[64]; std::snprintf(b, sizeof b, f, v); return b; }

// Moves its actor along a Lissajous path (a stand-in for gameplay/animation driving a root).
class LissajousMover : public Component {
public:
    pa::Vec3 center;
    float ax = 3, ay = 1.5f, fx = 0.4f, fy = 0.8f, phase = 0;
    LissajousMover() { tickGroup = TickGroup::PrePhysics; }
    void Tick(float dt) override {
        t_ += dt;
        GetOwner()->transform.position =
            center + pa::Vec3{ax * std::sin(2 * pa::kPi * fx * t_ + phase), ay * std::sin(2 * pa::kPi * fy * t_), 0};
    }
    uint64_t StateHash() const override { ue::core::Hasher h; h.Value(t_); return h.Digest(); }
private:
    float t_ = 0;
};

// Bouncing cartoon ball: gravity + floor bounce, underdamped spring drives squash/stretch.
class BallComponent : public Component {
public:
    float gravity = -22, restitution = 0.82f, floorY = 0, radius = 0.55f;
    float minBounce = 6, launchSpeed = 14, xMin = -4.6f, xMax = 4.6f;
    pa::Vec3 vel{1.6f, 0, 0};
    pa::Spring<float> squash;
    float deform = 1;  // scale along the squash axis (read by HUDs)
    float speed = 0;

    BallComponent() { squash.SetDamping(520, 0.22f); }
    void Tick(float dt) override {
        pa::Vec3& p = GetOwner()->transform.position;
        vel.y += gravity * dt;
        p += vel * dt;
        if (p.x > xMax) { p.x = xMax; vel.x = -vel.x; }
        if (p.x < xMin) { p.x = xMin; vel.x = -vel.x; }
        float goal = 0;
        sinceImpact_ += dt;
        if (p.y - radius <= floorY && vel.y < 0) {
            p.y = floorY + radius;
            float impact = -vel.y;
            vel.y = impact * restitution;
            if (vel.y < minBounce) vel.y = launchSpeed;  // keep the loop lively
            squash.x = -pa::Clamp(impact * 0.03f, 0.12f, 0.45f);
            squash.v = 0;
            sinceImpact_ = 0;
        } else {
            goal = pa::SquashStretch(vel, 16.0f, 1.45f).along - 1.0f;
        }
        squash.Step(goal, dt);
        deform = 1.0f + squash.x;
        speed = vel.Length();
        axisAngle_ = sinceImpact_ < 0.18f ? pa::kPi * 0.5f : std::atan2(vel.y, vel.x);
        trail_.push_back(p);
        if (trail_.size() > 10) trail_.pop_front();
    }
    void Draw(Canvas& cv, const View& v) override {
        const pa::Vec3& p = GetOwner()->transform.position;
        float fy = v.SY(floorY);
        cv.FillRect(v.x, (int)fy, v.w, v.y + v.h - (int)fy, col::Grid(), 0.05f);
        cv.Line((float)v.x, fy, (float)(v.x + v.w), fy, 2, col::Dim(), 0.6f);
        float h = std::max(0.0f, p.y - radius - floorY), sh = 1.0f / (1.0f + h * 0.5f);
        cv.FillEllipse(v.SX(p.x), fy + 4, radius * v.ppu * 1.2f * sh, radius * v.ppu * 0.22f * sh, 0, col::Black(), 0.35f);
        for (size_t i = 0; i < trail_.size(); ++i)
            cv.FillCircle(v.SX(trail_[i].x), v.SY(trail_[i].y), radius * v.ppu * 0.8f, col::Coral(), 0.025f * (float)(i + 1));
        float along = deform, perp = 1.0f / std::sqrt(std::max(along, 0.2f));
        float sx = v.SX(p.x), sy = v.SY(p.y), ang = -axisAngle_;
        cv.FillEllipse(sx, sy, radius * along * v.ppu, radius * perp * v.ppu, ang, col::Coral());
        cv.FillCircle(sx - radius * v.ppu * 0.3f, sy - radius * v.ppu * 0.3f, radius * v.ppu * 0.2f, RGB(255, 200, 180), 0.6f);
        if (speed > 0.5f) {
            float k = 0.12f * v.ppu;
            cv.Line(sx, sy, sx + vel.x * k, sy - vel.y * k, 2, col::Gold(), 0.9f);
        }
    }
    uint64_t StateHash() const override {
        ue::core::Hasher h; h.Value(vel); h.Value(squash.x); h.Value(squash.v); h.Value(deform); return h.Digest();
    }
private:
    std::deque<pa::Vec3> trail_;
    float sinceImpact_ = 9, axisAngle_ = 0;
};

// Verlet tail pinned to its actor (distance-constrained chain).
class TailComponent : public Component {
public:
    pa::VerletChain chain;
    int segments = 9, iterations = 10;
    float segLen = 0.42f;
    pa::Vec3 gravity{0, -2.5f, 0};
    float damping = 0.985f;

    void BeginPlay() override {
        chain.Init(GetOwner()->transform.position, {-1, 0, 0}, segments + 1, segLen);
        chain.gravity = gravity;
        chain.damping = damping;
    }
    void Tick(float dt) override {
        chain.Step(GetOwner()->transform.position, dt, iterations);
        if (++n_ % 3 == 0) { hist_.push_back(chain.p); if (hist_.size() > 6) hist_.pop_front(); }
    }
    void Draw(Canvas& cv, const View& v) override {
        if (chain.p.empty()) return;  // not begun yet (Draw before the first Step)
        for (size_t h = 0; h < hist_.size(); ++h)
            for (size_t i = 1; i < hist_[h].size(); ++i)
                cv.Line(v.SX(hist_[h][i - 1].x), v.SY(hist_[h][i - 1].y), v.SX(hist_[h][i].x), v.SY(hist_[h][i].y), 2, col::Teal(), 0.07f * (float)(h + 1));
        for (size_t i = 1; i < chain.p.size(); ++i)
            cv.Line(v.SX(chain.p[i - 1].x), v.SY(chain.p[i - 1].y), v.SX(chain.p[i].x), v.SY(chain.p[i].y), 3, col::Gold());
        for (size_t i = 1; i < chain.p.size(); ++i) {
            cv.FillCircle(v.SX(chain.p[i].x), v.SY(chain.p[i].y), 5.0f, col::Gold());
            cv.FillCircle(v.SX(chain.p[i].x), v.SY(chain.p[i].y), 2.8f, col::Bg());
        }
        cv.FillCircle(v.SX(chain.p[0].x), v.SY(chain.p[0].y), 9, col::Coral());
    }
    uint64_t StateHash() const override {
        ue::core::Hasher h; for (auto& p : chain.p) h.Value(p); return h.Digest();
    }
private:
    std::deque<std::vector<pa::Vec3>> hist_;
    int n_ = 0;
};

// Boids confined to a soft box on the z=0 plane, with fading trails.
class FlockComponent : public Component {
public:
    std::vector<pa::Boid> boids;
    pa::BoidParams params;
    int count = 60;
    uint32_t seed = 1;
    pa::Vec3 bounds{5.0f, 2.9f, 0};
    float avgSpeed = 0;

    FlockComponent() { params.maxSpeed = 3.2f; params.radius = 2.2f; params.sepRadius = 0.6f; }
    void BeginPlay() override {
        boids.clear(); trails_.assign((size_t)count, {});
        for (int i = 0; i < count; ++i) {
            uint32_t s = seed * 7919u + (uint32_t)i * 13u;
            pa::Vec3 p{(pa::Hash01(s) * 2 - 1) * bounds.x * 0.8f, (pa::Hash01(s + 1) * 2 - 1) * bounds.y * 0.8f, 0};
            pa::Vec3 v{pa::Hash01(s + 2) * 2 - 0.4f, pa::Hash01(s + 3) * 2 - 1, 0};
            boids.push_back({p, v * 1.5f});
        }
    }
    void Tick(float dt) override {
        pa::StepBoids(boids, params, dt);
        float sum = 0;
        for (size_t i = 0; i < boids.size(); ++i) {
            pa::Boid& b = boids[i];
            b.p.z = 0; b.v.z = 0;
            float k = 24 * dt;  // soft walls
            if (b.p.x > bounds.x) b.v.x -= k * (b.p.x - bounds.x + 0.3f);
            if (b.p.x < -bounds.x) b.v.x += k * (-bounds.x - b.p.x + 0.3f);
            if (b.p.y > bounds.y) b.v.y -= k * (b.p.y - bounds.y + 0.3f);
            if (b.p.y < -bounds.y) b.v.y += k * (-bounds.y - b.p.y + 0.3f);
            b.v = pa::ClampLength(b.v, params.maxSpeed);
            sum += b.v.Length();
            if (n_ % 2 == 0) { trails_[i].push_back(b.p); if (trails_[i].size() > 14) trails_[i].pop_front(); }
        }
        ++n_;
        avgSpeed = boids.empty() ? 0 : sum / (float)boids.size();
    }
    void Draw(Canvas& cv, const View& v) override {
        for (auto& tr : trails_)
            for (size_t i = 1; i < tr.size(); ++i)
                cv.Line(v.SX(tr[i - 1].x), v.SY(tr[i - 1].y), v.SX(tr[i].x), v.SY(tr[i].y), 2, col::Teal(), 0.5f * (float)i / (float)tr.size());
        for (auto& b : boids) {
            pa::Vec3 d = b.v.Normalized();
            float sx = v.SX(b.p.x), sy = v.SY(b.p.y), dx = d.x, dy = -d.y, px = -dy, py = dx;
            Color c = Mix(col::Coral(), col::Gold(), pa::Clamp(b.v.Length() / params.maxSpeed - 0.4f, 0.0f, 1.0f) * 1.2f);
            cv.Triangle(sx + dx * 8, sy + dy * 8, sx - dx * 6 + px * 4.5f, sy - dy * 6 + py * 4.5f, sx - dx * 6 - px * 4.5f, sy - dy * 6 - py * 4.5f, c);
        }
    }
    uint64_t StateHash() const override {
        ue::core::Hasher h; for (auto& b : boids) { h.Value(b.p); h.Value(b.v); } return h.Digest();
    }
private:
    std::vector<std::deque<pa::Vec3>> trails_;
    int n_ = 0;
};

// Two-legged walker on rolling terrain: gait -> pelvis solver -> two-bone leg IK with foot tilt.
class WalkerComponent : public Component {
public:
    struct Foot { pa::LegResult leg; pa::Vec3 sole; bool stance = true; };
    Foot feet[2];
    pa::LegParams legParams{0.55f, 0.55f, 0.08f};
    pa::PelvisSolver pelvis;
    pa::Vec3 hip;
    float speed = 1.4f, stride = 0.7f, stanceFrac = 0.6f, stepHeight = 0.3f, hipHeight = 0.95f;
    float bodyX = -5.5f, phase = 0, period = 12, footTiltDeg = 0;

    static float W1() { return 2 * pa::kPi * 2 / 12; }
    static float W2() { return 2 * pa::kPi * 5 / 12; }
    static float Terrain(float x) { return 0.26f * std::sin(W1() * x) + 0.10f * std::sin(W2() * x + 1.0f); }  // period 12
    static pa::Vec3 Normal(float x) {
        float dy = 0.26f * W1() * std::cos(W1() * x) + 0.10f * W2() * std::cos(W2() * x + 1.0f);
        return pa::Vec3{-dy, 1, 0}.Normalized();
    }
    void BeginPlay() override { pelvis.maxDrop = 0.5f; pelvis.maxRise = 0.4f; pelvis.halfLife = 0.12f; }
    void Tick(float dt) override {
        t_ += dt;
        bodyX += speed * dt;
        if (bodyX > period * 0.5f) bodyX -= period;
        const float D = 2 * stride;
        phase += speed * dt / D;
        phase -= std::floor(phase);

        pa::Vec3 anim[2]; pa::GroundHit gh[2]; float w[2], delta[2];
        for (int i = 0; i < 2; ++i) {
            float p = phase + 0.5f * (float)i; p -= std::floor(p);
            float xr, lift = 0;
            feet[i].stance = p < stanceFrac;
            if (feet[i].stance) { xr = stanceFrac * stride - p * D; w[i] = 1; }
            else {
                float u = (p - stanceFrac) / (1 - stanceFrac);
                xr = pa::Lerp(-stanceFrac * stride, stanceFrac * stride, pa::SmoothStep(0, 1, u));
                lift = stepHeight * std::sin(pa::kPi * u);
                w[i] = 1 - 0.5f * std::sin(pa::kPi * u);
            }
            float x = bodyX + xr;
            pa::Vec3 n = Normal(x);
            anim[i] = {x, legParams.ankleHeight + lift, 0};
            gh[i].hit = true; gh[i].point = {x, Terrain(x) + lift, 0}; gh[i].normal = n;
            delta[i] = (Terrain(x) + legParams.ankleHeight * n.y) - legParams.ankleHeight;
        }
        float off = pelvis.Update(delta[0], delta[1], dt);
        hip = {bodyX, hipHeight + off, 0};
        GetOwner()->transform.position = hip;
        for (int i = 0; i < 2; ++i) {
            feet[i].leg = pa::SolveLeg(hip, anim[i], gh[i], {0, 1, 0}, {1, 0, 0}, legParams, w[i]);
            feet[i].sole = feet[i].leg.ankle - feet[i].leg.footRot.Rotate({0, 1, 0}) * legParams.ankleHeight;
        }
        footTiltDeg = std::max(feet[0].leg.footRot.Angle(), feet[1].leg.footRot.Angle()) * 180.0f / pa::kPi;
    }
    float PelvisOffset() const { return pelvis.offset; }
    void Draw(Canvas& cv, const View& v) override {
        for (int sx = v.x; sx < v.x + v.w; sx += 3) {
            float wx0 = v.cx + (sx - (v.x + v.w * 0.5f)) / v.ppu, wx1 = wx0 + 3.0f / v.ppu;
            float y0 = v.SY(Terrain(wx0)), y1 = v.SY(Terrain(wx1));
            cv.FillRect(sx, (int)y0, 3, v.y + v.h - (int)y0, col::Teal(), 0.07f);
            cv.Line((float)sx, y0, (float)(sx + 3), y1, 2.5f, col::Teal(), 0.9f);
        }
        float breath = pa::Breathing((float)t_, 0.4f, 0.05f);
        float hx = v.SX(hip.x), hy = v.SY(hip.y);
        float chestY = hy - (0.55f + breath) * v.ppu;
        cv.Line(hx, hy, hx, chestY, 5, col::Coral());
        cv.FillCircle(hx, chestY - 0.22f * v.ppu, 0.2f * v.ppu, col::Coral());
        cv.FillCircle(hx + 0.07f * v.ppu, chestY - 0.25f * v.ppu, 2.2f, col::Bg());
        for (int i = 0; i < 2; ++i) {
            const Foot& f = feet[i];
            float alpha = i == 0 ? 1.0f : 0.6f;
            float kx = v.SX(f.leg.knee.x), ky = v.SY(f.leg.knee.y), ax = v.SX(f.leg.ankle.x), ay = v.SY(f.leg.ankle.y);
            cv.Line(hx, hy, kx, ky, 4, col::Gold(), alpha);
            cv.Line(kx, ky, ax, ay, 4, col::Gold(), alpha);
            cv.FillCircle(kx, ky, 4.5f, col::Gold(), alpha);
            pa::Vec3 fw = f.leg.footRot.Rotate({1, 0, 0});
            float sx = v.SX(f.sole.x), sy = v.SY(f.sole.y);
            cv.Line(sx - fw.x * 0.12f * v.ppu, sy + fw.y * 0.12f * v.ppu, sx + fw.x * 0.24f * v.ppu, sy - fw.y * 0.24f * v.ppu, 4, col::Coral(), alpha);
            cv.Line(sx - fw.x * 0.12f * v.ppu, sy + fw.y * 0.12f * v.ppu, ax, ay, 3, col::Gold(), alpha);
            if (f.stance) cv.RingCircle(sx, sy, 7, 1.5f, col::Teal(), 0.8f);
        }
        cv.FillCircle(hx, hy, 6, col::Coral());
    }
    uint64_t StateHash() const override {
        ue::core::Hasher h; h.Value(bodyX); h.Value(phase); h.Value(hip); h.Value(pelvis.offset);
        for (auto& f : feet) { h.Value(f.leg.knee); h.Value(f.leg.ankle); } return h.Digest();
    }
private:
    double t_ = 0;
};

// Screen-space labels with live values, like a debug HUD.
class HudComponent : public Component {
public:
    std::string title;
    std::vector<std::function<std::string()>> lines;
    std::vector<std::string> staticLines;  // literal lines (as loaded from / saved to scene files)
    HudComponent() { tickEnabled = false; }
    void Draw(Canvas& cv, const View& v) override {
        cv.Text(v.x + 10, v.y + 8, title, 2, col::Text());
        cv.FillRect(v.x + 10, v.y + 21, Canvas::TextWidth(title, 2), 1, col::Dim(), 0.7f);
        int y = v.y + 28;
        for (auto& f : lines) { cv.Text(v.x + 10, y, f(), 2, col::Dim()); y += 12; }
    }
};

// ============================================================
// CharacterComponent — full game-loop character simulation
// Idle / Run / Jump / Land state machine + velocity squash-stretch
// + spring recovery. Optional scarf/tail (Verlet chain) attachment.
// ============================================================
enum class AnimState { Idle, Run, Jump, Land };

class CharacterComponent : public Component {
public:
    // Physics
    float gravity     = -22.0f;
    float moveSpeed   = 6.0f;
    float jumpSpeed   = 9.0f;
    float floorY      = 0.0f;
    float radius      = 0.45f;   // body collision radius

    // Driven by gameplay / AI each frame
    float inputX      = 0.0f;    // -1 … +1
    bool  wantJump    = false;

    // Read-only state for HUD / other systems
    AnimState state   = AnimState::Idle;
    float     animTime = 0.0f;
    int       frameIndex = 0;
    bool      grounded = true;
    pa::Vec3  vel{0, 0, 0};
    float     scaleX  = 1.0f;
    float     scaleY  = 1.0f;

    // Optional secondary motion (scarf / cape / tail)
    bool  attachTail  = true;
    int   tailSegments = 7;
    float tailSegLen  = 0.28f;
    float tailDamping = 0.97f;

    CharacterComponent() { tickGroup = TickGroup::Physics; }

    void BeginPlay() override {
        if (attachTail) {
            tail_.Init(GetOwner()->transform.position + pa::Vec3{0, 0.3f, 0},
                       {-1, 0, 0}, tailSegments + 1, tailSegLen);
            tail_.gravity = {0, -3.5f, 0};
            tail_.damping = tailDamping;
        }
    }

    void TriggerJump(float speed = -1.0f) {
        if (grounded) {
            vel.y = (speed > 0) ? speed : jumpSpeed;
            grounded = false;
            state = AnimState::Jump;
            animTime = 0.0f;
            scaleX = 0.78f;
            scaleY = 1.25f;
        }
    }

    void Tick(float dt) override {
        // --- Input → velocity ---
        vel.x = inputX * moveSpeed;
        if (wantJump) {
            TriggerJump();
            wantJump = false;
        }

        if (!grounded)
            vel.y += gravity * dt;

        pa::Vec3& p = GetOwner()->transform.position;
        p += vel * dt;

        // --- Floor contact & landing squash ---
        if (p.y - radius <= floorY) {
            if (!grounded && vel.y < -2.0f) {
                scaleX = 1.32f;
                scaleY = 0.72f;
                squashTimer_ = 0.14f;
                state = AnimState::Land;
                animTime = 0.0f;
            }
            p.y = floorY + radius;
            vel.y = 0.0f;
            grounded = true;
        }

        // --- State machine ---
        if (!grounded) {
            state = AnimState::Jump;
        } else if (squashTimer_ > 0.0f) {
            squashTimer_ = std::max(0.0f, squashTimer_ - dt);
            state = AnimState::Land;
        } else if (std::abs(vel.x) > 0.1f) {
            state = AnimState::Run;
        } else {
            state = AnimState::Idle;
        }

        // --- Frame progression (Run FPS scales with speed) ---
        float fps = (state == AnimState::Run)
                    ? std::max(6.0f, std::abs(vel.x) * 2.0f)
                    : 6.0f;
        int totalFrames = (state == AnimState::Run) ? 6 : 4;
        animTime += dt;
        frameIndex = static_cast<int>(animTime * fps) % totalFrames;

        // --- Spring recovery + in-air stretch ---
        float blend = std::min(1.0f, dt * 14.0f);
        float targetX = 1.0f, targetY = 1.0f;
        if (!grounded) {
            float stretch = std::min(0.22f, std::abs(vel.y) * 0.015f);
            targetY = 1.0f + stretch;
            targetX = 1.0f / targetY;
        }
        scaleX += (targetX - scaleX) * blend;
        scaleY += (targetY - scaleY) * blend;

        // --- Secondary motion: Verlet scarf/tail ---
        if (attachTail) {
            pa::Vec3 pin = p + pa::Vec3{0, radius * 0.6f, 0};
            if (tail_.p.empty()) {
                tail_.Init(pin, {-1, 0, 0}, tailSegments + 1, tailSegLen);
            }
            tail_.Step(pin, dt, 8);   // 8 constraint iterations
        }

        // Face direction for drawing
        if (std::abs(vel.x) > 0.05f)
            facing_ = (vel.x > 0) ? 1.0f : -1.0f;
    }

    void Draw(Canvas& cv, const View& v) override {
        const pa::Vec3& p = GetOwner()->transform.position;

        // Floor line
        float fy = v.SY(floorY);
        cv.FillRect(v.x, (int)fy, v.w, v.y + v.h - (int)fy, col::Grid(), 0.04f);
        cv.Line((float)v.x, fy, (float)(v.x + v.w), fy, 2, col::Dim(), 0.55f);

        // Shadow
        float h = std::max(0.0f, p.y - radius - floorY);
        float sh = 1.0f / (1.0f + h * 0.55f);
        cv.FillEllipse(v.SX(p.x), fy + 3, radius * v.ppu * 1.15f * sh,
                       radius * v.ppu * 0.18f * sh, 0, col::Black(), 0.3f);

        // Body (squash/stretch applied)
        float sx = v.SX(p.x);
        float sy = v.SY(p.y);
        float bodyW = radius * scaleX * v.ppu;
        float bodyH = radius * scaleY * v.ppu;
        cv.FillEllipse(sx, sy, bodyW, bodyH, 0, col::Coral());

        // Simple “eyes” / facing indicator
        float eyeOff = 0.22f * radius * v.ppu * facing_;
        cv.FillCircle(sx + eyeOff, sy - bodyH * 0.35f, 2.8f, col::Bg());
        cv.FillCircle(sx + eyeOff + facing_ * 1.2f, sy - bodyH * 0.35f, 1.4f, col::Black());

        // Legs (very lightweight stick representation driven by frameIndex)
        float legPhase = (state == AnimState::Run || state == AnimState::Jump)
                         ? (float)frameIndex / 6.0f * pa::kPi * 2.0f
                         : 0.0f;
        float legLen = radius * 0.9f * v.ppu;
        for (int i = 0; i < 2; ++i) {
            float phase = legPhase + i * pa::kPi;
            float lx = sx + (i == 0 ? -1 : 1) * bodyW * 0.35f;
            float ly = sy + bodyH * 0.55f;
            float swing = std::sin(phase) * legLen * 0.55f * facing_;
            float lift  = (state == AnimState::Run) ? std::max(0.0f, std::sin(phase)) * legLen * 0.25f : 0.0f;
            cv.Line(lx, ly, lx + swing, ly + legLen - lift, 3.0f, col::Gold(), 0.9f);
        }

        // Tail / scarf
        if (attachTail && tail_.p.size() > 1) {
            for (size_t i = 1; i < tail_.p.size(); ++i) {
                float x0 = v.SX(tail_.p[i-1].x);
                float y0 = v.SY(tail_.p[i-1].y);
                float x1 = v.SX(tail_.p[i].x);
                float y1 = v.SY(tail_.p[i].y);
                float a = 0.9f - 0.08f * (float)i;
                cv.Line(x0, y0, x1, y1, 3.5f - 0.3f * (float)i, col::Teal(), a);
                cv.FillCircle(x1, y1, 2.5f, col::Teal(), a);
            }
        }

        // Velocity debug arrow
        if (vel.Length() > 0.4f) {
            float k = 0.11f * v.ppu;
            cv.Line(sx, sy, sx + vel.x * k, sy - vel.y * k, 2, col::Gold(), 0.75f);
        }
    }

    const char* StateName() const {
        switch (state) {
            case AnimState::Idle: return "Idle";
            case AnimState::Run:  return "Run";
            case AnimState::Jump: return "Jump";
            case AnimState::Land: return "Land";
        }
        return "Idle";
    }

    uint64_t StateHash() const override {
        ue::core::Hasher h; h.Value((int)state); h.Value(vel); h.Value(scaleX); h.Value(scaleY); h.Value(grounded); h.Value(animTime);
        for (auto& p : tail_.p) h.Value(p);
        return h.Digest();
    }
private:
    float squashTimer_ = 0.0f;
    float facing_ = 1.0f;
    pa::VerletChain tail_;
};

}  // namespace eng
