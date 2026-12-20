# UE-R3-ENVIRONMENT-01 — Environment Recovery Report

**Repository:** `ljrseals-dev/game-engine-files`  
**Branch:** `feat/unrealistic-engine-ue02-ue05-r3`  
**Validated source commit:** `c4ee548a3903c28ee85fe507e8fe3e220db4b459`  
**GitHub Actions run:** [50585388432](https://github.com/ljrseals-dev/game-engine-files/actions/runs/50585388432) — **success**

## Executive result

The repository's actual GitHub Actions build environment is ready to continue R3 implementation: native C++17 configuration and compilation passed, all 49 CTest tests passed, all 49 AddressSanitizer tests passed, all 49 UndefinedBehaviorSanitizer tests passed, all 3 browser contract tests passed, and the Vite production build passed. Machine-discovery, native and browser artifacts were retained by GitHub Actions.

This does **not** validate the user's physical workstation. The available assistant-side shell is a restricted Debian container with no DNS/network access; GitHub Actions supplied the working repository checkout and build environment.

## Machine identity

| Environment | Actual evidence | Disposition |
|---|---|---|
| Assistant execution shell | Debian 13.3, Linux 6.18.64, x86_64, Intel Xeon Platinum 8573C, 3 CPUs, about 5.8 GiB RAM, 30 GiB free overlay disk; restricted cloud container | PASS |
| Repository build runner | GitHub Actions hosted VM, Ubuntu 26.04.1, Linux 7.0.0-1024-azure, x86_64, AMD EPYC 7763, 4 CPUs, about 15.6 GiB RAM, 86 GiB free disk | PASS |
| User physical workstation | No direct access or evidence | INSUFFICIENT_EVIDENCE |

## Toolchain and dependencies

| Tool | Assistant container | GitHub Actions runner | Result |
|---|---:|---:|---|
| Git | 2.47.3 | 2.56.1 | PASS |
| CMake | 3.31.6 | 4.5.1 | PASS |
| Ninja | 1.12.1 | 1.13.2 | PASS |
| GNU Make | 4.4.1 | 4.4.1 | PASS |
| GCC/G++ | 14.2.0 | 15.2.0 | PASS |
| Clang/Clang++ | 17.0.0 | 21.1.8 | PASS |
| Node.js | 22.16.0 | 22.24.0 | PASS |
| npm | 10.9.2 | 10.9.9 | PASS |
| Python | 3.13.5 | 3.14.4 | PASS |

Repository CMake requires C++17 and has a minimum CMake version of 3.14. The default native target is a header-only C++17 interface library. The default build does not enable optional audio (`UE_AUDIO=OFF`). No vcpkg, Conan, CMake presets or Git submodules were found in the inspected R3 branch.

The browser manifest pins Anime.js 3.2.2 and Vite 6.0.7. `web/package-lock.json` is absent. CI used `npm install --no-package-lock --no-audit --no-fund`, installed 11 packages, and deliberately did not generate or rewrite a lockfile. This keeps the existing manifest intact but leaves transitive dependency resolution less reproducible than `npm ci`.

## Machine validation results

| Validation | Result | Evidence |
|---|---|---|
| Local GCC C++17 smoke | PASS | `-std=c++17 -Wall -Wextra -Werror`, exit 0 |
| Local Clang C++17 smoke | PASS | `-std=c++17 -Wall -Wextra -Werror`, exit 0 |
| Local CMake/Ninja/CTest smoke | PASS | Configure, build and 1/1 CTest passed |
| Local ASan smoke | PASS | Compile and execute, exit 0 |
| Local UBSan smoke | PASS | Compile and execute, exit 0 |
| Local PNG framebuffer | PASS | 64×64 PNG written, reloaded and 3 pixel values checked |
| Local benchmark readiness | PASS | Monotonic nanosecond clock, 5 warmups, 25 samples, median and P95 calculated |
| Local Node runtime | PASS | Node 22.16.0 runtime clock smoke |
| Local Chromium headless | BLOCKED | Chromium 144 installed, but headless command timed out after 12 seconds (exit 124); DBus errors observed |
| Repository CMake configure | PASS | GitHub Actions, CMake 4.5.1 |
| Repository native build | PASS | All configured targets compiled with `UE_WERROR=ON` |
| Repository CTest | PASS | 49/49 tests, 38.83 seconds |
| Repository ASan | PASS | 49/49 tests, 91.29 seconds; leak detection enabled |
| Repository UBSan | PASS | 49/49 tests, 66.44 seconds |
| Browser contract tests | PASS | 3/3 Node tests |
| Browser production build | PASS | Vite 6.0.7, production build completed |
| Static analysis | NOT_RUN | clang-tidy/cppcheck/clang-format not installed or invoked |
| Coverage | NOT_RUN | No coverage report generated |
| Engine benchmark | NOT_RUN | Environment timer smoke only; `ue_bench` not executed |

## Network and access

The assistant-side container could not resolve `github.com`; HTTPS and shell-based Git clone/fetch were therefore blocked. The GitHub connector successfully read the repository and wrote the workflow to the R3 branch. The hosted Actions runner resolved GitHub DNS, returned HTTP/2 200, and checked out the exact commit successfully. npm registry access also worked from that runner. No local system packages were installed.

## GitHub Actions evidence

Workflow: `.github/workflows/ue-r3-environment.yml`  
Run: [50585388432](https://github.com/ljrseals-dev/game-engine-files/actions/runs/50585388432)  
Head: `c4ee548a3903c28ee85fe507e8fe3e220db4b459`  
Conclusion: **success**

| Artifact | Artifact ID | SHA-256 |
|---|---:|---|
| `ue-r3-machine-discovery` | 17349327687 | `07911240eec17bac58e74fc9f6fc38390ebdf651134eab760bd3a8199f030f05` |
| `ue-r3-browser-validation` | 17349203165 | `83329020de4581acfff1a2cf68e280eb03a42df0ae3b3bde16e004eb9db50da1` |
| `ue-r3-native-validation` | 17349448447 | `d12896ec3edf891e3001ddd88e48d25f92a13fe12db0c0625e0033a83fba763d` |

## Remaining limitations

1. The physical workstation has not been inspected.
2. The browser package lockfile is absent; transitive dependency pinning remains incomplete.
3. Static analysis and coverage have not been executed.
4. Local Chromium headless execution is blocked by the container runtime, although the repository's Node browser tests and production build passed.
5. The actual engine benchmark was not run; the Python timing check is only an environment smoke test.

## R3 handoff

**GitHub Actions build environment: `READY_FOR_R3_IMPLEMENTATION`.** The repository-defined native and browser build/test commands have executed successfully on the recorded hosted runner, including the complete normal, ASan and UBSan suites. Physical workstation readiness remains `INSUFFICIENT_EVIDENCE`. Static analysis, coverage, package-lock reproducibility and actual engine benchmark work remain follow-up tasks.

PR #16 remains open, draft and untouched. `main` was not modified. No engine implementation files were changed by this environment milestone.
