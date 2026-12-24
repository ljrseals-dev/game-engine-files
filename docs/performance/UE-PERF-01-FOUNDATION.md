# UE-PERF-01 Foundation — Repository Audit and Baseline Contract

## Scope and evidence

- Repository: `ljrseals-dev/game-engine-files`
- Base branch: `main`
- Audited base commit: `bacade9434a7cd8f69746dff5a02de321033e238`
- Runtime language boundary: C++17.
- Build: CMake; `ue_bench` is already a registered executable.
- Repository-wide `AGENTS.md` discovery: no matching file exists in the audited main tree.
- This document records source-backed implementation inventory, not a claim that every listed subsystem has been independently profiled.

## Existing subsystem inventory

| Subsystem | Source locations | Existing state on audited main | UE-PERF-01 action |
|---|---|---|---|
| Software rendering | `include/graphics/renderer.hpp`, `render_device.hpp`, `framebuffer.hpp`, `primitives.hpp` | Implemented CPU/software renderer and framebuffer | Preserve; profile rasterization and clipping before changing algorithms |
| Render queue | `include/graphics/render_queue.hpp` | Retained command vector; stable painter-order sort by layer, depth, submission sequence | Preserve transparent ordering; measure sort/submission costs |
| GPU abstraction | `include/graphics/render_device.hpp` | GPU interface exists; no implemented GPU device in documented baseline | Block GPU claims until a real backend exists |
| 2D camera / viewport culling | `include/graphics/camera.hpp`, `viewport.hpp`, `render_device.hpp` | Implemented camera transforms and per-primitive screen-space bounds rejection in the software device; `RenderStats` counts culled commands | Preserve existing culling; benchmark visibility overhead and add parity tests before changing it |
| 3D renderer | `include/graphics/*` | No complete 3D mesh renderer, GPU pipeline, or 3D visibility engine is established by the current architecture inventory | Research and design an additive future scope; do not report 3D optimization as implemented |
| Physics | `include/physics/physics_world.hpp`, `collision.hpp`, `spatial_hash.hpp`, `constraints.hpp` | 2D circle/AABB translation solver, spatial hash, sequential impulses, warm start and constraints; tested per architecture docs | Preserve; benchmark candidate counts and compare optimized broad phase to reference |
| Animation | `include/animation/*`, `include/pa/*` | Keyframes, clips, state machine, blending, FK, two-bone IK and procedural layers | Preserve; animation LOD and scheduling remain future work |
| Runtime scheduling | `include/runtime/scheduler.hpp`, `include/runtime/engine.hpp` | Deterministic simulation-time scheduler and fixed-step runtime | Extend with bounded work budgets only after explicit semantics/tests |
| Resource management | `include/resources/resource_manager.hpp` | Generational handles, cache, duplicate-load prevention, refcounts and explicit unload | Preserve ownership rules; add allocation/cache metrics before eviction changes |
| Scene / ECS-like world | `include/scene/scene.hpp`, `include/eng/scene.hpp`, `include/eng/components.hpp` | Actor/component world and strict transactional scene loading | Preserve; establish deterministic workload fixtures |
| Platform boundary | `include/platform/dreamcast/sh4/*`, `src/platform/dreamcast/sh4/*` | Optional isolated SH-4 math backend exists; target validation is not implied by host tests | Keep optional; separately validate KOS/SH-4 toolchain and emulator |
| Build / tests | `CMakeLists.txt`, `tests/*`, `.github/workflows/*` | Existing C++17 build, CTest and sanitizer workflow | Keep build contract; add independent performance workflow |

## Known gaps and evidence limits

1. The documented renderer is a software renderer. GPU timing, GPU memory, GPU instancing, indirect draws, early-Z, and asynchronous GPU upload are unavailable until a real backend is implemented.
2. The established physics implementation is 2D. Polygon collision, rotation/angular dynamics, and CCD are not part of the documented baseline.
3. The current architecture does not establish a general-purpose 3D mesh rendering pipeline. The 3D work in the master prompt is therefore not an optimization pass over an existing 3D renderer.
4. No engine-level world chunk streaming, predictive prefetching, retained terrain cache, or adaptive quality policy is established by the audited architecture.
5. Process RSS, allocator churn, texture/geometry residency, and fragmentation are not currently instrumented by the benchmark tool.
6. Dreamcast host-side compatibility tests are not evidence of KallistiOS compilation, emulator behavior, or physical hardware performance.
7. Mazat character asset work is in open PR #21 and is not yet integrated into `main`. Do not couple UE-PERF-01 to unmerged character contracts.

## Baseline benchmark contract

The updated `tools/ue_bench.cpp` keeps the existing CMake target and preserves the original deterministic workload set and measures it repeatedly:

- Multi-actor world simulation over 3,000 fixed steps.
- Multi-actor scene canvas rendering over 100 frames at 640×360.
- 1,001-body 2D physics world over 120 fixed steps.
- 500-circle software-render workload over 50 frames at 640×360.
- HDR resolve workload at 640×360 over 10 resolves.

Each repetition reconstructs its workload outside the timed region. Warm-up and repetition counts are configurable. The report contains mean, median, P90, P95, P99, minimum, maximum, standard deviation, and raw samples in JSON; a Markdown summary is emitted alongside it. The historical positional scene-directory argument remains supported, with --scene-dir also available.

Default command:

```sh
cmake -S . -B build -DUE_WERROR=ON
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/ue_bench --warmup 2 --repetitions 15 \
  --json ue-perf-baseline.json --markdown ue-perf-baseline.md
```

The benchmark does not fabricate GPU or memory measurements. Those fields are explicitly marked unavailable in the JSON and Markdown reports. A benchmark result is comparable only when hardware, OS, compiler, build type, workload, warm-up and repetition settings match.

## Optimization acceptance gate

For each later optimization, retain the same deterministic input and report:

- Baseline and optimized raw samples from the same machine/build configuration.
- Mean, median, P95, P99 and maximum time.
- Correctness/reference comparison and visual parity where applicable.
- Memory deltas when instrumentation is available.
- Regressions in unrelated scenarios.
- Hardware applicability and platform validation level.

An optimization without a demonstrated target-workload improvement is REJECTED or DEFERRED. A code path that has not been exercised is PARTIAL or NOT RUN, never VERIFIED.

## Current milestone status

| Deliverable | Status |
|---|---|
| Main-branch source inventory | VERIFIED (source inspection) |
| Benchmark framework implementation | PARTIAL (written; build and execution pending CI) |
| Baseline measurements | NOT RUN |
| 2D rendering optimization | NOT RUN |
| 3D renderer optimization | BLOCKED by absent established 3D renderer |
| Physics optimization | NOT RUN |
| Memory instrumentation | NOT RUN |
| World streaming | NOT RUN |
| Adaptive runtime | NOT RUN |
| Dreamcast target validation | NOT RUN |
| Mazat / Aetherion integration | NOT RUN |

This foundation is intentionally additive. It does not claim UE-PERF-01 completion.
