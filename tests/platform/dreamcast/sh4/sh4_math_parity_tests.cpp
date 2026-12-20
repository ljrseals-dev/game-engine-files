#include <cmath>
#include <cstdio>
#include <fstream>
#include <limits>
#include <string>

#include "core/math.hpp"
#include "platform/dreamcast/sh4/sh4_math_backend.hpp"

namespace {
bool Near(float a, float b, float tolerance) {
    return std::isfinite(a) && std::isfinite(b) &&
           std::fabs(a - b) <= tolerance * (1.0f + std::max(std::fabs(a), std::fabs(b)));
}
bool Near(const ue::core::Vec3& a, const ue::core::Vec3& b, float t) {
    return Near(a.x,b.x,t) && Near(a.y,b.y,t) && Near(a.z,b.z,t);
}
bool Near(const ue::core::Quat& a, const ue::core::Quat& b, float t) {
    return Near(a.w,b.w,t) && Near(a.x,b.x,t) && Near(a.y,b.y,t) && Near(a.z,b.z,t);
}
}

int main(int argc, char** argv) {
    using namespace ue::core;
    using namespace ue::platform::dreamcast::sh4;
    int passed = 0, failed = 0;
    auto check = [&](bool ok) { ok ? ++passed : ++failed; };

    const Vec2 v2a{1.25f,-3.0f}, v2b{-2.0f,0.5f};
    const Vec2 v2sum = Add(v2a,v2b), v2sub = Sub(v2a,v2b);
    check(Near(v2sum.x, (v2a+v2b).x, 1.0e-6f) && Near(v2sum.y, (v2a+v2b).y, 1.0e-6f));
    check(Near(v2sub.x, (v2a-v2b).x, 1.0e-6f) && Near(v2sub.y, (v2a-v2b).y, 1.0e-6f));

    const Vec3 cases[]={{1,0,0},{-2,3,-4},{1.0e-4f,-2.0e-4f,3.0e-4f},{1.0e6f,-2.0e6f,3.0e6f}};
    for (const Vec3& a : cases) {
        const Vec3 b{-0.5f,2.0f,1.25f};
        check(Near(Add(a,b),a+b,2.0e-6f));
        check(Near(Sub(a,b),a-b,2.0e-6f));
        check(Near(Dot(a,b),a.Dot(b),2.0e-6f));
        check(Near(Cross(a,b),a.Cross(b),2.0e-6f));
        if (a.LengthSq() > 1.0e-12f) check(Near(Normalize(a),a.Normalized(),3.0e-4f));
    }
    check(Near(Normalize(Vec3{}),Vec3{},1.0e-6f));

    const Quat qa=Quat::FromAxisAngle(Vec3{0,1,0},0.7f);
    const Quat qb=Quat::FromAxisAngle(Vec3{1,0,0},-0.35f);
    check(Near(Multiply(qa,qb),qa*qb,2.0e-6f));
    check(Near(Normalize(Quat{0,0,0,0}),Quat{},1.0e-6f));
    check(Near(NLerp(qa,qb,0.35f),pa::NLerp(qa,qb,0.35f),3.0e-4f));
    check(Near(SLerp(qa,qb,0.35f),pa::Slerp(qa,qb,0.35f),5.0e-4f));

    const float nan=std::numeric_limits<float>::quiet_NaN();
    const float inf=std::numeric_limits<float>::infinity();
    check(!std::isfinite(Dot(Vec3{nan,0,0},Vec3{1,0,0})));
    check(!std::isfinite(Dot(Vec3{inf,0,0},Vec3{1,0,0})));

    if (argc > 1) {
        std::ofstream json(argv[1]);
        if (!json) return 90;
        json << "{\"suite\":\"sh4_math_parity\",\"passed\":" << passed
             << ",\"failed\":" << failed
             << ",\"tolerances\":{\"vector_relative\":2e-6,\"normalization_relative\":3e-4,\"quaternion_nlerp_relative\":3e-4,\"quaternion_slerp_relative\":5e-4},"
             << "\"degenerate_vector\":\"zero\",\"degenerate_quaternion\":\"identity\"}\n";
    }
    std::printf("SH4 math parity: %d passed, %d failed\n",passed,failed);
    return failed == 0 ? 0 : 1;
}
