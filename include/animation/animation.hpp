#pragma once
// Keyframe animation: typed tracks with interpolation modes, clips with named events, and a player with
// time control (play/pause/seek/speed/loop/reverse) that fires each event exactly once per crossing.
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "core/math.hpp"
#include "core/result.hpp"

namespace ue::anim {

using core::Vec3;
using core::Quat;

enum class Interp { Step, Linear, Smooth, Cubic };  // interpolation used from a key to the NEXT key

// ---- value blending (also used by poses and state-machine crossfades) ----
inline float Blend(float a, float b, float t) { return a + (b - a) * t; }
inline Vec3 Blend(const Vec3& a, const Vec3& b, float t) { return pa::Lerp(a, b, t); }
inline Quat Blend(const Quat& a, const Quat& b, float t) { return pa::Slerp(a, b, t); }

namespace detail {
inline bool FiniteValue(float v) { return std::isfinite(v); }
inline bool FiniteValue(const Vec3& v) { return core::IsFinite(v); }
inline bool FiniteValue(const Quat& q) { return std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(q.z) && std::isfinite(q.w); }
inline bool ValidInterpolation(Interp mode) {
    switch (mode) { case Interp::Step: case Interp::Linear: case Interp::Smooth: case Interp::Cubic: return true; }
    return false;
}
// Catmull-Rom style Hermite segment with finite-difference tangents (non-uniform spacing aware).
inline float Hermite(float p0, float p1, float m0, float m1, float t) {
    float t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * p0 + (t3 - 2 * t2 + t) * m0 + (-2 * t3 + 3 * t2) * p1 + (t3 - t2) * m1;
}
inline Vec3 Hermite(const Vec3& p0, const Vec3& p1, const Vec3& m0, const Vec3& m1, float t) {
    return {Hermite(p0.x, p1.x, m0.x, m1.x, t), Hermite(p0.y, p1.y, m0.y, m1.y, t), Hermite(p0.z, p1.z, m0.z, m1.z, t)};
}
inline float Sub(float a, float b) { return a - b; }
inline Vec3 Sub(const Vec3& a, const Vec3& b) { return a - b; }
inline float Scale(float a, float s) { return a * s; }
inline Vec3 Scale(const Vec3& a, float s) { return a * s; }
}  // namespace detail

template <class T>
struct Keyframe { float time = 0; T value{}; Interp interp = Interp::Linear; };

template <class T>
class Track {
public:
    // Keeps keys sorted. Rejects NaN/negative times and duplicate times.
    core::Status AddKey(float time, const T& value, Interp interp = Interp::Linear) {
        if (!std::isfinite(time) || time < 0) return core::Status(core::ErrorCode::InvalidArgument, "key time must be finite and >= 0");
        if (!detail::FiniteValue(value)) return core::Status(core::ErrorCode::InvalidArgument, "keyframe value must be finite");
        if (!detail::ValidInterpolation(interp)) return core::Status(core::ErrorCode::InvalidArgument, "invalid keyframe interpolation mode");
        auto it = std::lower_bound(keys_.begin(), keys_.end(), time, [](const Keyframe<T>& k, float t) { return k.time < t; });
        if (it != keys_.end() && it->time == time) return core::Status(core::ErrorCode::AlreadyExists, "duplicate key time");
        keys_.insert(it, Keyframe<T>{time, value, interp});
        return core::Status::Ok();
    }
    size_t Size() const { return keys_.size(); }
    const std::vector<Keyframe<T>>& Keys() const { return keys_; }
    float Duration() const { return keys_.empty() ? 0.0f : keys_.back().time; }
    // Clamped outside [first,last]. An empty track evaluates to T{}.
    T Evaluate(float t) const {
        if (keys_.empty()) return T{};
        if (!(t > keys_.front().time)) return keys_.front().value;
        if (t >= keys_.back().time) return keys_.back().value;
        size_t i = (size_t)(std::upper_bound(keys_.begin(), keys_.end(), t, [](float v, const Keyframe<T>& k) { return v < k.time; }) - keys_.begin()) - 1;
        const Keyframe<T>& a = keys_[i]; const Keyframe<T>& b = keys_[i + 1];
        float u = (t - a.time) / (b.time - a.time);
        switch (a.interp) {
            case Interp::Step: return a.value;
            case Interp::Linear: return Blend(a.value, b.value, u);
            case Interp::Smooth: return Blend(a.value, b.value, u * u * (3 - 2 * u));
            case Interp::Cubic: return EvalCubic(i, u);
        }
        return a.value;
    }

private:
    // float / Vec3 get Catmull-Rom tangents; Quat (no cubic form) falls back to slerp.
    T EvalCubic(size_t i, float u) const { return CubicImpl(i, u, static_cast<T*>(nullptr)); }
    template <class U> T CubicImpl(size_t i, float u, U*) const {
        const auto &a = keys_[i], &b = keys_[i + 1];
        float h = b.time - a.time;
        auto tangent = [&](size_t k) {  // derivative * h at key k
            const size_t lo = k == 0 ? 0 : k - 1, hi = k + 1 < keys_.size() ? k + 1 : k;
            float dt = keys_[hi].time - keys_[lo].time;
            if (dt <= 0) return detail::Scale(detail::Sub(keys_[k].value, keys_[k].value), 0.0f);
            return detail::Scale(detail::Sub(keys_[hi].value, keys_[lo].value), h / dt);
        };
        return detail::Hermite(a.value, b.value, tangent(i), tangent(i + 1), u);
    }
    T CubicImpl(size_t i, float u, Quat*) const { return Blend(keys_[i].value, keys_[i + 1].value, u); }

