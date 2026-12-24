# Unrealistic Engine — current mainline roadmap

**Repository:** `ljrseals-dev/game-engine-files`  
**Ground truth:** `main`  
**Baseline at refresh:** `6044e125cf56c629a51872d6cc167a03a562f8e1`  
**Language/runtime:** C++17, standard-library-only core by default  
**Status:** roadmap and evidence policy; this document does not declare any milestone complete.

## Baseline rules

- Extend current main rather than recreating existing systems.
- Treat source presence, documentation, CI, benchmark results and runtime/platform proof as separate evidence classes.
- Every claim must name the exact commit and workflow run(s) supporting it.
- A historical green run does not validate a later head.
- Keep unsupported or unexecuted work as `NOT RUN` or `INSUFFICIENT_EVIDENCE`.
- Do not merge stale/diverged branches wholesale. Selectively port unique changes onto a branch created from current main.
- Keep optional tools out of the default runtime and do not imply Dreamcast/SH-4 support without a dedicated KallistiOS build and runtime proof.

## Milestone map

| Milestone | Existing baseline | Remaining acceptance |
|---|---|---|
| UE-01 Architecture and governance | C++17 header-only engine, documented subsystems, build/recovery prompt | Refresh architecture map and machine-readable evidence against current main |
| UE-02 Core runtime | World, actors, components and lifecycle tests | Ownership, detach/remove semantics, traversal mutation safety, exactly-once teardown and sanitizer tests |
| UE-03 Rendering | CPU software framebuffer/rasterizer, camera, render queue, HDR path, BVH | Textured queue/camera path, clipping/depth correctness, image regression, 3D renderer validation and benchmarks |
| UE-04 Physics | Existing 2D physics/collision foundation | Stable fixed-step, collision edge cases, angular/continuous dynamics only when implemented and tested |
| UE-05 Animation | Graph topology/state-machine and skeletal/retarget/IK foundations present on main | General graph evaluation, blend trees/output pose, clip binding, nested machines, controller, versioned interchange, deterministic replay |
| UE-06 Browser editor | Browser workbench and Anime.js tooling | Reproducible lockfile, native/browser schema parity, preview lifecycle cleanup, production build |
| UE-07 Assets/resources | Resource management and optional host-side meshoptimizer path | Asset manifests, provenance/hash/budget validation, cache/lifetime tests and install-consumer checks |
| UE-08 Scene serialization | Existing scene loader and round-trip examples | Versioned schema, stable IDs, unknown-field policy, transactional load, corruption and migration tests |
| UE-09 Platform/build | CMake host build, optional SH-4 math/backend gates | Relocatable package, host OS matrix, offline packaging, dedicated KallistiOS toolchain proof |
| UE-10 Product vertical slice | Renderer, physics, animation and procedural texture foundation | Complete deterministic 2D game, scripted replay, texture manifests, render output inspection and playable artifact |

## Animation branch reconciliation

The original PR #9 and #10 branches were closed as superseded after checking that their graph runtime, retargeting, tests and CMake test registration already exist on current main. Current main's `skeletal_model.hpp` contains the validation changes and additional robustness; do not overwrite it with the older feature-branch copy.

This does **not** mean ANIME-11 is complete. Required remaining animation work includes:
- Executable graph node semantics and output-pose evaluation.
- Blend trees, time sync, nested state machines and deterministic transition policy.
- Skeletal clip binding, root motion and retarget compatibility.
- IK reachability/degeneracy tests and animation layering/masks.
- Character controller and deterministic replay across render cadences.
- Versioned JSON serialization, migration and browser/native parity.
- ASan/UBSan, lifecycle soak and exact-head CI.

## Procedural 2D game vertical slice

The game work is tracked separately in PR #27 (`Marblebound: The Resonant Caverns`). The current increment adds deterministic stone texture generation and textured rectangle rasterization. It is not yet a complete game.

Acceptance requires:
- Texture/sprite commands through renderer queue and camera transforms.
- Player movement, collision, hazards, interactables, checkpoint and exit.
- Start/pause/victory/game-over states and fixed-step deterministic simulation.
- Baked procedural textures with generator version, seed, dimensions, map role, color space, provenance and SHA-256 manifest.
- Scripted headless input replay, stable state/texture hashes and inspected render output.
- Native, warnings-as-errors, sanitizer and relevant integration workflows on exact PR head.

## Installation and dependency boundaries

The CMake package port is tracked separately in PR #28. It must preserve current test and optional-target configuration, export `UnrealisticEngine::ue`, install public headers and pass a staged external consumer test. TGZ is the default development archive; DEB/RPM remain opt-in. This is not a desktop application installer.

meshoptimizer v1.3 remains an optional host-side asset cooker only. No automatic downloads or mandatory runtime dependency. Dreamcast/SH-4 is a separate target and requires toolchain/emulator/hardware evidence.

## Required evidence record per increment

Record branch, base SHA, head SHA, changed paths, source PR lineage, exact CI run IDs, job names, pass/fail/skipped outcomes, test counts, artifact names and hashes, and any `NOT RUN` items. Do not mark a milestone accepted based only on a successful build or one passing workflow.
