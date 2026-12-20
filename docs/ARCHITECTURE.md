# Architecture and feature matrix (v0.4.0)

Header-only C++17, standard library only. Everything is under `include/`; there is no `src/` code because there is
nothing that needs a translation unit. Namespaces: `pa::` (procedural primitives), `eng::` (World/Actor/Component,
canvas, scene loader), `ue::` (colour pipeline and all v0.4 modules: `ue::core`, `ue::runtime`, `ue::graphics`,
`ue::physics`, `ue::anim`, `ue::input`, `ue::pipeline`, `ue::scene`, `ue::resources`, `ue::editor`).

```
                       +----------------------------+
                       |  editor::Editor            |  software-rendered; scene text is the document
                       +-------------+--------------+
                                     | uses
   +-----------------+   +-----------v-----------+   +--------------------+
   | resources::     |   | scene:: (Serialize /  |   | input::InputSystem |
   | ResourceManager +-->| Load / SaveFile)      |   | (injectable events)|
   +--------+--------+   +-----------+-----------+   +---------+----------+
            |  validates              | strict, transactional  |
            |                  +------v------+                 |
            |                  | eng::World  |<----------------+--- HeadlessHost (runtime/application.hpp)
            |                  | Actors +    |                 |      IPlatformHost = interface only
            |                  | Components  |           +-----v--------+
            |                  +--+---+---+--+           | runtime::    |
            |       procedural    |   |   |  physics     | Engine       |  lifecycle, fixed step, scheduler,
   +--------v------+ animation    |   |   |              +--------------+  deterministic seed + StateHash
   | anim::        |<-------------+   |   +-->  physics::PhysicsWorld
   | clips, state  |                  |
   | machine, IK   |                  +-->  graphics::Renderer --> IRenderDevice
   +---------------+                          |                     |- SoftwareRenderDevice (implemented)
                                              v                     `- IGpuRenderDevice (interface only)
                              HDR framebuffer -> pipeline::Process (bloom, exposure, ACES, grade, gamma)
                                              -> Image8 -> PPM / PNG / GIF
