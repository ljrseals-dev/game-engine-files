# Animation Graph Runtime — GAME-ENGINE-FILES-ANIME-10

## Scope of this implementation increment

This branch adds a first executable native graph-runtime slice. It is not the completed ANIME-10 milestone.

### Implemented source

- `include/animation/graph_runtime.hpp`
  - Typed graph pins and nodes.
  - Output-to-input connection validation.
  - Pin type checking, missing-node/pin diagnostics, duplicate node/pin rejection.
  - Directed-cycle detection.
  - Executable state machine using the existing `AnimationPlayer` and `AnimationClip`.
  - Boolean and float parameters, comparison conditions, transitions, transition cross-fades, clip events, and state entry/exit events.
- `include/animation/retargeting.hpp`
  - Explicit one-to-one source/destination bone mappings.
  - Bind-pose-relative translation, rotation-delta and scale retargeting.
  - Mapping and pose validation.
- `include/animation/skeletal_model.hpp`
  - Rejects non-finite bind transforms and zero-length quaternions.
  - Normalizes accepted bind rotations.
  - Rejects invalid pose transforms and non-finite per-bone masks.
  - Forward kinematics returns no world pose for invalid local transforms.
- Tests registered in CMake:
  - `ue_test_animation_graph_runtime`
  - `ue_test_animation_skeletal_runtime`

## Reproducible validation commands

Run from a clean checkout of this branch:

```sh
cmake -S . -B build -DUE_WERROR=ON
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
cmake -S . -B build-asan -DUE_WERROR=ON -DUE_SANITIZE=address,undefined -DCMAKE_BUILD_TYPE=Debug
cmake --build build-asan --parallel 2
ctest --test-dir build-asan --output-on-failure
```

Execution status for this connector-driven implementation session: **NOT RUN**. A prior clone attempt in this environment failed DNS resolution for `github.com`; no local build, CTest, browser test, production build, package-consumer test, or sanitizer result is claimed. CI on the exact pull-request head must be inspected separately.

## Integration baseline

- Main baseline: `b2bf6245b787e6fb36dd1aca6f61f422ae43bfdf` (merge commit for PR #8).
- PR #8 is merged to `main`; its feature head was `4874a524dcf6b537f3e76f1bd105e20ab68d33f6`.
- PR #7 remains open/draft at `2ce9e59ff0c864b5788e3448ac62684c33bef819`.
- PR #7 compared with the current main baseline is **diverged**: 8 commits ahead, 54 behind, merge base `38be78444a8ae5e838c7abbe13e930cdd9c92cac`. Its CMake diff also omits animation tests present on main. Do not merge the PR #7 branch wholesale. Port the install/export changes selectively while preserving the current mainline test inventory, then validate external consumers.

## Remaining ANIME-10 work — NOT VERIFIED / NOT IMPLEMENTED

- Complete executable node evaluation for clip, blend, blend tree, parameter, condition, event, output pose and time-sync nodes; topology validation is currently separate from state-machine execution.
- General graph serialization and versioned JSON interchange, including tangents, graph topology, skeletons, events and unknown-field policy.
- Complete skeletal clip-channel binding, bone mapping UX, retargeting coverage for hierarchy/root-motion conventions, and production skinning integration.
- Unified character controller (locomotion, jump/fall/land/turn and upper-body layers).
- Procedural time-step hardening, deterministic replay tests, secondary-motion stability, and separation of retrieval/prediction/generation/playback.
- Browser graph authoring/interchange and preview cancellation/resource cleanup.
- Selective PR #7 install/export integration, installed header verification and external CMake consumer tests.
- Browser lockfile, browser tests, production build, native CI, browser CI, sanitizers, and exact-head workflow run evidence.

Do not describe this increment as production-ready or as satisfying the full milestone acceptance criteria.
