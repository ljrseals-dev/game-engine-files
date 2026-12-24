# GAME-ENGINE-FILES — Autonomous Build, Open-PR Recovery & Animation Integration Prompt

**Repository:** `ljrseals-dev/game-engine-files`  
**Ground truth:** `main`  
**Baseline at prompt creation:** `0c0788c721e99cdb449a6f446c588869f55cef7e`  
**Build objective:** complete the C++17 Unrealistic Engine foundation, recover every open PR without losing work, prioritize production animation, and deliver a deterministic 2D game using procedural-material textures.

## 0. Operating rules — mandatory

1. Inspect the live repository, all open PRs, branch ancestry, changed files, comments/reviews, workflow definitions, and exact-head CI before editing.
2. Treat `main` as ground truth. Create a new branch from the current main SHA before making changes. Never force-push, rewrite shared history, or merge unrelated branches wholesale.
3. Preserve work from every open PR. For divergent branches, use selective, reviewable integration or a new consolidation branch. Record every source PR, source head SHA, base SHA, selected files/commits, conflicts, and disposition.
4. Never merge with red, missing, stale, skipped-required, or uninspected CI. A passing run on a prior commit is not evidence for the current head.
5. Never weaken `-Werror`, delete tests, skip tests, loosen assertions, or convert failures to warnings to obtain a green build.
6. Report exact commands, workflow run IDs, job names, outcomes, commit SHAs, artifact links, and test counts. Mark anything not executed as **NOT RUN**. Use **INSUFFICIENT_EVIDENCE** where proof is incomplete.
7. No fabricated files, commits, test results, benchmark results, performance claims, platform support, or release readiness.
8. Keep optional dependencies optional. Pin versions/commits and verify hashes, license notices, transitive dependencies, and platform boundaries. No automatic source downloads during ordinary builds.
9. Keep the default C++17 runtime standard-library-only unless a separately reviewed decision approves otherwise. Host-side tools must not silently become runtime dependencies.
10. Keep Dreamcast/SH-4 work isolated behind a separately qualified backend. Do not claim KallistiOS, AICA, browser, desktop, or hardware support without target-specific build and runtime evidence.

## 1. Open-PR inventory and required disposition

The live inventory at prompt creation contains these open PRs:

| PR | Topic | Current recorded head | Required work |
|---|---|---|---|
| #7 | Universal CMake installation | `2ce9e59ff0c864b5788e3448ac62684c33bef819` | Reconcile diverged branch; selectively port install/export, package config, consumer test and packaging. Preserve current main CMake test inventory. Do not merge wholesale. |
| #9 | ANIME-10 graph and skeletal runtime | `3e6c3109b9b836ce80e1e598866d2855436cdff8` | Compare against #10. Its recorded CTest run 50107363681 failed 49/51. Treat as a source of work, not proof of completion. Supersede only after all unique changes are accounted for. |
| #10 | ANIME-11 production runtime | `829839e36aef5c92996dd40f8e251cab58216939` | Priority animation PR. Exact-head Animation Integration run 50111234103 passed native build/CTest and browser contract/production build. Still incomplete: graph node evaluation, blend trees/time sync/output pose, nested state machines, skeletal clip binding, IK, retargeting coverage, controller, deterministic replay, serialization, browser editor/interchange, sanitizer and install-consumer coverage. |
| #12 | UE-01 roadmap/baseline | `55a77050c7443242a7259351e98bd3e7a000704a` | Reconcile docs/validation records against current main and current feature evidence. Keep claims conservative; do not duplicate stale status. |
| #18 | UE-02–UE-05 R3 | `526ff235beb0afc1c2f2b894b18561dca927576d` | Large integration PR. Exact-head CI was not found at prompt creation. Inspect all 37 changed files, reconcile overlaps with #10 and current main, then build/test native, browser and sanitizer configurations. |

PR #25, optional meshoptimizer host asset cooking, was merged to main as commit `0c0788c721e99cdb449a6f446c588869f55cef7e`. Its first post-merge validation exposed two concrete mainline defects that must be fixed before treating the integration baseline as green:

