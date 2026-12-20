# Resource Compatibility Matrix

Legend: **Reference** means useful for study, not integrated. **Optional** means a candidate only. **Unverified** means no target build/evidence is recorded.

| Resource / area | Desktop native C++17 | Browser editor | Dreamcast SH-4 | Host-side tools |
|---|---|---|---|---|
| O3DE / Godot architecture | Reference | Indirect concepts | Unverified; too large to assume | Source study |
| LearnOpenGL / Khronos | Concepts only; GPU APIs not required | WebGL concepts only | No direct assumption | Specification study |
| ACES | Existing CPU color pipeline is independent | N/A | Math portability unverified | Color-reference evaluation |
| Jolt | Optional, not linked | N/A | Unverified; do not assume | Candidate evaluation |
| Eigen | Optional, not linked | N/A | Unverified; SIMD/toolchain concerns | Candidate evaluation |
| Ozz Animation | Optional, not linked | N/A | Unverified | Asset/runtime research |
| glTF | Format evaluation; importer support not claimed | Possible editor interchange | Requires conversion/memory review | Validation/conversion tooling |
| Blender | Not a runtime dependency | Asset authoring workflow | Export/conversion only | Authoring tool |
| Anime.js 3.2.2 | Must remain excluded | Pinned browser dependency | Not applicable | Node tests/build |
| MDN / Web Animations API | Not applicable | Browser-dependent | Not applicable | Browser test automation |
| CMake / GoogleTest / Clang tools | Host build/test only | N/A | Cross-toolchain only if available | Primary use |
| Dear ImGui | Requires native window/render backend | Not applicable | Not approved | Optional debug UI research |
| SH4ZAM | SH-4-specific research | Not applicable | Reference only pending target build | Source/toolchain study |

## Dreamcast acceptance rule

No feature is marked SH-4 compatible without the actual KallistiOS/SH-4 compiler, target configuration, command, and successful output. Desktop compilation, source inspection, or an emulator-independent host test is not target evidence.
