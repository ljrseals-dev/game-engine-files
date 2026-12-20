#pragma once

#include "core/math.hpp"

namespace ue::platform::dreamcast::sh4 {

// Explicit conversion boundary: SH4ZAM types never escape this implementation.
core::Vec2 Add(core::Vec2 a, core::Vec2 b) noexcept;
core::Vec2 Sub(core::Vec2 a, core::Vec2 b) noexcept;
core::Vec3 Add(core::Vec3 a, core::Vec3 b) noexcept;
core::Vec3 Sub(core::Vec3 a, core::Vec3 b) noexcept;
float Dot(core::Vec3 a, core::Vec3 b) noexcept;
core::Vec3 Cross(core::Vec3 a, core::Vec3 b) noexcept;
core::Vec3 Normalize(core::Vec3 value) noexcept;
core::Quat Multiply(core::Quat a, core::Quat b) noexcept;
core::Quat Normalize(core::Quat value) noexcept;
core::Quat NLerp(const core::Quat& a, const core::Quat& b, float t) noexcept;
core::Quat SLerp(const core::Quat& a, const core::Quat& b, float t) noexcept;

}  // namespace ue::platform::dreamcast::sh4
