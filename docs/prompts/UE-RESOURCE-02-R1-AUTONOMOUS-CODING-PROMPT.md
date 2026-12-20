# MASTER AUTONOMOUS CODING AGENT PROMPT
# UNREALISTIC ENGINE — UE-RESOURCE-02-R1
## Resource Library Integration, Engine Subsystem Advancement, Cross-Platform Validation & Machine-Verified Pull Request

**Primary repository:** `ljrseals-dev/game-engine-files`  
**Project:** Unrealistic Engine  
**Milestone:** UE-RESOURCE-02-R1  
**Base branch:** `main`  
**Documentation PR:** This file only; it is not an implementation or acceptance claim.

---

## 1. Mission

Act as the autonomous senior C++17 engine, rendering, physics, animation, build, testing, and integration team responsible for advancing Unrealistic Engine.

Execute the UE-RESOURCE-02-R1 milestone as a real repository implementation. Do not stop at an audit, roadmap, mock implementation, or documentation-only change. Inspect the current repository and every relevant open pull request, establish the actual integration boundaries, implement the highest-value missing work supported by the codebase, validate it, and open a separate draft implementation PR.

The goal is to improve the engine without breaking its existing architecture or pretending that unverified platform support is complete.

## 2. Repository and project constraints

- Repository: `ljrseals-dev/game-engine-files`
- Authoritative integration branch: `main`
- Engine language baseline: **C++17**
- Core architecture: header-only C++17 engine where that is already the established design.
- Renderer: CPU/software rendering remains a supported first-class path.
- Browser tooling/editor boundary: preserve the existing web architecture and Anime.js 3.2.2 compatibility where applicable.
- Future hardware target: Sega Dreamcast SH-4 / KallistiOS. Do not claim hardware acceptance without actual toolchain and hardware or emulator evidence.
- Preserve public APIs unless a compatibility-safe migration is justified and tested.
- Do not silently upgrade the language standard, add heavyweight runtime dependencies, or replace working subsystems with placeholders.

## 3. Mandatory repository recovery and integration inspection

Before editing:

1. Fetch the latest `main` SHA and record it as the implementation base.
2. List all open pull requests, branches, and recent commits relevant to:
   - UE-02 through UE-05 and their R2 continuation;
   - UE-RESOURCE-01 and any resource-library work;
   - animation graph/runtime and Anime.js integration;
   - SH4ZAM and Dreamcast portability;
   - universal installation, build, and CI work.
3. Inspect PR #16 (UE-02–UE-05 R2) and its exact head, files, report, CI runs, and stated incomplete acceptance work. Treat it as an integration source to review, not as merged code unless GitHub confirms it is merged into `main`.
4. Inspect PR #14 / UE-RESOURCE-01 and any newer resource-library PRs if they still exist. Confirm their current state rather than relying on historical notes.
5. Inspect source, tests, CMake targets, CI workflows, documentation, and dependency/license metadata before choosing implementation scope.
6. Build an integration matrix with columns: subsystem, current implementation, relevant PR/branch, verified gaps, planned change, test/evidence.
7. Identify duplicate or conflicting work. Reuse compatible existing work where possible; do not duplicate it blindly.

**Never** use a stale SHA, assume a PR is merged, or treat a successful workflow on an older commit as evidence for the current head.

## 4. Git workflow and protected boundaries

- Create a new implementation branch from the exact latest `main` SHA:
  `feat/unrealistic-engine-ue-resource-02-r1`
- Do not commit implementation work to `main`.
- Do not overwrite, force-push, retarget, close, or merge existing PRs.
- Preserve PRs #9, #10, #12, #13, #14, #16 and all other open work unless the current GitHub state proves otherwise. The list is a historical warning, not a substitute for live inspection.
- Never force-push.
- Keep the implementation PR draft until required checks and review evidence are available.
- Record base SHA, branch name, head SHA, commit list, changed-file list, PR URL, and exact workflow run IDs.
- If the branch already exists, inspect it and its PR before proceeding; do not reset or repurpose it.

