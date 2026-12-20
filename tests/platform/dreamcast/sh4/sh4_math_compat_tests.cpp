#include <cmath>
#include <sh4zam/shz_sh4zam.h>

int main() {
    const shz_vec2_t a2 = shz_vec2_init(1.0f, 2.0f);
    const shz_vec2_t b2 = shz_vec2_add(a2, shz_vec2_init(3.0f, 4.0f));
    if (b2.x != 4.0f || b2.y != 6.0f) return 1;

    const shz_vec3_t a = shz_vec3_init(1.0f, 2.0f, 3.0f);
    const shz_vec3_t b = shz_vec3_init(-2.0f, 1.0f, 4.0f);
    const shz_vec3_t sum = shz_vec3_add(a, b);
    const shz_vec3_t cross = shz_vec3_cross(a, b);
    if (sum.x != -1.0f || sum.y != 3.0f || sum.z != 7.0f) return 2;
    if (std::fabs(shz_vec3_dot(a, b) - 12.0f) > 1.0e-6f) return 3;
    if (cross.x != 5.0f || cross.y != -10.0f || cross.z != 5.0f) return 4;
    const shz_vec3_t unit = shz_vec3_normalize_safe(a);
    if (std::fabs(shz_vec3_dot(unit, unit) - 1.0f) > 2.0e-4f) return 5;

    const shz_quat_t identity = shz_quat_identity();
    const shz_quat_t q = shz_quat_init(0.9238795f, 0.0f, 0.3826834f, 0.0f);
    const shz_quat_t product = shz_quat_mult(identity, q);
    const shz_quat_t nlerp = shz_quat_nlerp(identity, q, 0.5f);
    const shz_quat_t slerp = shz_quat_slerp(identity, q, 0.5f);
    if (std::fabs(product.w - q.w) > 2.0e-4f) return 6;
    if (std::fabs(shz_quat_magnitude(nlerp) - 1.0f) > 2.0e-4f) return 7;
    if (std::fabs(shz_quat_magnitude(slerp) - 1.0f) > 2.0e-4f) return 8;
    return 0;
}