    std::vector<Keyframe<T>> keys_;
};

struct AnimEvent { float time = 0; std::string name; };

struct ClipSample {
    std::map<std::string, float> floats;
    std::map<std::string, Vec3> vec3s;
    std::map<std::string, Quat> quats;
};

// Blend two samples; channels present in only one pass through unchanged.
inline ClipSample BlendSamples(const ClipSample& a, const ClipSample& b, float w) {
    w = std::min(std::max(w, 0.0f), 1.0f);
    ClipSample r = a;
    for (auto& kv : b.floats) { auto it = r.floats.find(kv.first); if (it == r.floats.end()) r.floats[kv.first] = kv.second; else it->second = Blend(it->second, kv.second, w); }
    for (auto& kv : b.vec3s) { auto it = r.vec3s.find(kv.first); if (it == r.vec3s.end()) r.vec3s[kv.first] = kv.second; else it->second = Blend(it->second, kv.second, w); }
    for (auto& kv : b.quats) { auto it = r.quats.find(kv.first); if (it == r.quats.end()) r.quats[kv.first] = kv.second; else it->second = Blend(it->second, kv.second, w); }
    return r;
}

class AnimationClip {
public:
    std::string name;
    bool loop = true;
    std::map<std::string, Track<float>> floatTracks;
    std::map<std::string, Track<Vec3>> vec3Tracks;
    std::map<std::string, Track<Quat>> quatTracks;

    core::Status AddEvent(float time, const std::string& n) {
        if (!std::isfinite(time) || time < 0 || n.empty()) return core::Status(core::ErrorCode::InvalidArgument, "event needs finite time >= 0 and a name");
        auto it = std::upper_bound(events_.begin(), events_.end(), time, [](float t, const AnimEvent& e) { return t < e.time; });
        events_.insert(it, AnimEvent{time, n});
        return core::Status::Ok();
    }
    const std::vector<AnimEvent>& Events() const { return events_; }

    // Explicit duration (>0) or, when unset, the end of the last key/event. Minimum 1 ms.
    void SetDuration(float d) { explicit_ = d; }
    float Duration() const {
        if (explicit_ > 0) return explicit_;
        float d = 0;
        for (auto& kv : floatTracks) d = std::max(d, kv.second.Duration());
        for (auto& kv : vec3Tracks) d = std::max(d, kv.second.Duration());
        for (auto& kv : quatTracks) d = std::max(d, kv.second.Duration());
        if (!events_.empty()) d = std::max(d, events_.back().time);
        return std::max(d, 1e-3f);
    }
    core::Status Validate() const {
        if (!std::isfinite(explicit_) || explicit_ < 0.0f) return core::Status(core::ErrorCode::InvalidArgument, "duration must be finite and >= 0");
        float d = Duration();
        for (auto& e : events_) if (e.time > d) return core::Status(core::ErrorCode::OutOfRange, "event '" + e.name + "' lies beyond the clip duration");
        return core::Status::Ok();
    }
    ClipSample Sample(float t) const {
        ClipSample s;
        for (auto& kv : floatTracks) s.floats[kv.first] = kv.second.Evaluate(t);
        for (auto& kv : vec3Tracks) s.vec3s[kv.first] = kv.second.Evaluate(t);
        for (auto& kv : quatTracks) s.quats[kv.first] = kv.second.Evaluate(t);
        return s;
    }

private:
    std::vector<AnimEvent> events_;
    float explicit_ = 0;
};

// Plays one clip. Event rule: moving forward from a to b fires events with a < t <= b (the first update after Play()
// also includes t == a, so an event at time 0 fires). Wrapping a loop fires the tail (a, D], whole loops, then [0, b].
// Reverse playback mirrors this: events with b <= t < a. Seek() never fires events.
class AnimationPlayer {
public:
    using Clip = std::shared_ptr<const AnimationClip>;
    static constexpr int kMaxLoopsPerUpdate = 1000;  // bounds work when dt is enormous relative to the clip