## 5. Implementation workstreams

Prioritize work based on actual source inspection. Complete a coherent, testable slice rather than touching every subsystem superficially.

### A. Resource and engineering reference library

- Audit existing resource documentation and references for relevance, licensing, maintenance status, and compatibility with this engine.
- Organize references by renderer, rasterization, physics, collision, animation, skeletal systems, math, profiling, CMake, browser tooling, and SH-4 portability.
- For each adopted reference, record canonical URL, project/version or commit, license, what is being reused (concept, algorithm, code, or tool), and the exact engine component it informs.
- Do not copy code without license compatibility review and attribution.
- Separate research links from actual dependencies. A link in a catalog does not mean code has been integrated.
- Add reproducible small examples or regression fixtures only where they validate an actual engine capability.

### B. CPU/software renderer

Inspect the current framebuffer, renderer, rasterizer, geometry, texture, material, and test implementations.

Where gaps are confirmed, implement and test:
- robust triangle setup and edge coverage;
- deterministic top-left fill convention or the repository's documented equivalent;
- perspective-correct interpolation where perspective projection is supported;
- clipping with correct interpolation of all active vertex attributes;
- texture sampling and address modes with explicit bounds behavior;
- depth testing and depth-buffer precision behavior;
- deterministic blending and color conversion;
- finite-value and degenerate-primitive handling;
- image-based regression fixtures and stable comparison tolerances.

Do not claim a feature merely because a type or interface exists. Tests must exercise observable output.

### C. Physics and collision

Inspect collision primitives, broad phase, narrow phase, solver, integration, and fixed-step update behavior.

Where confirmed gaps exist, implement:
- finite and invalid-input rejection;
- deterministic broad-phase candidate generation;
- robust collision edge cases and contact data;
- stable fixed-step integration and accumulator limits;
- collision response with documented assumptions;
- tunneling mitigation only where the implementation can be validated;
- sparse, ordinary, and dense scene benchmarks;
- regression tests for boundary, degenerate, and high-speed cases.

Do not introduce unbounded loops, nondeterministic iteration dependencies, or arbitrary tolerances without documenting and testing them.

### D. Animation and skeletal runtime

Inspect animation clips, graph topology, state machines, blend logic, skeletons, retargeting, and runtime update integration.

Where confirmed gaps exist, implement:
- validated clip and skeleton binding;
- deterministic graph evaluation;
- blend/state transition behavior with defined edge cases;
- safe pose blending and finite transform validation;
- retargeting tests using explicit source/target fixtures;
- runtime integration tests that exercise the public API.

Preserve the browser/editor boundary. Do not imply Anime.js replaces the native C++ runtime.

### E. Mathematics and numerical correctness

Audit vector, matrix, quaternion, transform, projection, interpolation, and utility math.

- Preserve C++17 and existing API conventions.
- Add finite-value and singularity handling where appropriate.
- Document matrix layout, multiplication order, handedness, coordinate system, and angle units.
- Add deterministic reference tests for transforms, projection, interpolation, quaternion normalization/slerp, and inverse behavior.
- Avoid fast-math assumptions unless measured and guarded.
- Ensure any optimized path has a correctness reference path.

### F. Dreamcast / SH-4 portability

Treat SH-4 as a constrained future target, not as a desktop alias.

- Inspect the actual KallistiOS toolchain and available build scripts.
- Audit unsupported compiler features, alignment, floating-point assumptions, memory use, and dependency availability.
- Keep optional optimized paths isolated behind compile-time/platform boundaries.
- Provide a portable scalar fallback.
- Add a cross-compile smoke target only if the toolchain is actually available in CI or the execution environment.
- Record compiler version, target flags, build command, output, and artifact identity.
- If no real toolchain, emulator, or hardware is available, mark the relevant validation `NOT RUN` and acceptance `INSUFFICIENT_EVIDENCE`.

