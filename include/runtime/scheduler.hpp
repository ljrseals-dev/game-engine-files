#pragma once
// Deterministic simulation-time task scheduler. Tasks run in (due time, creation order) order.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>
#include "core/result.hpp"

namespace ue::runtime {

using TaskId = std::uint64_t;
constexpr TaskId kInvalidTask = 0;

class Scheduler {
public:
    using Fn = std::function<void()>;

    // One-shot at absolute simulation time. Fails (kInvalidTask) for null fn or non-finite time.
    TaskId At(double time, Fn fn) { return Add(time, 0, std::move(fn)); }
    TaskId After(double now, double delay, Fn fn) { return Add(now + delay, 0, std::move(fn)); }
    // Repeats every `period` seconds, first run at now + period. period must be > 0.
    TaskId Every(double now, double period, Fn fn) {
        if (!(period > 0) || !std::isfinite(period)) return kInvalidTask;
        return Add(now + period, period, std::move(fn));
    }
    bool Cancel(TaskId id) {
        for (auto& t : tasks_) if (t.id == id && !t.dead) { t.dead = true; return true; }
        return false;
    }
    // Runs every task due at or before `now`. Tasks added by a running task are run in the same call if already
    // due. A repeating task runs at most once per call per period boundary crossed (no catch-up storm: its next
    // due time is advanced past `now`). Returns the number of task executions.
    int RunDue(double now) {
        int ran = 0;
        for (;;) {
            size_t best = tasks_.size();
            for (size_t i = 0; i < tasks_.size(); ++i) {
                const Task& t = tasks_[i];
                if (t.dead || t.due > now) continue;
                if (best == tasks_.size() || t.due < tasks_[best].due || (t.due == tasks_[best].due && t.seq < tasks_[best].seq)) best = i;
            }
            if (best == tasks_.size()) break;
            Fn fn = tasks_[best].fn;  // copy: the callback may add tasks and reallocate the vector
            double period = tasks_[best].period;
            if (period > 0) {
                double next = tasks_[best].due + period;
                if (next <= now) next = now + period;
                tasks_[best].due = next;
                tasks_[best].seq = seq_++;
            } else tasks_[best].dead = true;
            fn();
            ++ran;
        }
        tasks_.erase(std::remove_if(tasks_.begin(), tasks_.end(), [](const Task& t) { return t.dead; }), tasks_.end());
        return ran;
    }
    size_t Pending() const { size_t n = 0; for (auto& t : tasks_) n += !t.dead; return n; }
    void Clear() { tasks_.clear(); }

private:
    struct Task { TaskId id; double due; double period; std::uint64_t seq; Fn fn; bool dead = false; };
    TaskId Add(double due, double period, Fn fn) {
        if (!fn || !std::isfinite(due)) return kInvalidTask;
        tasks_.push_back({next_, due, period, seq_++, std::move(fn), false});
        return next_++;
    }
    std::vector<Task> tasks_;
    TaskId next_ = 1;
    std::uint64_t seq_ = 0;
};

}  // namespace ue::runtime
