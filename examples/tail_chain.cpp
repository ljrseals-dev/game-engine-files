// A tail hanging off a moving hip, simulated with a Verlet chain.
#include <cstdio>
#include "pa/pa.hpp"
using namespace pa;

int main() {
    VerletChain tail;
    tail.Init({0, 1, 0}, {0, -1, 0}, 8, 0.15f);
    tail.gravity = {0, -4.0f, 0};
    std::printf("frame  hip.x   tip.x   tip.y\n");
    for (int f = 0; f <= 180; ++f) {
        Vec3 hip{std::sin(f * 0.05f) * 1.5f, 1.0f, 0};
        tail.Step(hip, 1 / 60.0f);
        if (f % 20 == 0) std::printf("%3d    %+.2f   %+.2f   %.2f\n", f, hip.x, tail.p.back().x, tail.p.back().y);
    }
    return 0;
}
