#pragma once
// Scalar animation curve editing primitives. C++17 / standard-library only.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>
#include "core/result.hpp"

namespace ue::anim::graph {

enum class Interpolation { Constant, Linear, CubicBezier };

struct Tangent {
    double time = 0.0;   // Offset from the key; incoming <= 0, outgoing >= 0.
    double value = 0.0;  // Value offset from the key.
};

struct Key {
    double time = 0.0;
    double value = 0.0;
    Tangent incoming{};
    Tangent outgoing{};
    Interpolation interpolation = Interpolation::Linear;
};

class Curve {
public:
    Curve() = default;
    explicit Curve(std::vector<Key> keys) : keys_(std::move(keys)) {}

    const std::vector<Key>& Keys() const { return keys_; }
    core::Status Validate() const {
        if (keys_.empty())
            return {core::ErrorCode::InvalidArgument, "curve requires at least one key"};
        for (std::size_t i = 0; i < keys_.size(); ++i) {
            const auto& key = keys_[i];
            if (!std::isfinite(key.time) || key.time < 0.0 || !std::isfinite(key.value) ||
                !std::isfinite(key.incoming.time) || !std::isfinite(key.incoming.value) ||
                !std::isfinite(key.outgoing.time) || !std::isfinite(key.outgoing.value))
                return {core::ErrorCode::InvalidArgument, "curve keys and tangents must be finite"};
            if (key.interpolation != Interpolation::Constant &&
                key.interpolation != Interpolation::Linear &&
                key.interpolation != Interpolation::CubicBezier)
                return {core::ErrorCode::InvalidArgument, "curve interpolation mode is invalid"};
            if (key.incoming.time > 0.0 || key.outgoing.time < 0.0)
                return {core::ErrorCode::InvalidArgument, "incoming time handles must be <= 0 and outgoing handles >= 0"};
            if (i && !(key.time > keys_[i - 1].time))
                return {core::ErrorCode::OutOfRange, "curve key times must be strictly increasing"};
            if (i + 1 < keys_.size() && key.interpolation == Interpolation::CubicBezier) {
                const auto& next = keys_[i + 1];
                const double x1 = key.time + key.outgoing.time;
                const double x2 = next.time + next.incoming.time;
                if (x1 < key.time || x1 > x2 || x2 > next.time)
                    return {core::ErrorCode::OutOfRange, "Bezier time handles must remain ordered within their key interval"};
            }
        }
        return core::Status::Ok();
    }

    core::Result<double> Sample(double time) const {
        const auto valid = Validate();
        if (!valid) return valid;
        if (!std::isfinite(time))
            return {core::ErrorCode::InvalidArgument, "sample time must be finite"};
        if (time <= keys_.front().time) return keys_.front().value;
        if (time >= keys_.back().time) return keys_.back().value;
        const auto next = std::upper_bound(keys_.begin(), keys_.end(), time,
            [](double t, const Key& key) { return t < key.time; });
        const Key& b = *next;
        const Key& a = *(next - 1);
        if (a.interpolation == Interpolation::Constant) return a.value;
        if (a.interpolation == Interpolation::Linear) {
            const double u = (time - a.time) / (b.time - a.time);
            return a.value + (b.value - a.value) * u;
        }
        const double x1 = a.time + a.outgoing.time;
        const double y1 = a.value + a.outgoing.value;
        const double x2 = b.time + b.incoming.time;
        const double y2 = b.value + b.incoming.value;
        double lo = 0.0, hi = 1.0;
        for (int i = 0; i < 48; ++i) {
            const double u = (lo + hi) * 0.5;
            if (Bezier(a.time, x1, x2, b.time, u) < time) lo = u;
            else hi = u;
        }
        return Bezier(a.value, y1, y2, b.value, (lo + hi) * 0.5);
    }

    core::Status SetKey(std::size_t index, const Key& key) {
        if (index >= keys_.size())
            return {core::ErrorCode::OutOfRange, "curve key index is invalid"};
        auto candidate = keys_;
        candidate[index] = key;
        Curve checked(std::move(candidate));
        const auto status = checked.Validate();
        if (!status) return status;
        keys_ = std::move(checked.keys_);
        return core::Status::Ok();
    }

    core::Status SetInterpolation(std::size_t index, Interpolation interpolation) {
        if (index >= keys_.size())
            return {core::ErrorCode::OutOfRange, "curve key index is invalid"};
        auto candidate = keys_;
        candidate[index].interpolation = interpolation;
        Curve checked(std::move(candidate));
        const auto status = checked.Validate();
        if (!status) return status;
        keys_ = std::move(checked.keys_);
        return core::Status::Ok();
    }

    core::Status GenerateAutoTangents() {
        auto candidate = keys_;
        for (std::size_t i = 0; i < candidate.size(); ++i) {
            const std::size_t left = i == 0 ? i : i - 1;
            const std::size_t right = i + 1 < candidate.size() ? i + 1 : i;
            if (left == right) {
                candidate[i].incoming = {};
                candidate[i].outgoing = {};
                continue;
            }
            const double dt = candidate[right].time - candidate[left].time;
            const double slope = (candidate[right].value - candidate[left].value) / dt;
            if (i > 0) {
                const double span = (candidate[i].time - candidate[left].time) / 3.0;
                candidate[i].incoming = {-span, -slope * span};
            } else candidate[i].incoming = {};
            if (i + 1 < candidate.size()) {
                const double span = (candidate[right].time - candidate[i].time) / 3.0;
                candidate[i].outgoing = {span, slope * span};
            } else candidate[i].outgoing = {};
        }
        Curve checked(std::move(candidate));
        const auto status = checked.Validate();
        if (!status) return status;
        keys_ = std::move(checked.keys_);
        return core::Status::Ok();
    }

    core::Status Transform(double timeScale, double valueScale,
                           double timeOffset = 0.0, double valueOffset = 0.0) {
        if (!std::isfinite(timeScale) || timeScale <= 0.0 ||
            !std::isfinite(valueScale) || !std::isfinite(timeOffset) ||
            !std::isfinite(valueOffset))
            return {core::ErrorCode::InvalidArgument, "curve transform requires finite offsets/scales and a positive time scale"};
        auto candidate = keys_;
        for (auto& key : candidate) {
            key.time = key.time * timeScale + timeOffset;
            key.value = key.value * valueScale + valueOffset;
            key.incoming.time *= timeScale;
            key.outgoing.time *= timeScale;
            key.incoming.value *= valueScale;
            key.outgoing.value *= valueScale;
        }
        Curve checked(std::move(candidate));
        const auto status = checked.Validate();
        if (!status) return status;
        keys_ = std::move(checked.keys_);
        return core::Status::Ok();
    }

private:
    static double Bezier(double p0, double p1, double p2, double p3, double u) {
        const double v = 1.0 - u;
        return v*v*v*p0 + 3.0*v*v*u*p1 + 3.0*v*u*u*p2 + u*u*u*p3;
    }
    std::vector<Key> keys_;
};

} // namespace ue::anim::graph
