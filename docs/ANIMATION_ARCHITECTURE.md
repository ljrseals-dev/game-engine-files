# Animation architecture

## Authority and boundaries
The C++17 engine remains authoritative for native playback, physics, skeletal evaluation and procedural animation. The browser editor is an authoring and preview surface. Anime.js 3.2.2 is isolated to `web/`; no native CMake target links or downloads it.

## Shared interchange model
Schema version 1 is represented by `ue::anim::bridge::Clip` in `include/animation/bridge.hpp` and validated by `web/animation/animation-bridge.js`. A clip has an id, name, duration (seconds), frame rate, loop flag and tracks. Each track identifies a target, property, value type and strictly increasing keyframes. Scalar values are one number; vec3 values are xyz; quaternions and colors are four numbers. Keyframe interpolation is step, linear or smooth. Unknown schema versions and invalid/non-finite values are rejected.

The C++ bridge is a typed interchange/validation layer, not a JSON parser. Host applications should parse JSON with their chosen trusted parser, populate the typed model, call `Validate`, and only then hand data to engine systems. This avoids adding a JSON dependency to the standard-library-only engine.

## Browser runtime
`web/animation/anime-runtime.js` adapts validated clips to Anime.js. `web/editor/index.html` hosts the local motion workbench with preview, track lanes, keyframe markers, transport, JSON validation and JSON export. Browser preview targets are resolved by stable target id.

## Existing engine systems
The existing `ue::anim` clips, state machine, skeletal model, IK and procedural layers are preserved. The bridge does not replace the native animation player or imply that Anime.js drives native physics. Scene serialization remains unchanged; animation clip files are independent assets until an explicit scene-format extension is designed and versioned.

## Determinism
Native sampling uses explicit seconds and fixed interpolation rules. Browser previews use Anime.js's browser clock and are visual authoring aids, not authoritative deterministic simulation. For deterministic exports, sample the shared definition at fixed frame times and render through the native engine.
