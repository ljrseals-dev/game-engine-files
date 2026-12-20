# Resource Catalog

The machine-readable source of truth is [resources.json](resources.json). The catalog deliberately distinguishes a useful reference from an approved dependency.

| Category | Resources | Initial disposition |
|---|---|---|
| Engine architecture | O3DE, Godot, Unreal Engine docs | Reference only |
| Rendering / graphics standards | LearnOpenGL, Khronos, Registry | Reference only |
| Color management | ACES | Research required |
| Physics | Jolt, Real-Time Collision Detection | Optional dependency / reference |
| Mathematics | Eigen, C++17 reference | Optional dependency / reference |
| Animation | Ozz Animation | Optional dependency |
| Asset interchange | glTF 2.0, Blender | Research / reference |
| Browser editor | Anime.js 3.2.2, MDN, Web Animations API | Anime.js browser integration exists; others reference/research |
| C++ engineering | CMake, GoogleTest, ASan, Clang-Tidy, Dear ImGui | Reference / optional |
| Dreamcast | SH4ZAM | Research required |

No new native runtime dependency is approved by this milestone's catalog alone. Anime.js 3.2.2 is already pinned in `web/package.json`; that is a browser-only integration, not a C++ dependency.