- `tests/test_acceleration.cpp:20`: `-Werror=misleading-indentation` caused native compilation failure.
- `docs/resources/resources.json`: meshoptimizer used unsupported adoption status `OPTIONAL_HOST_TOOL`; the validator accepts `OPTIONAL_DEPENDENCY` (or another explicitly enumerated status).

Fix these defects without suppressing warnings or weakening validation, then rerun all relevant workflows on the resulting exact commit.

### Branch/PR recovery method

- Compare every source branch with current main before integration.
- Preserve branch heads; do not rebase or force-push user work.
- Port minimal, logically grouped changes into a fresh integration branch based on current main.
- Resolve CMake conflicts by preserving all currently registered tests and targets.
- Do not copy stale validation claims forward. Re-run checks and replace evidence with exact-head results.
- Keep a PR draft while implementation or required evidence remains incomplete.
- Close a PR as superseded only after its unique changes are demonstrably integrated and a replacement PR identifies the source PR and commit lineage.

## 2. Animation system — highest priority

Build one authoritative, deterministic C++17 animation evaluator shared by native runtime and browser/editor tooling. Separate persistent animation documents, rig/asset references, mathematical evaluation, pose evaluation, blending, state-machine orchestration, constraints, preview UI, rendering, and interchange.

### Runtime requirements

- Complete executable graph evaluation for clip, parameter, condition, event, blend, blend tree, time synchronization, state machine and output-pose nodes.
- Typed graph validation: unique IDs, valid pins/directions/types, valid references, cycle rules, deterministic traversal order and actionable diagnostics.
- Explicit state-machine lifecycle, transition priority, transition interruption policy, cross-fade timing, event ordering, loop/hold/end behavior, nested machine behavior and cleanup.
- Skeletal clip-channel binding, hierarchy validation, bind-pose conventions, root motion, retarget mapping, scale/rotation handling and complete IK reachability/degeneracy validation.
- Animation layering and masks, additive/reference-pose semantics, deterministic blending, secondary motion and bounded time-step behavior.
- A character controller covering locomotion, acceleration/deceleration, idle/run, start/stop, jump/fall/land, turn, upper-body overlays and transitions.
- No unbounded allocation in hot evaluation paths without profiling evidence and an explicit allocation contract.
- Reject NaN, infinity, invalid quaternions, zero-length transforms, invalid weights, out-of-range masks and malformed clip data at API boundaries.
- Deterministic replay: identical logical input/tick streams must yield equivalent poses/events independent of render cadence where the documented timing model permits it.

### Serialization and editor requirements

- Versioned JSON interchange for graphs, parameters, clips, keyframes, tangents, curves, events, skeletons, retarget maps and unknown-field policy.
- Round-trip tests and migration tests for every supported schema version.
- Browser editor must author the same schema consumed by native runtime; no second competing animation semantics.
- Preview cleanup must release listeners, timers, animation handles and GPU resources on stop, reload, tab close and error paths.
- Preserve Anime.js as browser/editor-only. It is not a native C++ runtime dependency.
- Browser/native parity tests must compare evaluated logical frame state, pose channels and event traces against one authoritative contract.

### Required animation validation

1. Native configure/build with C++17 and `UE_WERROR=ON`.
2. Full CTest with exact test count and failure output.
3. ASan + UBSan configure/build/CTest.
4. Browser contract tests and production workbench build using a reproducible dependency lock.
5. Serialization round trips and malformed-input rejection.
6. Deterministic replay at at least two render cadences with matching logical results.
7. Skeletal tests: hierarchy, bind transforms, root motion, clip binding, retarget compatibility, IK reachable/unreachable/degenerate cases, masks, additive layers and event order.
8. Resource lifecycle soak: repeated play/stop/reload/teardown returns live listeners, timers, clips and handles to baseline.
9. Exact-head CI run IDs for every required workflow.

## 3. Core engine and subsystem integration

Reconcile UE-02 through UE-05 R3 work with current main and animation changes. Complete and test:

