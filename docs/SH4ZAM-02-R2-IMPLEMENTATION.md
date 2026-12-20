# SH4ZAM-02-R2 implementation status

**Base:** `main` at `b2bf6245b787e6fb36dd1aca6f61f422ae43bfdf`  
**Implementation branch:** `feat/sh4zam-cxx17-adapter`  
**Pinned upstream:** `gyrovorbis/sh4zam@d4b531899a69e0c43ff42e242d4dcd5735c795b8`  
**Upstream version/license:** 0.11.0 / MIT

## Implemented in this increment

- Added a C++17 adapter boundary under `include/platform/dreamcast/sh4` and `src/platform/dreamcast/sh4`.
- Added explicit component-wise conversions between engine vectors/quaternions and SH4ZAM C structs. No reinterpret-casts or struct aliasing are used.
- Added wrappers for Vec2/Vec3 addition and subtraction, Vec3 dot/cross/normalization, quaternion multiplication/normalization, NLerp and SLerp.
- Added a direct C API C++17 compile/link smoke-test target and engine-vs-adapter parity test target.
- Added opt-in CMake integration. It performs no downloads, requires a local SH4ZAM checkout, verifies its exact Git revision, and keeps the existing engine interface target at C++17.
- The optional integration is OFF by default. The upstream SH4ZAM target selects its software backend on ordinary desktop builds; SH-4 assembly is only selected by an appropriate Dreamcast toolchain configuration.
- SH4ZAM FSRRA-based normalization/interpolation is not selected by default. The engine's existing normalization and interpolation routines remain the default until the approximation is explicitly enabled with `UE_SH4_ALLOW_APPROXIMATE_MATH=ON`.

## Upstream compatibility correction

The pinned upstream README states C++17 is the minimum supported C++ language level. Its CMake file sets `CMAKE_CXX_STANDARD 20`, but does not set `CMAKE_CXX_STANDARD_REQUIRED ON`; that setting alone is not evidence that C++17 is unsupported. The new compatibility target explicitly requests strict C++17 and uses the C API, not the C++ wrapper API.

The SH4ZAM vector and quaternion routines are predominantly header-inline. The library target still supplies the pinned upstream portable C implementation and its non-inline implementation objects.

## Verification

| Check | Status |
|---|---|
| GitHub repository and default branch recovered | VERIFIED |
| New feature branch created from recorded main SHA | VERIFIED |
| Adapter and test sources committed to feature branch | IMPLEMENTED |
| Pinned SH4ZAM public C API declarations inspected | VERIFIED |
| Upstream README language-level statement inspected | VERIFIED |
| Upstream CMake source list/backend selection inspected | VERIFIED |
| Upstream MIT license inspected at pinned revision | VERIFIED |
| Local checkout | BLOCKED — clone failed because this environment could not resolve github.com |
| C++17 compatibility compile/link | NOT RUN |
| Desktop configure/build/CTest | NOT RUN |
| Parity JSON output | NOT RUN |
| SH-4 compiler, KallistiOS, native link and disassembly | NOT RUN |
| Flycast and physical hardware | NOT RUN |
| Benchmark harness and measurements | NOT IMPLEMENTED / NOT RUN |
| Desktop renderer/browser regression | NOT RUN |
| Exact-head CI | NOT RUN — no push workflow run or combined status was returned for the inspected head |

## Known limitations

- The implementation is a first adapter increment, not full SH4ZAM-02-R2 acceptance.
- No engine Matrix4 type exists in the inspected baseline; no speculative matrix adapter was introduced.
- Matrix API compatibility coverage, expanded adversarial parity cases, benchmark harness, KallistiOS package discovery, Flycast execution, and physical hardware verification remain outstanding.
- The source-level adapter and tests are **WRITTEN, NOT RUN**. Do not infer successful compilation from GitHub file commits.
- Keep this pull request in draft until exact-head desktop CI and native Dreamcast verification have been completed.

## Reproduction

Provide a local checkout of the exact upstream revision and configure with:

```sh
cmake -S . -B build-sh4 \
  -DUE_ENABLE_SH4_BACKEND=ON \
  -DUE_SH4ZAM_SOURCE_DIR=/path/to/sh4zam
cmake --build build-sh4 --parallel
ctest --test-dir build-sh4 --output-on-failure
```

No dependency is downloaded automatically. For SH-4 verification, use the supported KallistiOS/Dreamcast toolchain and record its exact compiler, flags, linker output and target runtime separately from host results.
