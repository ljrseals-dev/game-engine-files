#pragma once
#include <cmath>

namespace ue {

// Narkowicz 2016 ACES filmic approximation.
// a=2.51, b=0.03, c=2.43, d=0.59, e=0.14
inline float TonemapACES(float x) {
    const float a = 2.51f;
    const float b = 0.03f;
    const float c = 2.43f;
    const float d = 0.59f;
    const float e = 0.14f;
    return (x * (a * x + b)) / (x * (c * x + d) + e);
}

// ACES input matrix (sRGB → AP0) – precomputed for linear sRGB.
// Source: AMPAS aces-dev transforms/ctl/README-MATRIX.md
constexpr float ACES_INPUT[3][3] = {
    {0.59719f, 0.35458f, 0.04823f},
    {0.07600f, 0.90834f, 0.01566f},
    {0.02840f, 0.13383f, 0.83777f}
};

constexpr float ACES_OUTPUT[3][3] = {  // AP0 → sRGB
    { 1.60475f, -0.53108f, -0.07367f},
    {-0.10208f,  1.10813f, -0.00605f},
    {-0.00327f, -0.07276f,  1.07602f}
};

inline void TonemapACESRGB(float& r, float& g, float& b) {
    // Input matrix
    float ar = r, ag = g, ab = b;
    r = ACES_INPUT[0][0]*ar + ACES_INPUT[0][1]*ag + ACES_INPUT[0][2]*ab;
    g = ACES_INPUT[1][0]*ar + ACES_INPUT[1][1]*ag + ACES_INPUT[1][2]*ab;
    b = ACES_INPUT[2][0]*ar + ACES_INPUT[2][1]*ag + ACES_INPUT[2][2]*ab;
    // Tonemap
    r = TonemapACES(r);
    g = TonemapACES(g);
    b = TonemapACES(b);
    // Output matrix
    ar = r; ag = g; ab = b;
    r = ACES_OUTPUT[0][0]*ar + ACES_OUTPUT[0][1]*ag + ACES_OUTPUT[0][2]*ab;
    g = ACES_OUTPUT[1][0]*ar + ACES_OUTPUT[1][1]*ag + ACES_OUTPUT[1][2]*ab;
    b = ACES_OUTPUT[2][0]*ar + ACES_OUTPUT[2][1]*ag + ACES_OUTPUT[2][2]*ab;
}

}  // namespace ue
