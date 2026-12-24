# GAME-01 — Procedural 2D Game Vertical Slice

**Repository:** `ljrseals-dev/game-engine-files`  
**Target branch:** `feat/game-01-procedural-2d-vertical-slice`  
**Base:** `main` at `6044e125cf56c629a51872d6cc167a03a562f8e1`  
**Engine contract:** C++17, standard-library-only runtime by default  
**Status:** implementation contract; source implementation and runtime acceptance are NOT RUN.

## Objective

Deliver a small, complete, deterministic 2D action-platformer vertical slice using the existing Unrealistic Engine renderer, physics, animation and scene systems. All visual surface detail must be generated from deterministic procedural material functions or baked texture assets. Do not substitute flat-color primitives for the final material demonstration.

Working title: **Marblebound: The Resonant Caverns**. The player explores one compact cavern level, activates three resonators, avoids moving hazards and reaches an exit. The game must be playable from start to completion with keyboard input and a deterministic scripted-input mode for CI.

## Grounded repository capabilities

The current `main` exposes:
- `ue::graphics::Renderer` with software backend, `DrawRect`, `DrawCircle`, `DrawLine`, `DrawPolygon`, `DrawScreenRect`, viewport/camera support, framebuffer resolve and PNG output.
- `ue::graphics::Material` with linear RGB, alpha, HDR intensity and opaque/alpha/additive blend modes.
- `ue::graphics::Camera2D` with world/screen transforms and visible bounds.
- `eng::SceneLoader` for strict, transactional text scene loading.
- Existing physics, character, animation and deterministic demo/test infrastructure.
- CMake test targets and output verification tools.

These facts are not proof that a texture sampling or sprite-atlas API already exists. Inspect exact headers before use. Do not invent renderer methods or claim texture mapping is available without implementation.

## Required implementation increments

### GAME-01A — Texture/material foundation

1. Inspect framebuffer, render device, draw command, rasterizer, image I/O and material headers before designing the API.
2. Implement a deterministic CPU procedural texture representation with explicit width, height, pixel format, row stride and owned storage.
3. Provide deterministic generators for at least:
   - layered stone / cave wall,
   - rough ground / soil,
   - luminous resonator crystal,
   - hazard surface.
4. Use integer/fixed-point or otherwise specified deterministic sampling rules; seed every stochastic generator explicitly. No global RNG state.
5. Add validation for dimensions, overflow, allocation bounds, finite parameters and malformed image data.
6. Add texture sampling and a sprite/quad path to the software renderer. Preserve existing primitive APIs and their output.
7. Define filtering, wrap/clamp behavior, alpha semantics, color-space conversion and texture ownership/lifetime.
8. Add golden/property tests for deterministic output, edge coordinates, invalid inputs and repeatability.
9. Keep texture generation usable offline; no runtime network access or implicit downloads.

### GAME-01B — Playable game systems

1. Add a dedicated example target, source file and test registration without disturbing existing targets.
2. Implement title/start, playing, paused, victory and game-over states.
3. Implement player movement, jump, collision, health, hazard response and respawn.
4. Implement three interactable resonators, moving hazards, checkpoint and exit.
5. Use fixed-step simulation and deterministic input events. Separate simulation from rendering.
6. Add a camera follow system with bounded level extents.
7. Render world layers with generated materials, parallax background, animated characters, resonator glow and readable HUD.
8. Support keyboard input in an interactive target. If the repository has no portable window/input backend, document the limitation and keep the headless scripted mode fully testable; do not claim an interactive desktop build.
9. Add one complete level definition using the existing strict scene format where practical. Extend the schema only with tests and backward compatibility.

### GAME-01C — Animation integration

1. Reuse the authoritative animation API after reconciling PRs #9 and #10; do not duplicate graph or skeletal types.
2. Provide Idle, Run, Jump, Fall, Land, Hurt and Interact states.
3. Drive transitions from explicit game state and physics signals.
4. Add deterministic animation update tests, invalid-input tests and state-transition coverage.
5. Avoid claiming skeletal clip binding, blend trees, IK or graph serialization until those features are implemented and tested.

### GAME-01D — Demonstration and acceptance

1. Run the game twice with identical scripted input and compare canonical simulation-state hashes.
2. Verify generated texture hashes are stable for fixed seeds and parameters.
3. Produce a PNG screenshot and short GIF/sequence from the headless renderer; independently inspect dimensions and frame count.
4. Test game-state transitions, collision edges, hazard resets, resonator progression, pause/resume and victory.
5. Run native C++17 configure/build/CTest, `-Werror`, ASan/UBSan and browser contract/build checks where applicable.
6. Run install/export external-consumer checks after PR #7 is selectively reconciled.
7. Record exact commands, commit SHA, workflow run IDs, job names, test counts and artifact paths.
8. If any target is unavailable, report **NOT RUN** with the reason. Incomplete evidence is **INSUFFICIENT_EVIDENCE**.

## Required architecture boundaries

- Default runtime remains C++17 and standard-library-only.
- Asset baking tools are optional host-side tools; generated runtime assets must have a documented versioned format.
- Do not add an unpinned third-party runtime dependency.
- No automatic dependency downloads during ordinary configure/build.
- Dreamcast/SH-4 remains a separate qualified backend; do not imply this 2D game runs there without target-specific constraints, build and runtime evidence.
- Keep the renderer's software backend as the deterministic reference implementation.
- Preserve existing warning levels, assertions and tests. Never weaken checks to obtain green CI.
- No changes to unrelated repositories or branches.

## Integration and PR recovery

Open PRs #7, #9, #10, #12 and #18 are independent source material and must remain intact during this work. Inspect their current heads, changed files, reviews and exact-head CI before selectively integrating anything. Do not merge branches wholesale. Record source PR, source SHA, selected changes, conflicts and disposition.

The GAME-01 branch must remain based on current `main`; refresh only through a normal merge/rebase performed on this branch, never by force-pushing or rewriting shared branches. Do not merge this PR until all required acceptance checks pass on its exact head.

## Definition of done

A user can start the game, move and jump, interact with all three resonators, avoid hazards, reach the exit and win. The visible world uses deterministic generated textures, not only flat colors. The headless test completes the same scenario twice with identical state and texture hashes. The build and artifacts are independently verified, and every unsupported platform or unrun check is explicitly identified.

**Current truth:** this document is a scoped implementation contract only. No game source, runtime behavior, generated asset, screenshot, GIF, test pass or build success is claimed by this commit.
