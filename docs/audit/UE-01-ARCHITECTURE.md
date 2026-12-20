# UE-01 Architecture Map and Integration Boundaries

## Native runtime

The native engine remains C++17 and header-only on its primary CPU path. CMake exposes the public headers through the `ue` INTERFACE target.

Recommended dependency direction:

```text
Application / Headless Host
          |
Runtime + Scheduler
          |
World / Actors / Components
     |          |          |
 Graphics    Physics    Animation
     |          |          |
 Software    Collision   Clips / Skeletal
 Renderer    / Solver    / Procedural
     |
HDR + Exposure + Bloom + ACES + Grading
          |
Resources + Scene Serialization
```

This is a conceptual map, not a mandate to reorganize current headers. Existing include paths and public APIs should remain stable.

## Browser workbench

The browser workbench is a separate application package under `web/`:

- UI: `web/editor/index.html` and `web/styles/`.
- Animation contract and sampler: `web/animation/animation-bridge.js`.
- Anime.js adapter: `web/animation/anime-runtime.js`.
- Timeline and graph UI: `web/animation/timeline.js`.
- Browser contract tests: `web/tests/`.
- Package metadata: `web/package.json`.

Anime.js 3.2.2 is a browser dependency only. Do not introduce browser dependencies into the native runtime.

## Interchange boundary

The existing browser animation bridge declares schema version 1. Treat this as a versioned interchange contract. Changes require:

1. Explicit schema compatibility rules.
2. Strict finite/range validation.
3. Deterministic sampling tests.
4. Native-side parser/serializer tests if a native bridge is added.
5. Golden fixtures for supported and rejected documents.

Do not treat a JSON bridge as proof that the browser editor and native engine already have full bidirectional synchronization.

## Third-party research boundary

O3DE, Godot, Unreal Engine documentation, LearnOpenGL, Khronos, ACES, Jolt, Eigen, Ozz and Blender are references. Each proposed dependency requires license, version, platform, compiler, transitive dependency, offline and target-hardware review before adoption.

## Dreamcast boundary

SH-4/KallistiOS is a separate compatibility target. Desktop C++17 success does not establish Dreamcast compatibility. Keep target-specific code, compile flags, memory budgets and acceptance evidence isolated.
