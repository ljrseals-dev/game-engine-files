# Engine Resource Implementation Map

| Subsystem | Existing evidence on main | Relevant references | UE-RESOURCE-01 disposition |
|---|---|---|---|
| Architecture / lifecycle | `include/runtime/*`, `include/eng/*`, `include/scene/*`; architecture and validation docs | O3DE, Godot | Review ownership and boundaries; avoid duplicate abstractions |
| Software renderer | `include/graphics/*`; software device, framebuffer, render queue | LearnOpenGL concepts, Khronos | CPU path remains authoritative; GPU API references are not implementation |
| Color management | `include/pipeline/*`, `include/ue/*` | ACES | Existing ACES-fit pipeline; do not relabel it as full ACES reference implementation |
| Physics | `include/physics/*`; 2D circles/AABBs, spatial hash, sequential impulses | Jolt, Real-Time Collision Detection | Preserve lightweight solver; investigate CCD/rotation only with tests and benchmarks |
| Mathematics | `include/core/math.hpp`, `include/pa/math.hpp` | Eigen, C++17 reference | Keep native math; optional Eigen requires measured need |
| Animation | `include/animation/*`, `include/pa/*` | Ozz Animation | Evaluate sampling/rig concepts; no runtime dependency approved |
| Asset interchange | `include/resources/resource_manager.hpp`, `include/scene/*` | glTF, Blender | glTF importer is not established by current inventory; scope separately |
| Browser editor | `web/animation/*`, `web/editor/*`, `web/package.json` | Anime.js, MDN, Web Animations API | Anime.js 3.2.2 stays browser-only |
| Testing/build | `tests/*`, `CMakeLists.txt`, existing workflow | GoogleTest, CTest, ASan, Clang-Tidy | Preserve existing harness; add catalog validation |
| Native debug UI | No native window/backend established | Dear ImGui | Research only; do not couple browser editor to it |
| Dreamcast | SH4ZAM reference branch exists; no target build evidence from this inspection | SH4ZAM, C++17, CMake | SH-4 status remains unverified pending KOS/toolchain CI |

## Implementation acceptance template

For each future subsystem change, record: current implementation and source paths; failing test or measured deficiency; proposed algorithm; API and memory impact; dependency/license decision; desktop/browser/SH-4 compatibility; unit and integration tests; exact build commands; before/after benchmark conditions; and evidence artifacts. If any item cannot be checked, mark it `NOT RUN` or `INSUFFICIENT_EVIDENCE`.
