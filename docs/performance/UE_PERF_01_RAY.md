# UE-PERF-01-RAY — FarzadRender source audit and portable BVH increment

## Scope and evidence
- Upstream: farzyness/FarzadRender
- Upstream source commit: 26be4b9e48d39eaefe9d2f50ab526188dd308fa4
- Unrealistic Engine base: bacade9434a7cd8f69746dff5a02de321033e238
- Aetherion Studio base: e64223022ac7a2dcc134001ca41230c5cf6ea53f
- Reported file identifiers below are Git blob SHAs, not SHA-256 checksums. SHA-256 was not calculated in this source-only audit.
- No upstream source was copied into the engine.

## Upstream file inventory
| File | Git blob SHA | Size |
|---|---|---:|
| main.mm | 8b89040d36056ee03d74bcfdcbfb6ef8a8ac16a3 | 66,199 bytes / 1,451 lines |
| scene.metal | 2bca639050bc658b47ab9f73ce76bf3b2d4e0fec | 65,081 bytes / 1,265 lines |
| Makefile | c7ee39504be540ed8d49784033e1c7bd19527538 | 379 bytes |
| README.md | 307e7417f9abfafaf5aaf8909c3e61e1db30e5b2 | 2,812 bytes |
| LICENSE | 2a4d3bff230ddd097ed68e57491905d33b1e2a5d | 1,071 bytes |

The Makefile uses clang++, C++20, Objective-C ARC, macOS deployment target 26.0, and Metal/Foundation/CoreGraphics/ImageIO frameworks. README requirements are Apple Silicon, macOS 26+, Metal 4, Xcode Command Line Tools, ffmpeg with VideoToolbox HEVC support, and Python 3 standard library for audio generation. Upstream build reproduction is NOT RUN because this environment is not compatible Apple Silicon/macOS.

The MIT license names Farzad Mesbahi, copyright 2026. Redistribution of copied portions or substantial portions requires retaining the copyright and permission notice. This increment does not copy upstream source; retain the notice if future work copies any upstream portions.

## Architecture findings
- main.mm is a monolithic Objective-C++ host and procedural scene generator, not a portable renderer library or C++17 integration target.
- scene.metal contains Metal Shading Language kernels for procedural weather/texture baking, path tracing, caustics, temporal reprojection, A-Trous wavelet filtering, compositing and image development.
- Host code creates primitive acceleration structures for triangle geometry and an instance acceleration structure for instanced models. Metal 4 descriptors include motion-capable instance descriptors; shader traversal uses instance_motion.
- Acceleration structures use device-reported allocation sizes and private scratch buffers. Shared buffers hold CPU-written data; textures use shared/private storage modes.
- Three frame slots own image/instance/pose/info/parameter buffers, command objects and dispatch semaphores. Pending slots are waited before reuse; command commits are ordered to protect acceleration-structure writes and image handoff.
- Compute dispatch specifies explicit extents and threadgroup sizes. Shader source is compiled at runtime into a Metal library; missing kernels and pipeline creation errors are checked.
- GPU errors are surfaced through NSError descriptions and exceptions. FFmpeg is launched with posix_spawnp and a pipe; writes and finalization are checked.
- README performance/scene claims (12 BLAS, 882 TLAS instances, 514 MB PBR atlases, spectral path tracing, SVGF and five A-Trous passes) are upstream-published claims, not independently reproduced measurements.

## Target compatibility
Unrealistic Engine main is a header-only C++17 engine. It documents a software renderer and a declared-but-unimplemented GPU device interface. It does not establish a general-purpose 3D mesh rendering path. Existing physics spatial hashing is 2D and is not a 3D ray-tracing BVH.

Aetherion Studio main is a Python image-generation and image-layer workflow with image adapters and benchmark scripts. It does not expose a 3D scene renderer or Metal rendering boundary. No renderer integration was made there; a future bridge should exchange explicit mesh/material/transform artifacts.

## Portable BVH increment
include/graphics/acceleration_structure.hpp defines a C++17 backend-independent IBvh contract and CPU reference:
- Triangle build using deterministic median partitioning on the widest centroid axis.
- Closest-hit ray/triangle traversal and AABB overlap queries.
- Refit for unchanged topology and primitive count.
- Caller-owned stable primitive identifiers.
- Primitive/node/leaf/depth and allocated-capacity statistics.
- No platform API, external dependency, or renderer coupling.

This is not a complete BLAS/TLAS implementation. GPU BVH, hardware ray tracing, instancing, SAH tuning, dynamic topology rebuild policy and spatially indexed scene integration remain future work.

## Benchmark contract
tools/ue_bvh_bench.cpp reports build, ray traversal, refit, AABB query time, ray throughput, node/leaf counts and CPU allocation capacity. It uses a deterministic triangle grid and seeded rays. It does not report GPU timing. Run in a release build and record OS, CPU, compiler, flags, grid size and ray count.

Example: ./build/ue_bvh_bench 128 200000

## Status
| Deliverable | Classification |
|---|---|
| Upstream repository, license, source commit inspected | VERIFIED (source inspection) |
| Upstream build on Apple Silicon | NOT RUN |
| Upstream performance figures independently reproduced | NOT RUN |
| Portable C++17 BVH API and CPU reference | WRITTEN; build/test evidence pending |
| Unit tests and deterministic benchmark source | WRITTEN; execution pending |
| GPU/Metal/TLAS/temporal denoising/PBR baking | NOT RUN |
| Aetherion Studio renderer integration | BLOCKED by absent 3D renderer boundary; no changes made |
