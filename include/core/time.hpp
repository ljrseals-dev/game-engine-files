#pragma once
// Timing: injectable clocks and the fixed-timestep accumulator that decouples simulation from rendering.
#include <chrono>
#include <cmath>
#include <cstdint>

namespace ue::core {

class IClock {
public:
    virtual ~IClock() = default;
    virtual double Now() const = 0;  // seconds, monotonic
};

class SteadyClock : public IClock {
public:
    double Now() const override {
        using namespace std::chrono;
        return duration<double>(steady_clock::now().time_since_epoch()).count();
    }
};

// Deterministic clock for tests and headless runs.
class ManualClock : public IClock {
public:
    double Now() const override { return t_; }
    void Advance(double dt) { if (std::isfinite(dt) && dt > 0) t_ += dt; }
private:
    double t_ = 0;
};

// Accumulates real frame time and converts it into a whole number of fixed simulation steps.
//  - maxFrameTime clamps a single huge frame (debugger pause, window drag) before accumulation.
//  - maxCatchUpSteps bounds steps per Advance(); any remaining backlog is dropped and counted, so the
//    simulation can never fall into an unbounded catch-up spiral.
// Accumulation is done in double and whole steps are counted, so N steps always equal N * fixedDt exactly.
class FixedStepper {
public:
    double fixedDt = 1.0 / 60.0;
    int maxCatchUpSteps = 5;
    double maxFrameTime = 0.25;

    bool Valid() const { return fixedDt > 0 && std::isfinite(fixedDt) && maxCatchUpSteps >= 1 && maxFrameTime > 0; }

    // Returns the number of fixed steps to run for this frame. NaN/negative/inf frame times are ignored.
    int Advance(double frameTime) {
        if (!Valid() || !std::isfinite(frameTime) || frameTime <= 0) return 0;
        if (frameTime > maxFrameTime) { dropped_ += frameTime - maxFrameTime; frameTime = maxFrameTime; }
        acc_ += frameTime;
        int n = 0;
        while (acc_ + 1e-12 >= fixedDt && n < maxCatchUpSteps) { acc_ -= fixedDt; ++n; }
        if (acc_ < 0) acc_ = 0;
        if (acc_ + 1e-12 >= fixedDt) {  // still a backlog: the cap was hit
            double whole = std::floor(acc_ / fixedDt) * fixedDt;
            dropped_ += whole; acc_ -= whole;
            ++capHits_;
        }
        total_ += (std::uint64_t)n;
        return n;
    }
    double Alpha() const { return Valid() ? std::fmin(1.0, std::fmax(0.0, acc_ / fixedDt)) : 0.0; }
    double Accumulator() const { return acc_; }
    double DroppedSeconds() const { return dropped_; }
    std::uint64_t CapHits() const { return capHits_; }
    std::uint64_t TotalSteps() const { return total_; }
    void Reset() { acc_ = 0; dropped_ = 0; capHits_ = 0; total_ = 0; }

private:
    double acc_ = 0, dropped_ = 0;
    std::uint64_t capHits_ = 0, total_ = 0;
};

}  // namespace ue::core