    void Play(Clip clip, float startTime = 0.0f) {
        clip_ = std::move(clip);
        playing_ = clip_ != nullptr; finished_ = false; first_ = true;
        time_ = clip_ ? Clamp(std::isfinite(startTime) ? startTime : 0.0f) : 0.0f;
    }
    void Stop() { playing_ = false; finished_ = false; time_ = 0; first_ = true; }
    void Pause() { playing_ = false; }
    void Resume() { if (clip_ && !finished_) playing_ = true; }
    void SetSpeed(float s) { if (std::isfinite(s)) speed_ = std::min(std::max(s, -100.0f), 100.0f); }
    void SeekTime(float t) { if (clip_ && std::isfinite(t)) { time_ = Clamp(t); finished_ = false; first_ = true; } }
    void SeekNormalized(float n) {
        if (!clip_ || !std::isfinite(n)) return;
        const double duration = static_cast<double>(clip_->Duration());
        const double target = std::min(std::max(static_cast<double>(n) * duration, 0.0), duration);
        SeekTime(static_cast<float>(target));
    }

    float Time() const { return time_; }
    float Normalized() const { return clip_ ? time_ / clip_->Duration() : 0.0f; }
    float Speed() const { return speed_; }
    bool IsPlaying() const { return playing_; }
    bool Finished() const { return finished_; }
    const Clip& GetClip() const { return clip_; }
    ClipSample Sample() const { return clip_ ? clip_->Sample(time_) : ClipSample{}; }

    // Advances by dt seconds of real time (scaled by speed). Fired events are appended to `fired` in firing order.
    void Update(float dt, std::vector<AnimEvent>* fired = nullptr) {
        if (!playing_ || !clip_ || !std::isfinite(dt) || dt <= 0 || speed_ == 0) return;
        const float D = clip_->Duration();
        // Calculate in double so finite float dt/speed values cannot overflow before clip-boundary handling.
        const double delta = static_cast<double>(dt) * static_cast<double>(speed_);
        const double a = static_cast<double>(time_), b = a + delta;
        bool inclusiveStart = first_; first_ = false;
        size_t budget = 10000;  // hard cap on fired events per update
        auto fire = [&](double lo, double hi, bool loIncl, bool hiIncl, bool forward) {
            const auto& ev = clip_->Events();
            if (forward) { for (size_t i = 0; i < ev.size(); ++i) if (In(ev[i].time, lo, hi, loIncl, hiIncl)) Emit(fired, ev[i], budget); }
            else { for (size_t i = ev.size(); i-- > 0;) if (In(ev[i].time, lo, hi, loIncl, hiIncl)) Emit(fired, ev[i], budget); }
        };
        if (delta > 0) {
            if (b <= D) { fire(a, b, inclusiveStart, true, true); time_ = b; if (b >= D && !clip_->loop) Finish(D); else if (b >= D) { time_ = 0; } }
            else if (!clip_->loop) { fire(a, D, inclusiveStart, true, true); Finish(D); }
            else {
                fire(a, D, inclusiveStart, true, true);
                double rest = b - static_cast<double>(D); int loops = 0;
                while (rest > D && loops < kMaxLoopsPerUpdate) { fire(0, D, true, true, true); rest -= D; ++loops; }
                if (rest > D) rest = std::fmod(rest, static_cast<double>(D));
                fire(0, rest, true, true, true); time_ = static_cast<float>(rest);
            }
        } else {
            if (b >= 0) { fire(b, a, true, inclusiveStart, false); time_ = b; if (b <= 0 && !clip_->loop) Finish(0); }
            else if (!clip_->loop) { fire(0, a, true, inclusiveStart, false); Finish(0); }
            else {
                fire(0, a, true, inclusiveStart, false);
                double rest = -b; int loops = 0;
                while (rest > D && loops < kMaxLoopsPerUpdate) { fire(0, D, true, true, false); rest -= D; ++loops; }
                if (rest > D) rest = std::fmod(rest, D);
                fire(static_cast<double>(D) - rest, D, false, true, false); time_ = static_cast<float>(static_cast<double>(D) - rest);
            }
        }
    }

private:
    static bool In(double t, double lo, double hi, bool loIncl, bool hiIncl) { return (t > lo || (loIncl && t == lo)) && (t < hi || (hiIncl && t == hi)); }
    static void Emit(std::vector<AnimEvent>* out, const AnimEvent& e, size_t& budget) { if (out && budget > 0) { out->push_back(e); --budget; } }
    float Clamp(float t) const { return std::min(std::max(t, 0.0f), clip_->Duration()); }
    void Finish(float at) { time_ = at; finished_ = true; playing_ = false; }

    Clip clip_;
    float time_ = 0, speed_ = 1;
    bool playing_ = false, finished_ = false, first_ = true;
};

}  // namespace ue::anim
