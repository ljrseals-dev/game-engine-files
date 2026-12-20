#pragma once
// Uniform-grid broad phase with deterministic output (pairs and queries are returned sorted).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>
#include "core/math.hpp"

namespace ue::physics {

class SpatialHash {
public:
    explicit SpatialHash(float cellSize = 2.0f) { SetCellSize(cellSize); }
    void SetCellSize(float s) { cell_ = (std::isfinite(s) && s > 1e-3f) ? s : 2.0f; Clear(); }
    float CellSize() const { return cell_; }
    void Clear() { cells_.clear(); items_.clear(); }

    // AABBs spanning more than kMaxSpan cells per axis (floors, walls) go to a "large" list tested against everything.
    // Non-finite or inverted boxes are ignored (returns false).
    bool Insert(std::uint32_t id, const core::AABB& b) {
        if (!b.Valid() || !std::isfinite(b.min.x) || !std::isfinite(b.min.y) || !std::isfinite(b.max.x) || !std::isfinite(b.max.y)) return false;
        // IDs identify broad-phase objects; accepting duplicates would silently collapse distinct pairs.
        for (const auto& item : items_) if (item.id == id) return false;
        items_.push_back({id, b, false});
        int x0 = Cell(b.min.x), x1 = Cell(b.max.x), y0 = Cell(b.min.y), y1 = Cell(b.max.y);
        if ((long long)(x1 - x0) >= kMaxSpan || (long long)(y1 - y0) >= kMaxSpan) { items_.back().large = true; return true; }
        for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) cells_[Key(x, y)].push_back(items_.size() - 1);
        return true;
    }
    // All unique pairs (a<b) whose AABBs overlap, sorted ascending. Same inputs => same output on every platform.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> Pairs() const {
        std::vector<std::pair<std::uint32_t, std::uint32_t>> out;
        auto add = [&](size_t i, size_t j) {
            const Item &a = items_[i], &b = items_[j];
            if (a.id == b.id || !a.box.Overlaps(b.box)) return;
            out.emplace_back(std::min(a.id, b.id), std::max(a.id, b.id));
        };
        for (auto& kv : cells_) { const auto& v = kv.second; for (size_t i = 0; i < v.size(); ++i) for (size_t j = i + 1; j < v.size(); ++j) add(v[i], v[j]); }
        for (size_t li = 0; li < items_.size(); ++li) {
            if (!items_[li].large) continue;
            for (size_t j = 0; j < items_.size(); ++j) if (j != li) add(li, j);
        }
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
        return out;
    }
    // Ids of items overlapping `box`, ascending.
    std::vector<std::uint32_t> Query(const core::AABB& box) const {
        std::vector<std::uint32_t> out;
        if (!box.Valid() || !std::isfinite(box.min.x) || !std::isfinite(box.max.x) || !std::isfinite(box.min.y) || !std::isfinite(box.max.y)) return out;
        for (auto& it : items_) if (it.box.Overlaps(box)) out.push_back(it.id);  // exact; grid only accelerates Pairs()
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
        return out;
    }
    size_t Size() const { return items_.size(); }

private:
    static constexpr int kMaxSpan = 32;
    struct Item { std::uint32_t id; core::AABB box; bool large; };
    int Cell(float v) const { return (int)std::floor(std::min(std::max(v / cell_, -1.0e8f), 1.0e8f)); }
    static std::uint64_t Key(int x, int y) { return ((std::uint64_t)(std::uint32_t)x << 32) | (std::uint32_t)y; }
    float cell_ = 2.0f;
    std::unordered_map<std::uint64_t, std::vector<size_t>> cells_;
    std::vector<Item> items_;
};

}  // namespace ue::physics
