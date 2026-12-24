# UE-MESHOPT-01 — Optional Offline Mesh Asset-Cooking Adapter

## Decision

Integrate upstream meshoptimizer as an **optional host-side asset-processing tool**, not as a mandatory engine runtime dependency. The default Unrealistic Engine build remains C++17 and standard-library-only. No meshoptimizer source is copied into this repository and CMake never downloads dependencies.

## Pinned upstream evidence

- Repository: https://github.com/zeux/meshoptimizer
- Release: v1.3
- Commit: `9e1f07b159d3cb777f1c67ed31fc11fd117986f4`
- Upstream release commit signature: GitHub API reports `verified=true`.
- Release source archive: `meshoptimizer-1.3.tar.gz`
- Release archive SHA-256: `d50a0b5e1323ba437c9db32f89436c20652b7393445f8e18c88ae64445b67b77`
- License: MIT; retain upstream LICENSE/notice when distributing the dependency or binaries.

The exact release and API documentation are available at https://github.com/zeux/meshoptimizer/tree/9e1f07b159d3cb777f1c67ed31fc11fd117986f4. Upstream describes its stable vertex-cache, overdraw, and vertex-fetch algorithms and their recommended order.

## Implemented adapter boundary

`tools/meshopt_asset_pipeline.hpp` wraps only the stable triangle-list pipeline:

1. Validate finite vertex attributes, non-empty triangle index list, and index bounds.
2. Optimize triangle order for vertex cache.
3. Optionally optimize overdraw (default threshold 1.05).
4. Reorder vertices and rewrite indices for vertex-fetch locality.
5. Validate output index bounds and report input/output vertex counts.

No simplification, quantization, meshlet generation, remeshing, topology welding, or format importer is enabled. The adapter is an offline tool API and is not included by `include/ue/ue.hpp`.

## Build opt-in

Supply a separate checkout at the exact commit:

```sh
git clone https://github.com/zeux/meshoptimizer.git external/meshoptimizer
git -C external/meshoptimizer checkout --detach 9e1f07b159d3cb777f1c67ed31fc11fd117986f4
cmake -S . -B build-meshopt \
  -DUE_WERROR=ON \
  -DUE_ENABLE_MESHOPT_TOOLS=ON \
  -DUE_MESHOPT_SOURCE_DIR="$PWD/external/meshoptimizer"
cmake --build build-meshopt --parallel 2
ctest --test-dir build-meshopt --output-on-failure -R meshopt
./build-meshopt/ue_meshopt_asset_bench 256
```

The CMake option checks the exact Git commit before adding the upstream subdirectory. It disables upstream demo, gltfpack, shared-library, and install options. The dependency is therefore isolated to the explicit host-side tooling build.

## Validation contract

The integration test checks invalid input rejection, cache/fetch-only mode, index bounds, triangle count, and geometry preservation (triangle vertex positions are compared independent of triangle and vertex order). The benchmark reports deterministic grid workload size, input/output bytes, and adapter time. It does not claim GPU speedup because the current renderer is software-only and there is no GPU mesh backend.

## Platform boundary

- Desktop host asset-cooking: intended optional target, pending CI execution.
- Default C++17 engine: no new dependency.
- Dreamcast / SH-4 runtime: meshoptimizer is not linked or required; compatibility is NOT VERIFIED and not claimed.
- No upstream assets or sample models are imported.

## Acceptance gate

Accept only after the opt-in CI job verifies the pinned checkout, compiles the adapter, runs its CTest, and captures a benchmark artifact. Compare baseline and optimized asset metrics before claiming an actual game/runtime performance gain. This milestone optimizes offline data ordering; it does not create a 3D renderer or glTF importer.

## Current evidence

**NOT RUN by authoring session:** CMake configure/build, adapter CTest, benchmark, SH-4/KallistiOS compile, or runtime renderer integration. CI is the execution authority.