- World/Actor/Component lifecycle, explicit detach/removal, exactly-once EndPlay, traversal mutation protection and ownership safety.
- Scene serialization with versioned schema, stable IDs, unknown-field policy, reference validation, deterministic save/load and corruption rejection.
- Renderer clipping, depth, texturing, materials, lighting, camera transforms and deterministic software reference output.
- 2D and 3D physics validation, collision boundaries, continuous motion where required, angular dynamics, deterministic stepping and robust spatial acceleration.
- Resource manager ownership, handle invalidation, cache eviction and failure cleanup.
- Editor and browser schema parity.
- Benchmark harness with warmups, repeated samples, median/p95, workload identity, CPU/compiler/build metadata and output artifact. Benchmarks are informational until a stable baseline and controlled environment justify thresholds.

Every subsystem needs focused unit tests, cross-subsystem integration tests, negative/fuzz-style input validation, sanitizer coverage and a deterministic end-to-end demonstration.

## 4. Procedural-material texture and 2D game deliverable

Integrate `ljrseals-dev/procedural-material` / `marbles_math` as an offline asset-authoring source. The game runtime consumes baked textures and metadata; it must not require the procedural-material package at runtime.

Build a small, complete 2D game vertical slice that proves the engine is usable:

- Player movement, collision, camera, one playable level, hazards/enemies, collectables, UI/HUD, pause/restart and win/lose states.
- Use procedural-material-generated texture maps for the environment, tiles, sprites/material surfaces and effects where appropriate.
- Include base color/albedo, normal, roughness/metalness or other maps only where the material pipeline supports them; document channel packing and color-space rules.
- Bake deterministic texture assets offline. Store generator version, parameter set, seed, dimensions, color space, map role, source material ID, license/provenance, and SHA-256 in a manifest.
- Runtime asset loading must validate dimensions, format, channel count, manifest schema, hash and resource budget. Missing/invalid assets must fail with actionable errors or an explicit documented fallback.
- Include a small checked-in fixture set with clear rights/provenance; do not check in huge generated texture libraries.
- Demonstrate material rendering through the software reference renderer and compare deterministic output hashes or documented numeric/image tolerances.
- Keep the game simulation independent from frame rate. Record the configured fixed/variable-step policy and catch-up/drop behavior; input, logical tick, animation and collision must use the same clock contract.
- Include gameplay smoke tests, deterministic input replay, asset manifest validation, render output inspection and a short playthrough evidence artifact.
- The game is a proof-of-integration, not a claim of full engine production readiness.

## 5. Optional meshoptimizer asset cooking

The merged meshoptimizer v1.3 tool remains optional and host-side:

- Pin commit `9e1f07b159d3cb777f1c67ed31fc11fd117986f4`, verify source archive SHA-256 and MIT notices.
- Explicit external source checkout only; no automatic network fetch or vendoring.
- Keep default engine builds independent of meshoptimizer.
- Preserve the indexed-triangle-list input contract and documented optimization order.
- Validate geometry preservation, index bounds and deterministic output.
- Do not claim SH-4/Dreamcast runtime compatibility or GPU rendering from this asset-cooking integration.

## 6. CI, security and release gates

- Native: C++17 configure, full build, CTest, warnings-as-errors.
- Sanitizers: ASan/UBSan build and CTest.
- Web: pinned Node version, lockfile-based install, browser contract tests, production build.
- Integration: animation, renderer, physics, scene, resource and game vertical-slice tests.
- Packaging: CMake install/export consumer, archive inspection, package metadata and uninstall/upgrade preservation tests.
- Resource governance: machine-readable catalog validator; accepted enum values; license/commit/hash evidence.
- Platform matrix: Linux host first; Windows/macOS/browser as configured; SH-4 only after dedicated KallistiOS toolchain and hardware/emulator proof.
- Artifact review: inspect benchmark CSV, generated game outputs, install packages and any binary artifacts before acceptance.
- Dependency/security checks: pin versions, inspect transitive dependencies, scan binary assets and reject unreviewed executable/pickle payloads.
- CI must run against the PR merge ref and report the exact head SHA; no historical run may be substituted.

