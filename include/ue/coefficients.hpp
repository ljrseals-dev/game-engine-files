#pragma once

namespace ue {

// Central registry for all tunable "interpersonal" / procedural animation coefficients.
// These can be Brute-Genius searched or exposed to tools/editors.
struct CoefficientRegistry {
    // Verlet / spring tails
    float tail_damping          = 0.985f;
    float tail_stiffness        = 18.0f;
    float spring_damping        = 0.3f;
    float spring_freq           = 180.0f;

    // Flocking / boids
    float flock_sep_weight      = 1.5f;
    float flock_align_weight    = 1.0f;
    float flock_cohesion_weight = 0.8f;
    float flock_max_speed       = 8.0f;
    float flock_sep_radius      = 1.2f;
    float flock_neighbor_radius = 4.0f;

    // Walker / IK
    float walker_ik_smoothing   = 0.2f;
    float walker_stance_frac    = 0.55f;
    float walker_step_height    = 0.15f;
    float pelvis_smooth         = 0.25f;

    // Ball / physics
    float ball_restitution      = 0.82f;
    float ball_gravity          = -22.0f;

    // Colour pipeline defaults (can be overridden per-scene)
    float bloom_threshold       = 0.9f;
    float bloom_intensity       = 0.04f;
    float exposure_ev100        = 0.0f;
    float grade_saturation      = 1.05f;
    float grade_contrast        = 1.05f;
    float grade_gain            = 1.0f;
};

// Global default instance (override per world if needed)
inline CoefficientRegistry& DefaultCoefficients() {
    static CoefficientRegistry reg;
    return reg;
}

}  // namespace ue
