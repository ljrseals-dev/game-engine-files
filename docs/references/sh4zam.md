# SH4ZAM reference and SH-4 compatibility audit

**Milestone:** SH4ZAM-01  
**Engine repository:** `ljrseals-dev/game-engine-files`  
**Engine baseline:** `main` at `b2bf6245b787e6fb36dd1aca6f61f422ae43bfdf`  
**Upstream:** [gyrovorbis/sh4zam](https://github.com/gyrovorbis/sh4zam)  
**Audited upstream ref:** `master` at `d4b531899a69e0c43ff42e242d4dcd5735c795b8`  
**Upstream CMake version:** 0.11.0  
**License:** MIT; copyright 2025–2026 Falco Girgis and SH4ZAM contributors.

This is a source-backed technical reference and feasibility assessment. It does not vendor SH4ZAM, add a dependency, add SH-4 code to the engine, or claim a working Dreamcast backend.

## 1. What SH4ZAM provides

SH4ZAM is a standalone math, linear-algebra, trigonometry, quaternion, complex-number and memory-operations library. Its SH-4 implementation uses hand-written SuperH assembly and the Dreamcast SH-4 floating-point unit. It also has a portable software backend for non-SH-4 targets.

The upstream public API includes:

- C vector types and operations for 2D, 3D and 4D vectors.
- Matrix types and operations, including 4x4 matrices and 3x4 transform forms.
- Quaternion initialization, rotation construction, interpolation and related operations.
- Scalar and trigonometric routines.
- The XMTRX API, which manages the SH-4 FPU's 16-register matrix back-bank.
- Complex/FFT and optimized memory operations.

The upstream README explicitly asks consumers not to copy SH4ZAM source into other projects. The supported integration approaches are its KallistiOS ports package or a pinned Git submodule. Unrealistic Engine should therefore keep this as an external optional dependency if adoption is later justified.

## 2. Upstream provenance and source audit

| Item | Finding |
|---|---|
| Repository | [gyrovorbis/sh4zam](https://github.com/gyrovorbis/sh4zam) |
| Audited commit | [d4b531899a69e0c43ff42e242d4dcd5735c795b8](https://github.com/gyrovorbis/sh4zam/commit/d4b531899a69e0c43ff42e242d4dcd5735c795b8) |
| Upstream version in CMake | 0.11.0 |
| License | MIT; verified from upstream `LICENSE` at the audited commit |
| Build languages | C, C++, and ASM |
| C language mode | C11 |
| C++ language mode | CMake sets C++20 (not REQUIRED); do not assume the complete C++ API is C++17-compatible |
| SH-4 implementation | `source/sh4/` plus `include/sh4zam/inline/sh4/` |
| Portable implementation | `source/sw/` plus `include/sh4zam/inline/sw/` |
| KallistiOS | README states SH4ZAM is integrated into kos-ports and installed as part of the KOS ports setup |
| Tests | Upstream has an optional `SHZ_ENABLE_TESTS` CMake option; upstream claims physical-hardware validation in its README |
| Engine adoption | Not adopted; no source copied or dependency added |

Important CMake observations from the pinned upstream source:

- The project enables C, C++, and ASM.
- It sets C11 and C++20 language modes.
- The library target's implementation sources are C files plus SH-4 assembly selected for `PLATFORM_DREAMCAST`; the CMake file also lists the software implementation.
- The SH-4 backend is selected for Dreamcast builds; the portable software backend is the default elsewhere.
- SH4ZAM exposes a C API through `include/sh4zam/shz_sh4zam.h` and a separate C++ API through `include/sh4zam/shz_sh4zam.hpp`.
- The C API is the most promising language boundary for an engine adapter, but a C++17 translation unit including and calling that API has not yet been compiled here. Treat C++17 interoperability as **POSSIBLE, NOT VERIFIED**, not as a compatibility guarantee.
- The SH-4 implementation requires the SH-4 single-precision FPU mode. Upstream documents `-m4-single` or `-m4-single-only`; compiler flags and ABI must match the selected KallistiOS toolchain.

### Compatibility matrix

| Area | Finding | Status |
|---|---|---|
| C interface | Public C API and C11 build mode are present | Source verified |
| C++ interface | Public C++ API exists; upstream CMake selects C++20 | C++17 not verified |
| C++17 adapter through C API | Architecturally plausible, but no compile smoke test performed | Not verified |
| C++20 dependency | Upstream CMake sets `CMAKE_CXX_STANDARD 20`; do not import this setting into engine targets | Verified |
| SH-4 assembly | SH-4-specific inline assembly and `.s` sources exist | Source verified |
| Desktop compatibility | Portable software backend is documented and included in CMake | Source verified; engine integration not tested |
| KallistiOS compatibility | Upstream README documents official kos-ports integration | Upstream-documented; local KOS build not run |
| License | MIT, copyright 2025–2026 Falco Girgis and contributors | Verified |
| Tests | Upstream optional unit-test target exists | Source verified; not run in this milestone |
| Performance | Upstream publishes hardware cycle measurements and benchmark facilities | No engine-comparable result collected |

## 3. SH-4 hardware techniques and constraints

The upstream SH-4 documentation identifies several instructions and mechanisms relevant to math acceleration:

- `FIPR`: four-component vector dot product; upstream documents reduced precision.
- `FTRV`: transforms a 4-vector using the 4x4 matrix held in the FPU back-bank.
- `FSCA`: computes sine and cosine from the SH-4 16-bit fixed-point angle representation.
- `FSRRA`: approximate reciprocal square root; input must be positive.
- `FMAC`: floating-point multiply-accumulate.
- `FRCHG`: swaps the front and back floating-point register banks.
- `XMTRX`: SH-4's 16-register back-bank used as the active 4x4 matrix.
- Store queues, cache-line operations and prefetch are used by selected memory routines.

The SH-4 backend is not simply a faster generic C++ math implementation. It has FPU mode, register-bank, alignment, precision, cache and memory ownership constraints. In particular:

- The SH-4 path expects single-precision FPU mode.
- Keep `double` values and unintended precision-mode changes away from SH4ZAM assembly paths.
- SH4ZAM's 4x4 matrix type requires 8-byte alignment; use its documented unaligned APIs where required.
- Its `FIPR`, `FSCA` and `FSRRA` paths have approximation/error characteristics. They must not silently replace deterministic engine operations whose tolerances or semantics differ.
- Store-queue and cache-line routines are specialized memory operations, not general-purpose substitutes for the engine's ordinary memory handling.

See upstream [SH-4 FPU documentation](https://github.com/gyrovorbis/sh4zam/blob/d4b531899a69e0c43ff42e242d4dcd5735c795b8/doc/site/src/content/docs/concepts/sh4-fpu.md), [XMTRX API](https://github.com/gyrovorbis/sh4zam/blob/d4b531899a69e0c43ff42e242d4dcd5735c795b8/include/sh4zam/shz_xmtrx.h), [vector SH-4 implementation](https://github.com/gyrovorbis/sh4zam/blob/d4b531899a69e0c43ff42e242d4dcd5735c795b8/include/sh4zam/inline/sh4/shz_vector_sh4.inl.h), and [matrix SH-4 implementation](https://github.com/gyrovorbis/sh4zam/blob/d4b531899a69e0c43ff42e242d4dcd5735c795b8/include/sh4zam/shz_matrix.h).

## 4. Unrealistic Engine math baseline

Inspected engine files at the baseline commit:

- `include/pa/math.hpp`
- `include/core/math.hpp`
- `include/eng/core.hpp`
- `include/animation/animation.hpp`
- `CMakeLists.txt`

The current math model is smaller than SH4ZAM's general-purpose 3D math API:

| Concept | Unrealistic Engine baseline | SH4ZAM baseline |
|---|---|---|
| Vector2 | `ue::core::Vec2` | `shz_vec2_t` |
| Vector3 | `pa::Vec3`, aliased as `ue::core::Vec3` | `shz_vec3_t` |
| Vector4 | No engine Vector4 type found in inspected math headers | `shz_vec4_t` |
| Matrix3 | `ue::core::Mat3`, a 2D affine matrix with named scalar fields | 3x3 matrix API |
| Matrix4 | No engine Matrix4 type found in inspected math headers | `shz_mat4x4_t` |
| Quaternion | `pa::Quat`, aliased as `ue::core::Quat` | `shz_quat_t` |
| Transform | `eng::Transform`: position, rotation, scale | No directly equivalent engine-level Transform contract established |
| Dot/cross | Vec2 dot and scalar 2D cross; Vec3 dot and 3D cross | Vector dot/cross APIs |
| Normalization | Guarded Vec2/Vec3 and quaternion normalization | SH4ZAM vector/quaternion routines, including approximate SH-4 paths |
| Quaternion interpolation | Engine NLerp and Slerp | SH4ZAM Lerp, NLerp, Slerp and SQUAD APIs |

### Convention comparison

| Convention | Unrealistic Engine | SH4ZAM |
|---|---|---|
| Quaternion component order | W, X, Y, Z | W, X, Y, Z |
| Quaternion product | Hamilton product; documented as applying the right operand first, then the left | Verify exact operation semantics at each called API; do not infer from storage order alone |
| 2D matrix convention | Column-vector transform: `p' = M * p`; translation in `tx, ty` | 4x4 matrices are column-major |
| 4x4 matrix storage | No engine Matrix4 type found | Column-major; `shz_mat4x4_t` requires 8-byte alignment |
| Coordinate handedness | Not explicitly declared in the inspected engine math contract | Right-handed world/view; left-handed screen/clip |
| Angle units | Engine quaternion axis-angle uses radians | Radians by default; explicit degree and u16 variants also exist |
| Numeric precision | Single-precision `float` math | Single-precision `float` API |
| Approximation tolerance | Engine uses its own small epsilons and normalization guards | SH4ZAM documents approximate FPU operations and a deliberately loose default epsilon |

The matching WXYZ quaternion layout is useful but does not establish semantic equivalence. The engine's coordinate handedness is not formally declared in the inspected headers, so no coordinate-system equivalence claim is made. There is no engine Matrix4 storage order to compare yet. The 2D Mat3 layout is a named-field affine representation, not a drop-in memory-compatible SH4ZAM 4x4 matrix.

Any future adapter must convert component-by-component and must not reinterpret-cast or bit-cast engine structs into SH4ZAM structs. Matrix conversion must explicitly map rows/columns and homogeneous coordinates. Quaternion conversion must preserve WXYZ while separately validating multiplication, rotation and interpolation semantics.

## 5. Recommended integration boundary

No backend source or dependency is added in SH4ZAM-01. The inspected engine has no existing platform directory or 3D Matrix4 interface, and its CMake target is an INTERFACE library requiring C++17.

If future evidence supports implementation, use an isolated, opt-in boundary such as:

```text
include/
  platform/
    dreamcast/
      sh4/
        sh4_math_backend.hpp
src/
  platform/
    dreamcast/
      sh4/
        sh4_math_backend.cpp
```

This is a proposal, not a prescribed restructuring. Keep portable public headers free of SH-4 assembly and SH4ZAM includes. The adapter should:

1. Be compiled only for an explicitly selected Dreamcast target.
2. Consume SH4ZAM through the KallistiOS kos-ports installation or a separately pinned external dependency.
3. Prefer the C API from a C++17 adapter, subject to an actual C++17 compile/link smoke test.
4. Preserve existing engine types and semantics; convert explicitly at the boundary.
5. Retain the existing portable implementation as fallback.
6. Avoid dynamic allocation in per-vector/per-matrix hot paths.
7. Document FPU precision mode, ABI, alignment, register clobbers, and error tolerances.
8. Keep XMTRX use scoped and coordinated; avoid assuming its register state survives unrelated SH-4 code.
9. Avoid enabling KallistiOS or SH-4 toolchain discovery in ordinary desktop builds.

The current CMake project sets `cxx_std_17` on the `ue` INTERFACE target. Do not globally raise that requirement. If SH4ZAM is integrated later, isolate its own CMake project and ensure its C++20 setting does not propagate to engine runtime targets.

## 6. Dreamcast and KallistiOS path

Upstream's README says SH4ZAM is an official kos-ports package and is installed as part of the normal KallistiOS ports setup. That is the preferred route to investigate before adding a second copy or a new submodule.

A future Dreamcast acceptance sequence should record:

1. KallistiOS version/commit and kos-ports package revision.
2. SH-4 compiler executable and exact version.
3. Exact flags, including `-m4-single` or `-m4-single-only` as appropriate.
4. C11 library compilation and C++17 adapter compilation.
5. KallistiOS link result and linker map.
6. Disassembly evidence that the intended SH-4 instructions are emitted.
7. Emulator name/version and runtime test output.
8. Physical Dreamcast model/revision and serial or other reproducible hardware output, if physical acceptance is claimed.

An emulator pass is not physical hardware verification. A successful link is not runtime verification. A host build is not an SH-4 build. This milestone did not modify or depend on `ljrseals-dev/dc-sdk`.

## 7. Test and benchmark plan

No math tests were added because this milestone adds no executable math implementation or adapter. The existing engine math behavior remains unchanged. Before an adapter is accepted, add deterministic parity tests for:

- Identity, translation, rotation and scaling.
- Matrix composition and inverse, once the engine has a defined 4x4 contract.
- Vector dot, cross, normalization and transform operations.
- Quaternion normalization, multiplication, rotation, NLerp and Slerp.
- Coordinate conversion and explicit matrix-layout conversion.
- Degenerate inputs, non-finite values and approximation tolerance boundaries.

Use the existing engine implementation as the reference and compare the SH4 path against it with documented per-operation tolerances. Do not use one global epsilon for exact and approximate instructions.

Benchmark on the same physical SH-4 target with the same compiler, flags, data, warm/cold-cache policy and iteration count. Include baseline engine math, SH4ZAM and portable fallback. Record raw cycles/timings, correctness checks and tool versions. The existing engine `ue_bench` does not establish SH-4 math performance. No comparative benchmark was run for this milestone.

## 8. SH4ZAM-01 verification record

| Check | Result |
|---|---|
| Repository architecture and relevant source inspected | PASS (GitHub source inspection) |
| Upstream commit and version recorded | PASS |
| Upstream MIT license inspected | PASS |
| C++17 compatibility assessment | PASS as an assessment; adapter compile not performed |
| Engine math convention comparison | PASS for inspected types; handedness remains unspecified |
| Resource documentation added | Implemented in this branch |
| Existing documentation index updated | Implemented in this branch |
| Engine CMake or runtime code changed | No; intentionally unchanged |
| Desktop configure/build | NOT RUN — local clone attempt failed because the container could not resolve github.com; no working tree was available |
| Existing CTest suite | NOT RUN — repository execution environment unavailable in this task |
| C++17 SH4ZAM C API smoke compile | NOT RUN — no working tree/compiler invocation was available after the clone failed |
| SH-4 compile / KallistiOS link | NOT RUN — target toolchain not invoked |
| Emulator / physical hardware | NOT RUN — no runtime session |
| Comparable performance benchmark | NOT RUN — no target measurements |

### Current conclusion

SH4ZAM is a credible, actively maintained external reference with a C API, SH-4-specific assembly, portable software backend, MIT license and upstream-documented KallistiOS integration. It is **not yet an adopted engine dependency**. The upstream CMake project selects C++20, so the complete C++ API must not be assumed compatible with Unrealistic Engine's C++17 contract. A C API adapter is a plausible next experiment, but remains unverified until compiled and linked with the intended C++17 engine and KallistiOS toolchain.

No claim is made that SH-4 acceleration works in Unrealistic Engine, that it is faster for this engine's workloads, or that physical Dreamcast hardware has been tested.

## 9. Related Unrealistic Engine references

- [Engine architecture and feature matrix](../ARCHITECTURE.md) — module boundaries, renderer status, C++17 baseline and platform research status.
- [Animation timeline documentation](../ANIMATION_TIMELINE.md) — existing native animation editing model; SH4ZAM must not replace it.
- [Procedural math types](../../include/pa/math.hpp) — Vec3, Quat, dot/cross, normalization, NLerp and Slerp.
- [Core math types](../../include/core/math.hpp) — Vec2, 2D affine Mat3, numeric helpers and deterministic RNG.
- [World and Transform](../../include/eng/core.hpp) — Actor transform composition and World/Actor/Component runtime.
- [Renderer and graphics architecture](../ARCHITECTURE.md#status-vocabulary) — software renderer is implemented; GPU backend is interface-only.
- [KallistiOS](https://github.com/KallistiOS/KallistiOS) and [KOS ports](https://github.com/KallistiOS/kos-ports) — external Dreamcast toolchain and SH4ZAM packaging route.

## 10. Upstream resources

- [SH4ZAM repository](https://github.com/gyrovorbis/sh4zam)
- [Pinned upstream revision](https://github.com/gyrovorbis/sh4zam/tree/d4b531899a69e0c43ff42e242d4dcd5735c795b8)
- [Upstream README](https://github.com/gyrovorbis/sh4zam/blob/d4b531899a69e0c43ff42e242d4dcd5735c795b8/README.md)
- [MIT license](https://github.com/gyrovorbis/sh4zam/blob/d4b531899a69e0c43ff42e242d4dcd5735c795b8/LICENSE)
- [C API aggregate header](https://github.com/gyrovorbis/sh4zam/blob/d4b531899a69e0c43ff42e242d4dcd5735c795b8/include/sh4zam/shz_sh4zam.h)
- [C++ API aggregate header](https://github.com/gyrovorbis/sh4zam/blob/d4b531899a69e0c43ff42e242d4dcd5735c795b8/include/sh4zam/shz_sh4zam.hpp)
- [Vector API](https://github.com/gyrovorbis/sh4zam/blob/d4b531899a69e0c43ff42e242d4dcd5735c795b8/include/sh4zam/shz_vector.h)
- [Matrix API](https://github.com/gyrovorbis/sh4zam/blob/d4b531899a69e0c43ff42e242d4dcd5735c795b8/include/sh4zam/shz_matrix.h)
- [Quaternion API](https://github.com/gyrovorbis/sh4zam/blob/d4b531899a69e0c43ff42e242d4dcd5735c795b8/include/sh4zam/shz_quat.h)
- [KallistiOS](https://github.com/KallistiOS/KallistiOS)
- [KOS ports](https://github.com/KallistiOS/kos-ports)
