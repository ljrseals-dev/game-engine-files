# UE-01 Repository Baseline Audit

**Repository:** ljrseals-dev/game-engine-files  
**Base branch:** main  
**Audited base commit:** b2bf6245b787e6fb36dd1aca6f61f422ae43bfdf  
**Audit branch:** feat/unrealistic-engine-ue-roadmap-ue01  
**Audit scope:** GitHub repository metadata, recursive main tree, CMakeLists.txt, README.md, architecture/validation documents, web package, animation bridge/timeline/editor and open pull-request metadata.

## Executive finding

Unrealistic Engine is already a substantial C++17 prototype, not an empty engine. The default branch contains a header-only native engine with deterministic runtime foundations, software rendering, HDR/post-processing, 2D physics, animation, resource management, scene serialization, a headless editor and a browser animation workbench.

The correct strategy is incremental completion and evidence-driven integration. Do not recreate existing systems or treat research engines as implementation dependencies.

## Repository facts observed

- Default branch: `main`.
- Native library: CMake INTERFACE target `ue`, exposing `include/` and requiring C++17.
- Project version in CMake: 0.4.0.
- Native tests, examples, demos and inspection/benchmark tools are registered in CMake.
- Native optional audio is controlled by `UE_AUDIO`.
- Warning-as-error mode is controlled by `UE_WERROR`.
- Sanitizers are selected through `UE_SANITIZE`.
- Browser package pins `animejs` 3.2.2 and `vite` 6.0.7.
- Browser package scripts include `test`, `serve` and `build`.
- Browser animation bridge has schema version 1, clip validation and deterministic track sampling.
- Browser timeline already includes keyframe selection/editing, drag movement, clipboard, undo/redo, JSON load/export and graph visualization code.
- Main includes an animation integration workflow with native C++17 build/CTest and browser contract/build jobs.
- Repository license metadata reports MIT; third-party components still require individual license inventory.

## Existing native architecture observed

- `include/pa/`: procedural animation primitives.
- `include/eng/`: legacy World/Actor/Component, canvas and scene-facing engine layer.
- `include/core/`: result/status, math, time, configuration, logging and types.
- `include/runtime/`: engine lifecycle, application, scheduler and runtime orchestration.
- `include/graphics/`: framebuffer, renderer, render device, camera, materials, primitives, viewport and image I/O.
- `include/pipeline/` and `include/ue/`: HDR, exposure, LUT, bloom, tone mapping and color grading.
- `include/physics/`: collision, rigid bodies, constraints, spatial hash and physics world.
- `include/animation/`: clips, player, bridge, graph, procedural animation, skeletal model and timeline.
- `include/resources/`: resource manager.
- `include/scene/`: scene serialization/loading.
- `include/editor/`: headless/software editor prototype.
- `tests/`: native unit and integration tests.
- `examples/`, `scenes/`, `tools/`: executable examples, scene fixtures and diagnostics.

## Known limitations already documented by main

The existing architecture document explicitly identifies important gaps:

- No native interactive window/platform host implementation.
- No GPU renderer; GPU render device is an interface only.
- HLSL post-process shader has not been compiled or executed on a GPU.
- Image decoding is intentionally limited; PNG support is a stored-deflate subset.
- Physics is translation-only, with no angular dynamics or continuous collision detection.
- Scene files do not yet describe physics or animation components.
- The editor is headless/software-rendered; no native window.
- MSVC is unverified in the existing report.
- Dreamcast/SH-4 compatibility is not established by the inspected main-branch evidence.
- glTF import/export is not established by the inspected main-branch file inventory.

These are gaps to validate and prioritize, not permission to rewrite existing modules.

## Existing pull requests requiring separate coordination

At audit time, the repository had open draft work including:

- PR #10 — ANIME-11 production runtime increment.
- PR #9 — executable animation graph and skeletal retargeting runtime.
- PR #7 — universal installation foundation.

These branches are separate from this UE-01 audit. Do not merge them wholesale or assume their code is present on main. In particular, PR #7 documents that its branch diverged from main and requires selective integration and renewed validation.

## Baseline validation interpretation

The existing `docs/VALIDATION.md` reports a historical v0.4 validation run: GCC Release with warnings-as-errors, Clang Release, GCC ASan/UBSan and CTest 45/45. Those are repository-documented historical results, not a fresh execution against this audit branch.

This audit did not execute a local compiler, CMake, CTest, Node, browser automation, sanitizer, GPU toolchain or SH-4 toolchain. All such execution is **NOT RUN** in this audit.

## Immediate build commands for CI or a native development machine

```sh
cmake -S . -B build -DUE_WERROR=ON
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure

cmake -S . -B build-asan -DUE_SANITIZE=address,undefined -DCMAKE_BUILD_TYPE=Debug
cmake --build build-asan --parallel 2
ctest --test-dir build-asan --output-on-failure

cd web
npm ci
npm test
npm run build
```

Use `npm ci` only after a committed lockfile exists. The audited web tree did not contain a lockfile, so CI currently uses `npm install`; lockfile generation and dependency pinning should be handled as a separate, reviewable task.

## UE-01 disposition

**Audit:** completed from repository source and metadata inspection.  
**Build/tests during this audit:** NOT RUN.  
**Acceptance:** INSUFFICIENT_EVIDENCE until the audit branch's CI executes and results are inspected.
