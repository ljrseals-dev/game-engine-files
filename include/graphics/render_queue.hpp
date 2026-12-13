#pragma once
// Retained list of draw commands, sorted into a deterministic painter's order before execution.
#include <algorithm>
#include <cstdint>
#include <vector>
#include "core/math.hpp"
#include "graphics/materials.hpp"

namespace ue::graphics {

enum class PrimType : std::uint8_t { Line, Rect, Circle, Ring, Triangle, Polygon };

struct DrawCommand {
    PrimType type = PrimType::Rect;
    int viewport = 0;           // index into the device's viewport list
    int layer = 0;              // coarse ordering: lower layers first
    float z = 0.5f;             // depth in [0,1], 0 = near. Within a layer far-to-near order is used.
    bool screenSpace = false;   // coordinates are pixels relative to the viewport origin (UI), not world units
    Material material;
    core::Vec2 a, b, c;         // Line: a->b. Rect: min=a,max=b. Circle/Ring: centre=a. Triangle: a,b,c
    float radius = 0;           // Circle radius / Ring outer radius (world units, or pixels if screenSpace)
    float thickness = 1;        // Line width / Ring thickness (same units)
    std::vector<core::Vec2> poly;
    std::uint64_t seq = 0;      // submission order, assigned by RenderQueue
};

class RenderQueue {
public:
    // Rejects commands with an invalid material or non-finite depth. Returns false when rejected.
    bool Submit(DrawCommand c) {
        if (!c.material.Valid() || !std::isfinite(c.z) || c.z < 0 || c.z > 1) { ++rejected_; return false; }
        c.seq = next_++;
        cmds_.push_back(std::move(c));
        sorted_ = false;
        return true;
    }
    // layer ascending, then depth far-to-near (so alpha blending composes correctly), then submission order.
    void Sort() {
        if (sorted_) return;
        std::stable_sort(cmds_.begin(), cmds_.end(), [](const DrawCommand& l, const DrawCommand& r) {
            if (l.layer != r.layer) return l.layer < r.layer;
            if (l.z != r.z) return l.z > r.z;
            return l.seq < r.seq;
        });
        sorted_ = true;
    }
    void Clear() { cmds_.clear(); next_ = 0; rejected_ = 0; sorted_ = true; }
    const std::vector<DrawCommand>& Commands() const { return cmds_; }
    size_t Size() const { return cmds_.size(); }
    size_t Rejected() const { return rejected_; }
private:
    std::vector<DrawCommand> cmds_;
    std::uint64_t next_ = 0;
    size_t rejected_ = 0;
    bool sorted_ = true;
};

}  // namespace ue::graphics
