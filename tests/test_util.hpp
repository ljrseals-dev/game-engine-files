#pragma once
// Tiny shared test harness: CHECK counts failures, Finish() prints a summary and returns the exit code.
#include <cmath>
#include <cstdio>
#include <string>

namespace tu {
inline int& Fails() { static int f = 0; return f; }
inline int& Total() { static int n = 0; return n; }
inline bool Near(double a, double b, double t = 1e-4) { return std::fabs(a - b) <= t; }
inline int Finish(const char* name) {
    std::printf("%s: %d/%d checks passed\n", name, Total() - Fails(), Total());
    return Fails() ? 1 : 0;
}
}  // namespace tu

#define CHECK(c) do { ++tu::Total(); if (!(c)) { ++tu::Fails(); std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define CHECK_NEAR(a, b, t) do { ++tu::Total(); if (!tu::Near((a), (b), (t))) { ++tu::Fails(); std::printf("FAIL %s:%d: %s ~ %s (%g vs %g)\n", __FILE__, __LINE__, #a, #b, (double)(a), (double)(b)); } } while (0)