```

## Status vocabulary
IMPLEMENTED = code exists. TESTED = automated tests exercise it and pass (see VALIDATION.md). UNVERIFIED = code exists but
could not be run here. BLOCKED = needs something unavailable. NOT IMPLEMENTED = does not exist.

## Optional Dreamcast / SH-4 research

The native engine remains a portable C++17 INTERFACE library and the existing software renderer remains the implemented renderer. No Dreamcast platform directory, SH-4 math backend, or SH4ZAM dependency is part of this baseline.

The SH4ZAM reference and source-backed compatibility assessment are in [references/sh4zam.md](references/sh4zam.md). That document records the pinned upstream revision, MIT license, C/C++ API and CMake language modes, SH-4 hardware constraints, and the current math-convention gaps. The C API is a candidate boundary for a future C++17 adapter, but C++17 compile/link compatibility is **NOT VERIFIED**. SH-4 compilation, KallistiOS linking, emulator execution, physical hardware, and comparative performance are also **NOT RUN**.

Any future Dreamcast implementation must be opt-in and isolated from ordinary desktop targets. Do not raise the engine's C++17 requirement or make KallistiOS tools mandatory for desktop builds.

| Area | Capability | Status |
|---|---|---|
| core | Result/Status errors, Vec2/AABB/Mat3, PCG32 RNG, FNV-1a hashing, clocks, FixedStepper, strict Config parser | IMPLEMENTED, TESTED |
| runtime | Engine lifecycle (Uninitialized..Error), fixed timestep + catch-up cap, scheduler, exception containment, seeded determinism | IMPLEMENTED, TESTED |
| runtime | HeadlessHost; interactive loop via `IPlatformHost` (tested with a mock host) | IMPLEMENTED, TESTED |
| runtime | Native window / real interactive host | NOT IMPLEMENTED |
| world | Stable never-reused ActorIds, deferred spawn/destroy, parent/child + cascade destroy, re-entrancy and exception safety | IMPLEMENTED, TESTED |
| graphics | Software renderer: float HDR framebuffer + depth, primitives, clipping, viewports, camera, materials, render queue, PNG/PPM/GIF export | IMPLEMENTED, TESTED |
| graphics | GPU backend | NOT IMPLEMENTED (interface `IGpuRenderDevice` only; `CreateRenderDevice(Gpu)` returns null) |
| graphics | Image decoders: PPM P6, PNG (stored-deflate subset only), GIF (verification decoder) | IMPLEMENTED, TESTED; compressed PNG, JPEG, BMP etc. are rejected, not decoded |
| pipeline | Bloom, exposure, ACES, grading, 3D LUT (+ .cube parser), sRGB, auto-exposure | IMPLEMENTED, TESTED |
| pipeline | HLSL shader | IMPLEMENTED, parity checked textually only; GPU execution UNVERIFIED |
| physics | Circle/AABB bodies (translation only), gravity, impulses, friction, restitution, layers, spatial hash, sequential impulses with warm start, distance/pin constraints, fixed step, deterministic hash | IMPLEMENTED, TESTED |
| physics | Rotation / angular dynamics, continuous collision detection, polygons | NOT IMPLEMENTED |
| animation | Keyframe tracks (step/linear/smooth/cubic/quat), clips with events, player time control, state machine + crossfade, pose blend/mask, FK, two-bone IK, procedural layers, character controller interface | IMPLEMENTED, TESTED |
| resources | Generational handles, cache, duplicate-load prevention, refcounts, explicit unload, failure log, file + memory sources, text/scene/material/mesh/image/animation kinds | IMPLEMENTED, TESTED |
| scene | Strict parser (unknown/duplicate keys, duplicate actors/statements, ranges, line numbers), transactional load, parenting, serialization with exact round trip | IMPLEMENTED, TESTED |
| scene | Physics / animation components in scene files | NOT IMPLEMENTED (physics playground builds bodies in code) |
| input | Keyboard/mouse state with transitions, action maps, scripted injection | IMPLEMENTED, TESTED |
| editor | Hierarchy, selection (list and mouse pick), inspector, validated property edit, undo/redo, play/pause/stop, load/save, rendered frame | IMPLEMENTED, TESTED (headless; no window) |
| build | CMake, GCC and Clang, sanitizer option, -Werror option | IMPLEMENTED, TESTED (GCC 13, Clang) |
| build | MSVC | UNVERIFIED (flags provided, no MSVC available) |

## Modules intentionally not created
The target tree suggested `runtime/{world,actor,component}.hpp`, `animation/{ik,spring,verlet}.hpp` and
`pipeline/{bloom,tonemap,color_grading}.hpp`. Those capabilities already exist in the preserved headers
`eng/core.hpp`, `pa/{ik,spring,chain}.hpp` and `ue/{bloom,tonemap,color_grading}.hpp`; duplicating them would only add
code to keep in sync, so no forwarding stubs were made.

## Scene format (summary)
```
world fixed_dt=0.0166667 max_substeps=8          # at most once
render width=640 height=360 frames=90 steps=2 delay=3 title="X"   # at most once
view 0 x=0 y=0 w=320 h=360 cx=0 cy=2.8 ppu=34 grid=1
actor Name pos=x,y,z viewport=0 parent=OtherActor  # names unique; parent must be defined earlier
  component Ball|Tail|Flock|Walker|Lissajous|Hud|Character key=value ...
```
Repeating a key is an error (except `line=` on `Hud`). Loading is transactional: the text is parsed into a scratch World
first and only replayed onto the real one if that succeeds.

## Resource formats
Material (`color=r,g,b alpha= intensity= blend=opaque|alpha|additive depth_test= depth_write=`), mesh (`proc:circle|rect|regular|star ...`),
animation (`clip` / `float` / `vec3` / `event` lines), images (PPM/PNG), scenes (validated by a dry-run load).