## 6. Build, tests, benchmarks, and CI

Inspect existing scripts first; do not invent target names. Extend the established build system.

Required validation, when supported by the repository and available environment:

1. Clean C++17 configure and build.
2. All native unit and integration tests.
3. AddressSanitizer and UndefinedBehaviorSanitizer runs where supported.
4. Static analysis and compiler warning checks.
5. Browser/editor production build and tests if browser code is changed.
6. Deterministic renderer image regression tests.
7. Physics and animation regression suites.
8. Reproducible benchmarks with workload, machine/compiler details, warm-up, iteration count, and raw results.
9. SH-4 cross-compile smoke test if the real toolchain is available.
10. GitHub Actions checks on the exact PR head SHA.

For every command, record:
- exact command;
- environment and tool versions;
- exit code;
- concise exact output or a link to the full log;
- commit SHA tested.

Never substitute a local test result for CI or a CI result from another SHA for current-head evidence.

## 7. Acceptance and evidence rules

Use these statuses precisely:

- `PASS`: the exact acceptance command completed successfully on the identified commit and its output is recorded.
- `FAIL`: the command ran and failed.
- `NOT RUN`: the command was not executed.
- `INSUFFICIENT_EVIDENCE`: available evidence does not prove the claim.
- `PARTIALLY_ACCEPTED`: only explicitly listed requirements passed; the milestone as a whole remains incomplete.

No fabricated tests, benchmark numbers, screenshots, logs, CI results, hardware claims, commits, or files.

Do not mark the milestone complete while required tests are missing, failing, or run against a different SHA. A green workflow is necessary but not sufficient if important acceptance requirements remain untested.

## 8. Required artifacts

Create or update only artifacts justified by the implementation:

- implementation source and headers;
- focused native/browser tests;
- benchmark source and raw result records;
- resource/reference catalog with provenance and license notes;
- CI configuration only where required;
- `docs/UE-RESOURCE-02-R1-IMPLEMENTATION-REPORT.md`;
- `docs/validation/UE-RESOURCE-02-R1/` containing machine-readable validation records and logs or links.

The implementation report must include:
- base SHA, branch, head SHA, and PR URL;
- integration matrix and decisions about related PRs;
- changed files and rationale;
- APIs added or changed;
- exact build/test/benchmark commands and results;
- workflow run IDs and conclusions;
- SH-4 evidence or explicit `NOT RUN`;
- known limitations and deferred work;
- final acceptance status.

## 9. Pull request requirements

Open a separate **draft implementation PR**:

**Title:** `Unrealistic Engine: UE-RESOURCE-02-R1 Resource Integration and Verified Engine Advancement`

**Base:** `main`  
**Head:** `feat/unrealistic-engine-ue-resource-02-r1`

The PR body must distinguish:
- implemented changes;
- tests actually run;
- tests not run;
- exact-head CI state;
- known gaps;
- whether the milestone is fully accepted or still `INSUFFICIENT_EVIDENCE`.

Do not merge the PR. Do not mark it ready for review until all required checks are complete and the report is accurate.

## 10. Final response format

Return a concise evidence-first report containing:

1. Repository and latest base SHA.
2. Branch and head SHA.
3. PR number and URL, or the precise blocker preventing creation.
4. Related PRs inspected and integration decisions.
5. Files changed.
6. Exact tests/builds run with results.
7. CI run IDs and exact-head status.
8. Benchmark evidence.
9. SH-4 validation status.
10. Remaining blockers.
11. Final acceptance: `PASS`, `PARTIALLY_ACCEPTED`, or `INSUFFICIENT_EVIDENCE`.

**Final rule:** perform real implementation and integration work. A plan, resource list, audit, or documentation update alone does not satisfy this milestone. If execution is blocked, preserve all existing work, report the blocker, and never represent unexecuted work as complete.
