#pragma once
// Strict key=value configuration: '#' comments, duplicate keys rejected, typed range-checked getters.
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <cstdint>
#include "core/result.hpp"
#include "core/types.hpp"

namespace ue::core {

class Config {
public:
    static Result<Config> Parse(const std::string& text) {
        Config c;
        std::istringstream in(text);
        std::string line;
        int n = 0;
        while (std::getline(in, line)) {
            ++n;
            size_t hash = line.find('#');
            if (hash != std::string::npos) line.erase(hash);
            line = Trim(line);
            if (line.empty()) continue;
            size_t eq = line.find('=');
            if (eq == std::string::npos) return Result<Config>(ErrorCode::ParseError, "expected key=value", n);
            std::string k = Trim(line.substr(0, eq)), v = Trim(line.substr(eq + 1));
            if (k.empty()) return Result<Config>(ErrorCode::ParseError, "missing key before '='", n);
            if (c.kv_.count(k)) return Result<Config>(ErrorCode::AlreadyExists, "duplicate key '" + k + "'", n);
            c.kv_[k] = v;
        }
        return c;
    }
    bool Has(const std::string& k) const { return kv_.count(k) != 0; }
    size_t Size() const { return kv_.size(); }
    const std::map<std::string, std::string>& Items() const { return kv_; }
    void Set(const std::string& k, const std::string& v) { kv_[k] = v; }

    Result<double> GetNumber(const std::string& k, double lo, double hi) const {
        auto it = kv_.find(k);
        if (it == kv_.end()) return Result<double>(ErrorCode::NotFound, "missing key '" + k + "'");
        char* end = nullptr;
        double d = std::strtod(it->second.c_str(), &end);
        if (it->second.empty() || end != it->second.c_str() + it->second.size() || !std::isfinite(d))
            return Result<double>(ErrorCode::ParseError, "'" + k + "' is not a number: '" + it->second + "'");
        if (d < lo || d > hi) return Result<double>(ErrorCode::OutOfRange, "'" + k + "' must be in [" + std::to_string(lo) + ", " + std::to_string(hi) + "]");
        return d;
    }
    Result<std::string> GetString(const std::string& k) const {
        auto it = kv_.find(k);
        if (it == kv_.end()) return Result<std::string>(ErrorCode::NotFound, "missing key '" + k + "'");
        return it->second;
    }
    // Keys present in the config but not in `known`: used to reject typos.
    std::set<std::string> Unknown(const std::set<std::string>& known) const {
        std::set<std::string> r;
        for (auto& p : kv_) if (!known.count(p.first)) r.insert(p.first);
        return r;
    }

private:
    static std::string Trim(const std::string& s) {
        size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
        return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
    }
    std::map<std::string, std::string> kv_;
};

// Runtime configuration shared by Engine and hosts.
struct EngineConfig {
    double fixedDt = 1.0 / 60.0;
    int maxCatchUpSteps = 5;
    double maxFrameTime = 0.25;
    std::uint64_t seed = 1;

    Status Validate() const {
        if (!(fixedDt >= 1e-4 && fixedDt <= 1.0)) return Status(ErrorCode::OutOfRange, "fixedDt must be in [0.0001, 1]");
        if (maxCatchUpSteps < 1 || maxCatchUpSteps > 1000) return Status(ErrorCode::OutOfRange, "maxCatchUpSteps must be in [1, 1000]");
        if (!(maxFrameTime > 0 && maxFrameTime <= 10)) return Status(ErrorCode::OutOfRange, "maxFrameTime must be in (0, 10]");
        return Status::Ok();
    }
    // Keys: fixed_dt, max_catchup_steps, max_frame_time, seed. Unknown keys are errors.
    static Result<EngineConfig> FromConfig(const Config& c) {
        static const std::set<std::string> known{"fixed_dt", "max_catchup_steps", "max_frame_time", "seed"};
        auto unk = c.Unknown(known);
        if (!unk.empty()) return Result<EngineConfig>(ErrorCode::InvalidArgument, "unknown config key '" + *unk.begin() + "'");
        EngineConfig e;
        if (c.Has("fixed_dt")) { auto r = c.GetNumber("fixed_dt", 1e-4, 1.0); if (!r) return r.status(); e.fixedDt = r.value(); }
        if (c.Has("max_catchup_steps")) {
            auto r = c.GetNumber("max_catchup_steps", 1, 1000); if (!r) return r.status();
            if (r.value() != std::floor(r.value())) return Result<EngineConfig>(ErrorCode::ParseError, "'max_catchup_steps' must be an integer");
            e.maxCatchUpSteps = (int)r.value();
        }
        if (c.Has("max_frame_time")) { auto r = c.GetNumber("max_frame_time", 1e-6, 10.0); if (!r) return r.status(); e.maxFrameTime = r.value(); }
        if (c.Has("seed")) {
            auto r = c.GetNumber("seed", 0, 9007199254740992.0); if (!r) return r.status();
            if (r.value() != std::floor(r.value())) return Result<EngineConfig>(ErrorCode::ParseError, "'seed' must be an integer");
            e.seed = (std::uint64_t)r.value();
        }
        Status v = e.Validate();
        if (!v) return v;
        return e;
    }
};

}  // namespace ue::core
