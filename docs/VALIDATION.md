# Validation report (v0.4.0)

Everything below was actually run in this session (Linux, GCC 13.3, Clang 18.1.3, CMake 3.28). Nothing here is
estimated. Timings are single runs on a shared cloud container and are indicative only.

## Results

| Check | Result |
|---|---|
| GCC Release build, `-Wall -Wextra -Werror` (`UE_WERROR=ON`) | clean, no warnings |
| Clang 18 Release build, `-Werror` | clean, no warnings; ctest 45/45 pass |
| GCC Debug + AddressSanitizer + UBSan (`UE_SANITIZE=address,undefined`), whole ctest suite | 45/45 pass, no sanitizer reports |
| ctest (GCC Release) | 45/45 pass: 14 test executables, 8 legacy examples, 9 new demos, 9 output-file checks, 5 scene files |
| ThreadSanitizer | NOT RUN. The engine has no threads, so there is nothing for it to check. |
| MSVC | UNVERIFIED (/W4 flags are in CMake; no MSVC available) |
| HLSL shader | UNVERIFIED on a GPU/compiler (no dxc). Constants and stage order are compared textually by test_pipeline. |

### Check counts per test executable
test_main 1028 · test_edge 2330 · test_engine 40 · test_core 54 · test_runtime 72 · test_input 44 · test_world 46 ·
test_graphics 129 · test_pipeline 100 · test_physics 94 · test_animation 347 · test_scene 66 · test_resources 614 ·
test_editor 85. Total 5049 checks, all passing. The first three are the original suites, which still pass unchanged.

### Demos (each verifies its own output, then `ue_inspect` re-decodes the files)
1. bouncing ball: 90-frame GIF decoded back. 2. character: 120 frames plus animator transitions Idle→Run→Idle.
3. IK walk: 120 frames; standalone IK reaches 100 targets with max error 1e-4. 4. physics playground: 60 bodies, two runs give
identical state hashes, GIF and PNG verified. 5. multi-actor: two viewports, parenting. 6. HDR/grading: raw vs graded PNG, with
pixel checks for clipping, hue retention and bloom halo. 7. scene round trip: text and 300-step state hash identical,
bad scene rejected without side effects. 8. headless simulation: two same-seed runs agree at 12 checkpoints.
9. editor: scripted edit, play, stop (state restored byte for byte), save. Sample outputs are in `docs/demos/`.

Note on demo 8: `multi.scene` does not consume the engine seed, so a different seed gives the same hash; the demo prints that
honestly. Seeded determinism itself is covered by test_core and test_runtime.

### Performance (ue_bench)
Measured from the default CMake build (no optimisation flags, so slow). A separate `g++ -O2` build of the same tool gave: physics 0.30 ms/step (1001 bodies), world 0.0056 ms/step, scene canvas 2.08 ms/frame, renderer 0.64 ms/frame, HDR pipeline 12.3 ms/frame at 640x360.

```
physics: 1001 bodies, 120 steps: 236.7 ms (1.972 ms/step)
world: multi.scene, 3000 fixed steps: 181.8 ms (0.0606 ms/step)
canvas: 640x360 scene render x100: 827.9 ms (8.28 ms/frame)
software renderer: 500 circles x50 frames at 640x360: 205.3 ms (4.11 ms/frame)
HDR pipeline (bloom+ACES+grade) 640x360 x10: 772.2 ms (77.22 ms/frame)
```

## Defects found and fixed in the original code (Milestone A)
- Scene loader was not transactional; duplicate keys were silently accepted (first won); duplicate actor names and duplicate
  `world`/`render` statements were accepted.
- 3D LUT read out of bounds when the LUT data was smaller than the declared size.
- Spawning from `EndPlay` invalidated the reap loop; a NaN `dt` poisoned the World accumulator.
- `ValueNoise1D` converted huge floats to integers (undefined behaviour); bloom modified alpha; the pipeline did not validate
  the buffer size.
- `pipeline_demo` and `character_sim` printed "wrote" without checking the write and used a hard-coded relative path.
- README called the ACES matrices "AP0" and claimed the HLSL mirrors the CPU path; both corrected (see README).
- Found by the new demos: `TailComponent::Draw` dereferenced an empty chain when drawn before the first Step (segfault); fixed
  with a regression test in test_scene.
- Found by the new tests: an exception thrown inside `World::Step` left it stuck "stepping", blocking Shutdown; fixed with RAII.

## Known limitations (not defects hidden)
- Physics is translation-only (no rotation), no continuous collision detection; extreme stacks can jitter.
- PNG decoding handles only stored-deflate PNGs (what this engine writes); other PNGs are rejected with an error.
- Scene files cannot yet describe physics or animation components.
- The editor is headless and software-rendered; there is no native window and no GPU backend.
- The check_* ctest entries read files written by the demo_* entries and rely on running in the same ctest invocation.

## Reproduce
```
cmake -S . -B build -DUE_WERROR=ON && cmake --build build -j && ctest --test-dir build
cmake -S . -B build-asan -DUE_SANITIZE=address,undefined -DCMAKE_BUILD_TYPE=Debug && cmake --build build-asan -j && ctest --test-dir build-asan
```
