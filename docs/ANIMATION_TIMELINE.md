# Professional animation timeline

## Native editing model

`include/animation/timeline.hpp` adds `ue::anim::timeline::Document`, an editor-side model over the existing version-1 `ue::anim::bridge::Clip`. It does not replace `ue::anim::AnimationPlayer` and does not alter scene serialization.

The document supports:
- Frame-rate snapping.
- Multi-key selection.
- Insert, delete, and move operations.
- Copy and paste of selected keyframes.
- Per-track lock, visibility, and group metadata.
- Per-key interpolation changes.
- Bounded undo history (128 clip snapshots) and redo.
- Validation through the existing shared bridge contract.

Operations reject invalid indices, non-finite times/values, locked tracks, out-of-range edits, and key collisions. Track metadata is editor state and is not written into the interchange clip.

## Browser workbench

The browser workbench now supports selecting and dragging keyframes, adding a key at the playhead by sampling the selected track, deleting, copying and pasting a key, undo/redo, frame snapping, and JSON export. Editing updates the shared clip object and JSON view. Anime.js remains an isolated browser preview dependency; native builds do not include it.

## Current limitations

This milestone does not yet implement multi-selection in the browser UI, graph tangent handles in the browser, animation layer compositing, a docking framework, skeletal viewport rendering, or native JSON parsing. The scalar graph panel edits component 0 on the same clip object used by timeline preview and JSON export; cubic-Bezier tangents remain native-only. The native document API supports multi-key selection; browser multi-selection and curve editing remain follow-up work.

## Verification

The native test target is `ue_test_animation_timeline`. Run:

```sh
cmake -S . -B build -DUE_WERROR=ON
cmake --build build --target ue_test_animation_timeline --parallel 2
ctest --test-dir build -R ue_test_animation_timeline --output-on-failure
```

Do not mark this target tested until these commands complete successfully in CI or a local build.
