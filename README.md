# Unrealistic Engine

**Header-only C++17 procedural animation + Unreal-class colour pipeline.**

Unrealistic Engine extends the [procedural-anim](https://github.com/ljrseals-dev/procedural-anim) toolkit into a real-time capable renderer with:

- **HDR frame buffer** (linear float RGBA)
- **Physically based exposure** (EV100 + compensation)
- **ACES filmic tonemapper** (Narkowicz approximation + full input/output matrices)
- **Bloom** (5-level mip chain, threshold + intensity)
- **Colour grading** (saturation, contrast, gain, gamma, optional 3D LUT)
- **Scene file loader** (flat text, zero dependencies)
- **Coefficient registry** for all procedural “interpersonal” / smoothing weights
- **HLSL post-process compute shader** ready for GPU backends

**v0.4** adds a deterministic runtime/lifecycle, a hardened World, a renderer interface with a software backend, 2D rigid-body physics, keyframe/state-machine animation, a resource manager, a strict transactional scene format with save/load, input injection, a headless host and a software-rendered editor prototype. See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the module map and feature matrix and [docs/VALIDATION.md](docs/VALIDATION.md) for exactly what was verified (and what was not). This is a prototype engine; it makes no claim of Unreal Engine parity, has no GPU backend and no native window.

Everything remains pure C++17 / standard library only on the CPU path. The original procedural systems (squash & stretch, Verlet tails, boids, two-bone IK + pelvis) are preserved and composed via an Unreal-style `World → Actor → Component` runtime.

![viewport](docs/viewport.gif)

## Quick start

```bash
cmake -S . -B build && cmake --build build
ctest --test-dir build --output-on-failure      # 45 tests: unit, demos, output verification (outputs land in build/outputs)
./build/ue_viewport          # regenerates docs/viewport.gif (run from the repo root)
./build/ue_scene_viewer scenes/viewport.scene out.gif
./build/ue_pipeline_demo docs                    # ACES + bloom demo GIF into docs/
./build/ue_demo_physics_playground out_dir       # any of the nine ue_demo_* programs; arg = output directory
./build/ue_inspect gif out_dir/demo_multi_actor.gif 90   # independent output verification
./build/ue_bench                                  # timing measurements
# sanitizers:  cmake -S . -B build-asan -DUE_SANITIZE=address,undefined -DCMAKE_BUILD_TYPE=Debug
```

Or without CMake:

```bash
g++ -std=c++17 -Wall -Wextra -O2 -Iinclude examples/viewport.cpp -o viewport
./viewport
```

## Audio (optional)

MIDI music and SoundFont collision sounds: see [docs/AUDIO.md](docs/AUDIO.md).

## New in v0.3 — Character Simulation

Full game-loop character with:

- **State machine**: Idle → Run → Jump → Land
- **Velocity-driven squash & stretch** + spring recovery
- **Optional Verlet scarf/tail** secondary motion
- Scene-loader support (`component Character ...`)
- Demo: `ue_character_sim` → `docs/character_sim.gif`

```cpp
auto& ch = actor.AddComponent<CharacterComponent>();
ch.inputX = 1.0f;          // driven by gameplay / AI
ch.wantJump = true;        // one-shot
// scaleX / scaleY / state / frameIndex available for rendering & VFX
```

## Architecture

| Layer | Headers | Role |
|-------|---------|------|
| `pa/` | `math.hpp`, `spring.hpp`, `chain.hpp`, `ik.hpp`, `boids.hpp`, `cartoon.hpp`, `foot.hpp`, `noise.hpp` | Pure procedural animation primitives |
| `eng/` | `core.hpp`, `components.hpp`, `canvas.hpp`, `gif.hpp`, `engine.hpp`, `scene.hpp` | Unreal-style World/Actor/Component, software renderer, GIF encoder, scene loader |
| `core/`, `runtime/`, `input/` | `result`, `math`, `time`, `configuration`, `engine`, `lifecycle`, `scheduler`, `application`, `input`, `action_map` | v0.4: errors without exceptions, deterministic RNG/clock/fixed stepper, Engine lifecycle, headless host |
| `graphics/`, `pipeline/` | `renderer`, `render_device`, `framebuffer`, `primitives`, `image_io`, `hdr`, `exposure`, `lut` | v0.4: renderer interface + software backend, PPM/PNG/GIF IO, HDR helpers |
| `physics/`, `animation/` | `physics_world`, `collision`, `constraints`, `animation`, `character`, `skeletal_model`, `procedural` | v0.4: rigid bodies, keyframes, state machine, IK integration |
| `resources/`, `scene/`, `editor/` | `resource_manager`, `scene`, `editor` | v0.4: handles/cache, scene save/load, editor prototype |
| `ue/`  | `tonemap.hpp`, `bloom.hpp`, `color_grading.hpp`, `render_pipeline.hpp`, `coefficients.hpp` | HDR → Bloom → ACES → Grade → Gamma pipeline + tunable coefficients |

```cpp
#include "ue/ue.hpp"
using namespace ue;

World world;
Actor& a = world.Spawn("Ball", {0, 5, 0}, 0);
a.AddComponent<BallComponent>();
// … tick, draw with Canvas, then:
std::vector<float> hdr = /* linear RGBA */;
RenderPipeline pipe;
RenderSettingsEx s;
s.bloom.intensity = 0.08f;
s.grading.saturation = 1.1f;
pipe.Process(hdr, w, h, s);   // in-place ACES + bloom + grade
```

## Colour pipeline details

1. **Bloom** – extract pixels above threshold, 2× downsample chain, additive upsample.
2. **Exposure** – a gain of `2^(EV100 + compensation)` applied to linear light (so the value is a *stop offset*, not an absolute photographic EV; `pipeline/exposure.hpp` has physical EV100 helpers).
3. **ACES** – Hill's sRGB→ACES-fit input matrix, Narkowicz curve, ACES-fit→sRGB output matrix. (Earlier versions labelled these matrices "AP0"; they are the widely used Hill/Stephen Hill fit matrices, not true AP0.) The curve's asymptote is about 1.033, so the final stage clamps.
4. **Grading** – luminance-preserving saturation, contrast around 0.5, gain, gamma, optional trilinear 3D LUT.
5. **Display gamma** – 2.2.

`shaders/post_process.hlsl` mirrors the CPU tonemap/grade/gamma stage order and constants; `tests/test_pipeline.cpp` checks that textually and numerically. It does **not** implement bloom or the 3D LUT, and it has **not been compiled or run** (no `dxc`/GPU in the validation environment): treat it as UNVERIFIED on a GPU.

## Coefficient registry

All tunable procedural weights live in `ue::CoefficientRegistry` so they can be exposed to tools or exhaustively searched:

```cpp
auto& c = DefaultCoefficients();
c.tail_damping = 0.985f;
c.flock_sep_weight = 1.5f;
c.walker_ik_smoothing = 0.2f;
// …
```

## Scene files

See `scenes/viewport.scene`. Statements are `world`, `render`, `view`, `actor`, `component`. Unknown keys or types fail loudly.

## Optional host-side mesh asset cooking

An opt-in meshoptimizer v1.3 adapter is available for deterministic indexed-triangle asset preparation. The default engine remains standard-library-only; no automatic dependency download or runtime link is introduced. See [UE-MESHOPT-01](docs/performance/UE-MESHOPT-01.md) for the pinned revision, license evidence, build command, and acceptance limits.

## Related technical references

- [anime.js](https://github.com/juliangarnier/anime) — JavaScript animation library useful for web-based editor interfaces, UI transitions, and browser-side motion. Reference only; Anime.js 3.2.2 remains browser-only and is not a native C++ runtime dependency.
- [SH4ZAM](https://github.com/gyrovorbis/sh4zam) — external SH-4 math/linear-algebra reference for a possible optional Dreamcast backend. The pinned source audit, MIT license, engine math-convention comparison, C++17 caveats, and verification plan are documented in [docs/references/sh4zam.md](docs/references/sh4zam.md). No SH4ZAM dependency or SH-4 backend is currently integrated.


## License

MIT (same as the upstream procedural-anim toolkit).

## Credits

- Procedural systems & engine layer: [ljrseals-dev/procedural-anim](https://github.com/ljrseals-dev/procedural-anim)
- ACES matrices: AMPAS aces-dev
- Narkowicz filmic approximation (2016)
