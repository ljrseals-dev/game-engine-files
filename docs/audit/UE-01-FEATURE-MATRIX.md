# UE-01 Feature and Evidence Matrix

Status meanings: **PRESENT** means the relevant source/module exists; **DOCUMENTED** means repository documentation describes it; **GAP** means a capability is explicitly absent or not established; **UNVERIFIED** means no current machine evidence was collected for this audit branch.

| Area | Main-branch evidence | Audit finding | Next action |
|---|---|---|---|
| C++17 core | CMake INTERFACE target `ue`, `include/core` | PRESENT | Preserve public API; test compiler matrix |
| World/actors/components | `include/eng`, `include/runtime`, world tests | PRESENT | Review lifecycle and hierarchy edge cases |
| Native host/window | `IPlatformHost` abstraction and headless host | GAP: real host not implemented | Keep platform host optional |
| CPU renderer | framebuffer, software render device, renderer and tests | PRESENT | Improve correctness/performance only with measurements |
| GPU renderer | GPU device interface only | GAP | Optional future backend; software remains default |
| HDR/ACES/bloom/grading | `include/ue`, `include/pipeline`, pipeline tests | PRESENT | Preserve numerical/reference tests |
| HLSL execution | shader source; parity test documented | UNVERIFIED on GPU | Compile only when dxc/backend available |
| Physics | collision, rigid body, constraints, spatial hash | PRESENT, translation-only | Add angular dynamics/CCD only as separately tested increments |
| Keyframe animation | animation clips/player/tracks/timeline | PRESENT | Extend based on API gaps |
| Skeletal animation/IK | skeletal model and procedural systems | PRESENT foundation | Review runtime integration; PR #9/#10 are separate drafts |
| Animation graph runtime | graph source on main plus draft PR work | PARTIAL | Inspect main implementation and selectively integrate validated PR changes |
| Browser editor | HTML/CSS/JS workbench | PRESENT | Browser E2E and accessibility tests |
| Anime.js | `web/package.json` pins 3.2.2 | PRESENT | Keep version pinned; do not upgrade to v4 implicitly |
| Browser/native interchange | animation bridge schema v1 | PRESENT foundation | Add native/browser round-trip and version compatibility tests |
| Resource manager | `include/resources` and tests | PRESENT | Asset importer/exporter capability audit |
| glTF | no confirmed glTF importer/exporter in audited tree | GAP / NOT ESTABLISHED | Design scoped glTF 2.0 support with fixtures |
| Serialization | scene format and resource formats | PRESENT, format-limited | Extend schema versioning and malformed-input tests |
| Developer tooling | CMake, CTest, inspect and benchmark tools | PRESENT | CI evidence, reproducibility, static analysis |
| Install/package | open PR #7, not main | NOT IN MAIN BASELINE | Selective review; do not assume branch code is integrated |
| Dreamcast/SH-4 | no verified target in inspected build | GAP / UNVERIFIED | Separate compatibility profile and actual toolchain acceptance |

## Evidence boundary

The matrix records source/documentation presence, not a claim that every feature was freshly compiled or exercised. The only fresh audit action was repository inspection. Current-head build and test statuses are recorded separately in `docs/validation/UE-01.json`.
