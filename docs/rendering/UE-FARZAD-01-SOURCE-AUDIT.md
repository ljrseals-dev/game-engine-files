# UE-FARZAD-01 — Source audit and compatibility foundation

## Audited revisions

- Research: [farzyness/FarzadRender](https://github.com/farzyness/FarzadRender), commit `26be4b9e48d39eaefe9d2f50ab526188dd308fa4`.
- Research license: MIT; retain the upstream copyright and permission notice with any copied substantial portions. This milestone initially ports no upstream source code.
- Engine: [ljrseals-dev/game-engine-files](https://github.com/ljrseals-dev/game-engine-files), `main` baseline `bacade9434a7cd8f69746dff5a02de321033e238`.
- Engine implementation branch: `feat/ue-farzad-01-foundation`.
- FarzadRender source tree: `.gitignore`, `LICENSE`, `Makefile`, `README.md`, `generate_audio.py`, `main.mm`, `scene.metal`. The tracked source tree is small and contains no standalone unit-test suite or separate dependency manifest.

## FarzadRender verified from source

The README identifies the project as a native C++20 / Objective-C++ / Metal 4 spectral Monte Carlo path tracer. The Makefile confirms `clang++`, `-std=c++20`, ARC, macOS deployment target 26.0, and Metal/Foundation/CoreGraphics/ImageIO frameworks. The README also requires Apple Silicon, macOS 26+, Xcode command-line tools, Python 3 and FFmpeg with VideoToolbox support. The tracked `generate_audio.py` imports NumPy (`numpy`) in addition to Python standard-library modules, so NumPy is an actual audio-generation dependency despite the README's 'standard library only' wording.

Source inspection confirms:
- Metal ray-tracing language support via `metal_raytracing`, acceleration structures with instancing and instance motion, and triangle intersectors.
- Host-side Metal 4 command buffers, indirect acceleration-structure instance descriptors, shared buffers, and a three-slot frame/transfer arrangement.
- Spectral path integration, multiple-importance-sampling power heuristic, four hero wavelengths, and five-bounce configuration.
- Temporal reprojection using motion information, two history buffers and luminance moments; the README describes SVGF plus five A-Trous passes.
- Three 4K procedural material atlases, including pigment, microstructure and mask channels.
- FFmpeg process piping with VideoToolbox HEVC encoding and audio muxing.

Git tree blob identifiers (Git SHA-1 object IDs, not SHA-256 file digests): `.gitignore` `99537f43f5390619e052ab5d069aa00d2febe566`; `LICENSE` `2a4d3bff230ddd097ed68e57491905d33b1e2a5d`; `Makefile` `c7ee39504be540ed8d49784033e1c7bd19527538`; `README.md` `307e7417f9abfafaf5aaf8909c3e61e1db30e5b2`; `generate_audio.py` `654d53f20232dd46229b8d4d098ab3c7a4211c4b`; `main.mm` `8b89040d36056ee03d74bcfdcbfb6ef8a8ac16a3`; `scene.metal` `2bca639050bc658b47ab9f73ce76bf3b2d4e0fec`. SHA-256 digests have not been generated in this connector-only source audit.

The README's 4K30 / 131.77M effective-triangle / M5 Ultra figures are publisher-reported results. They have not been independently reproduced in this milestone. The Makefile has a build target but no test target; no compatible Apple Silicon/macOS 26/Metal 4 environment is available through this repository operation, so upstream build and render are NOT RUN.

## Engine compatibility findings on audited main

The engine is a header-only C++17 INTERFACE library. Existing renderer and device code provides a working software path and an `IGpuRenderDevice` interface only; `CreateRenderDevice(Backend::Gpu)` returns null. Existing material support is a basic unlit software material. The current renderer is a 2D command/raster path, not a 3D mesh renderer.

The repository already has a C++17 core `pa::Vec3`, CMake/CTest, warning and sanitizer switches, HDR post-processing, image IO, resource management, and a separately gated SH-4 math backend. There is no existing 3D ray-tracing or BVH subsystem in the audited main tree.

## Open work and branch safety

- PR #22, UE-PERF-01, is an open draft based on the same main SHA. It owns the benchmark runner, performance workflow and foundation performance report. This branch does not modify those files or claim its pending CI results.
- Other open PRs include MAZAT-01 (#21), UE-02–UE-05 R3 (#18), UE roadmap (#12), animation runtime (#9/#10), and universal installation (#7). None is modified by this branch.
- No `AGENTS.md` exists at the audited main root. Repository architecture and validation documents were read before implementation.
- Main remains untouched.

## Initial implementation scope

This branch adds a portable CPU binary BVH with binned surface-area heuristic splitting, median fallback, closest-hit and any-hit triangle queries, safe slab intersection, and topology-preserving refit. This is a first executable 3D acceleration primitive; it is not a complete 3D renderer, GPU backend, TLAS/BLAS instance system, or hardware ray-tracing implementation.

## Status boundaries

- Portable CPU BVH: implementation and tests added in this branch; CI evidence pending.
- GPU ray tracing, Metal, DXR and Vulkan: NOT IMPLEMENTED in this branch.
- GPU instancing, temporal reprojection, denoising, offline path tracing and video export: research findings only / NOT IMPLEMENTED.
- Dreamcast: CPU algorithms remain standard C++17; SH-4/KallistiOS compile and hardware acceptance NOT RUN.
