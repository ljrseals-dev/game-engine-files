#pragma once
// Unrealistic Engine — public umbrella header
#include "ue/tonemap.hpp"
#include "ue/bloom.hpp"
#include "ue/color_grading.hpp"
#include "ue/render_pipeline.hpp"
#include "ue/coefficients.hpp"
#include "graphics/bvh.hpp"

// Re-export the procedural-anim + engine layer under a unified name
#include "eng/eng.hpp"
#include "pa/pa.hpp"

namespace ue {
    // Convenience aliases
    using eng::World;
    using eng::Actor;
    using eng::Component;
    using eng::RenderSettings;
    using eng::View;
    using eng::Canvas;
    using eng::RenderGif;
}
