# Resource License Inventory

This is an engineering triage inventory, not legal advice. The exact license must be checked at the exact upstream commit/release before copying code, vendoring a dependency, redistributing binaries, or shipping content.

| Resource | Recorded license / status | Action |
|---|---|---|
| O3DE | Apache-2.0 | Verify pinned revision and bundled third-party notices |
| Godot | MIT | Verify pinned revision |
| Unreal Engine | Proprietary EULA | Documentation/reference only; no source reuse absent applicable rights |
| LearnOpenGL | Content license requires review | Review website/content and code-example terms separately |
| Khronos / Registry | Varies by specification | Review each specification and associated implementation license |
| ACES | Unverified | Identify exact transform/reference implementation and license |
| Jolt Physics | MIT | Verify pinned revision and notices |
| Real-Time Collision Detection | Commercial book content | Algorithmic reference; do not copy book text/code |
| Eigen | MPL-2.0 | Verify exact release and distribution obligations |
| Ozz Animation | MIT | Verify pinned revision |
| glTF specification/repository | Specification/repository terms require review | Review spec, schema and sample asset terms separately |
| Blender | GPL-3.0-or-later | Keep as authoring tool; do not link into engine runtime without deliberate GPL analysis |
| Anime.js | MIT | Existing npm dependency pinned at 3.2.2; retain package notices |
| MDN / Web Animations API | Documentation license requires review | Documentation reference; separately review code samples |
| cppreference | Documentation license requires review | Reference only |
| CMake | BSD-3-Clause | Verify upstream version if redistributing |
| GoogleTest | BSD-3-Clause | Optional dependency; verify pinned release |
| AddressSanitizer / Clang-Tidy | LLVM exception license | Toolchain tools, not runtime dependencies |
| Dear ImGui | MIT | Optional; verify pinned revision |
| SH4ZAM | Unverified | Review upstream LICENSE and individual files before reuse |

The machine-readable `resources.json` contains a per-record `license_evidence` field. Values such as `UNVERIFIED`, `*_REQUIRES_REVIEW`, and `VARIES_BY_*` are explicit blockers, not approvals.
