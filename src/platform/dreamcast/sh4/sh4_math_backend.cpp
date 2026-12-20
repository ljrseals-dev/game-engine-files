#include "platform/dreamcast/sh4/sh4_math_backend.hpp"

#include <sh4zam/shz_sh4zam.h>

namespace ue::platform::dreamcast::sh4 {
namespace {

shz_vec2_t ToShz(core::Vec2 v) noexcept {
    return shz_vec2_init(v.x, v.y);
}
shz_vec3_t ToShz(core::Vec3 v) noexcept {
    return shz_vec3_init(v.x, v.y, v.z);
}
shz_quat_t ToShz(core::Quat q) noexcept {
    return shz_quat_init(q.w, q.x, q.y, q.z);
}
core::Vec2 FromShz(shz_vec2_t v) noexcept {
    return {v.x, v.y};
}
core::Vec3 FromShz(shz_vec3_t v) noexcept {
    return {v.x, v.y, v.z};
}
core::Quat FromShz(shz_quat_t q) noexcept {
    return {q.w, q.x, q.y, q.z};
}

}  // namespace

core::Vec2 Add(core::Vec2 a, core::Vec2 b) noexcept {
    return FromShz(shz_vec2_add(ToShz(a), ToShz(b)));
}
core::Vec2 Sub(core::Vec2 a, core::Vec2 b) noexcept {
    return FromShz(shz_vec2_sub(ToShz(a), ToShz(b)));
}
core::Vec3 Add(core::Vec3 a, core::Vec3 b) noexcept {
    return FromShz(shz_vec3_add(ToShz(a), ToShz(b)));
}
core::Vec3 Sub(core::Vec3 a, core::Vec3 b) noexcept {
    return FromShz(shz_vec3_sub(ToShz(a), ToShz(b)));
}
float Dot(core::Vec3 a, core::Vec3 b) noexcept {
    return shz_vec3_dot(ToShz(a), ToShz(b));
}
core::Vec3 Cross(core::Vec3 a, core::Vec3 b) noexcept {
    return FromShz(shz_vec3_cross(ToShz(a), ToShz(b)));
}
core::Vec3 Normalize(core::Vec3 value) noexcept {
#if defined(UE_SH4_ALLOW_APPROXIMATE_MATH)
    return FromShz(shz_vec3_normalize_safe(ToShz(value)));
#else
    return value.Normalized();
#endif
}
core::Quat Multiply(core::Quat a, core::Quat b) noexcept {
    return FromShz(shz_quat_mult(ToShz(a), ToShz(b)));
}
core::Quat Normalize(core::Quat value) noexcept {
#if defined(UE_SH4_ALLOW_APPROXIMATE_MATH)
    return FromShz(shz_quat_normalize_safe(ToShz(value)));
#else
    return value.Normalized();
#endif
}
core::Quat NLerp(const core::Quat& a, const core::Quat& b, float t) noexcept {
#if defined(UE_SH4_ALLOW_APPROXIMATE_MATH)
    return FromShz(shz_quat_nlerp(ToShz(a), ToShz(b), t));
#else
    return pa::NLerp(a, b, t);
#endif
}
core::Quat SLerp(const core::Quat& a, const core::Quat& b, float t) noexcept {
#if defined(UE_SH4_ALLOW_APPROXIMATE_MATH)
    return FromShz(shz_quat_slerp(ToShz(a), ToShz(b), t));
#else
    return pa::Slerp(a, b, t);
#endif
}

}  // namespace ue::platform::dreamcast::sh4