## 7. Required final engineering report

For every PR and the overall build, record:

- PR number, title, source branch, source head SHA, base SHA and current main SHA.
- Decision: integrate, keep separate, supersede, or block — with evidence.
- Files/commits ported and conflicts resolved.
- Workflow run IDs, job names, pass/fail/skipped status and relevant log excerpts.
- Native/browser/sanitizer/package/platform results and exact test counts.
- Artifact names, hashes and inspection outcome.
- Outstanding work, explicit NOT RUN items and evidence gaps.
- Merge recommendation only when all required checks are green on the exact candidate head.

**Acceptance state must remain INSUFFICIENT_EVIDENCE until all required gates pass. Never equate an open PR, successful compilation, a passing subset, or a generated demo with a completed engine.**


## 8. Recovery branch update — 2026-12-24

A recovery PR was opened as **PR #26** from `fix/pr-recovery-animation-ci-2026-12`, initially based on main `0c0788c721e99cdb449a6f446c588869f55cef7e`. It fixes the resource enum and two warnings-as-errors issues found during validation, and adds an ASan/UBSan job to Animation Integration.

Additional CI evidence after PR #26 was opened:
- Resource validation run `51538852022`: PASS.
- Animation Integration run `51538851998`: native and sanitizer builds/CTest still in progress at the time of this update; browser contract/production build PASS.
- UE-02–UE-05 run `51538852167`: browser job PASS; native and sanitizer still in progress at the time of this update.
- UE-PERF-01-RAY run `51538852131`: FAILED at `tests/test_graphics.cpp` because framebuffer readback arrays and a depth sample were not initialized before use. Corrected on PR #26 by zero-initializing the readback arrays and depth value; exact-head rerun required.
- The first mainline repair also fixed `tests/test_acceleration.cpp:20` misleading indentation. Do not treat that earlier failure as the only blocker.

PR #26 itself must remain draft until every required exact-head workflow is complete and green. Update this section with final run IDs and outcomes after the latest PR head has completed all checks.


## 9. Live PR recovery update — 2026-12-24

Ground truth remains current `main` at `6044e125cf56c629a51872d6cc167a03a562f8e1` at the time this recovery sequence began. Later merged commits must be recorded before the next integration branch is created.

### Animation PR reconciliation
- PR #9 and PR #10 were closed as superseded, not merged, after direct file comparison confirmed their graph runtime, retargeting, runtime tests and CMake test registrations are already present on main.
- Main's `include/animation/skeletal_model.hpp` contains the validation changes plus additional robustness; do not copy the older branch file over it.
- The old branches remain in GitHub; no history was rewritten.
- This is not ANIME-11 completion. Graph execution, blend trees/output pose, nested state machines, skeletal clip binding, root motion, controller, serialization, browser/native parity and deterministic replay remain acceptance work.

### Procedural 2D game PR #27
- Branch: `feat/game-01-procedural-2d-vertical-slice`.
- Corrected include order in `include/graphics/primitives.hpp` so procedural texture declarations are available before framebuffer dependencies.
- Expanded Animation Integration workflow path filters to include `include/graphics/**` and the game branch.
- Corrected-head native run `51540246701`: build PASS; CTest PASS, 54/54; browser contract/production build PASS.
- ASan/UBSan remained in progress at the time of this update.
- Do not call the game complete: player/game-state loop, renderer queue/camera integration, collision/gameplay, scripted replay and inspected game artifact remain outstanding.

### Installation PR #28 — selective PR #7 recovery
- Branch: `integration/cmake-install-mainline-2026-12`.
- PR #7's stale branch was 8 commits ahead / 169 behind main and diverged. Its package work was selectively ported; no stale CMake file was copied wholesale.
- PR #28 adds relocatable `UnrealisticEngine::ue`, installed headers/export/config, a staged external consumer CTest, TGZ packaging and a dedicated workflow.
- Exact-head CMake install package run `51540497666`: PASS.
- Meshoptimizer optional asset pipeline run `51540497675`: PASS.
- Baseline performance run `51540497682`: PASS.
- Portable BVH, UE-R3, UE-02–UE-05 and Animation Integration were still running at the time of this update.
- Do not close PR #7 until the replacement PR is fully validated and its unique changes are confirmed preserved.

### UE-R3 selective recovery PR #30
- Branch: `integration/ue-r3-renderer3d-component-detach-2026-12`.
- Selectively ports the software 3D renderer, deterministic renderer demo/tests, validated framebuffer hot path and guarded component detachment with lifecycle tests.
- The old PR #18 branch is 16 commits ahead / 86 behind main and diverged; its whole CMake/core/world files were not copied.
- Exact-head run `51540771067` (UE-R3 mainline integration) was running native and ASan/UBSan jobs at this update.
- PR #18's exact-head Animation Integration run `51539165238` passed; its R3 native job remained in progress. Historical R3 run `50590259685` passed on an older head and is not a substitute for current-head evidence.
- Do not close PR #18 until PR #30 is green and all unique R3 changes are accounted for.

### Roadmap PR #29
- Branch: `docs/ue-roadmap-mainline-refresh-2026-12`.
- Adds this current-main UE-01→UE-10 roadmap and refreshes the evidence and subsystem boundaries.
- Original PR #12 remains open until this replacement is reviewed and merged. Its old validation records are not current evidence.

### Current no-merge rule
Keep PRs #27, #28, #29 and #30 draft/open until their exact-head workflows and artifact inspections finish. Do not infer completion from queued, running, historical or partial jobs. Local configure/build/CTest remain NOT RUN where container DNS prevented cloning; GitHub Actions is the recorded execution authority for these increments.


## 10. Latest exact-head validation update — 2026-12-24

### PR #30 UE-R3 mainline integration
- Exact head: `6efd03e48867d2b7451899527f0f882ab6d85ac7`.
- Run `51540771067`, native job `159288916979`: configure PASS, warnings-as-errors build PASS, full CTest **56/56 PASS**.
- New renderer checks: `demo_renderer3d` PASS; `check_renderer3d_png` PASS.
- Artifact `ue-r3-native-evidence`, SHA-256 `4f5ff544f6623aeefcb20bead53c9730f460ad246004e21990545fed9ca37125`.
- ASan/UBSan job `159288916227`: build PASS; sanitizer CTest was still running at this update.
- Do not merge until sanitizer CTest completes and artifact contents are inspected.

### PR #27 procedural texture
- Exact head `22f04f5fedd180e75a581996e0ed01ed63036d4a`.
- Animation Integration run `51540246701`: native build PASS, CTest **54/54 PASS**, browser contract/production build PASS; ASan/UBSan CTest still running.
- UE-02–UE-05 run `51540246543`: native build/CTest PASS, browser PASS, ASan/UBSan PASS.
- Portable BVH `51540246418`, meshoptimizer `51540246368`, performance baseline `51540246364`: PASS.

### PR #28 CMake installation
- Exact head `9210481e12e413e0132f615c5c0da15ed5b14052`.
- CMake install package run `51540497666`: PASS.
- Meshoptimizer `51540497675`, performance baseline `51540497682`, portable BVH `51540497600`: PASS.
- UE-R3 `51540497652`, UE-02–UE-05 `51540497614`, Animation Integration `51540497635`: browser/native portions had passed or were still running as reported; sanitizer and remaining native checks still in progress.

### Remaining exact-head jobs
- PR #27 Animation Integration ASan/UBSan.
- PR #18 UE-R3 native validation (older source branch; do not merge).
- PR #28 UE-R3, UE-02–UE-05 and Animation Integration checks.
- PR #29 documentation branch's UE-R3 workflow.
- PR #30 ASan/UBSan CTest.

Keep all candidate PRs draft until every required exact-head check finishes, then inspect artifacts and reconcile source branches before merge/closure.
