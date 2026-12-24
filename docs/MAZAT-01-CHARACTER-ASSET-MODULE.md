# MAZAT-01 character asset module

This C++17 header defines a renderer-independent character asset contract: identity and coordinate metadata, the existing engine skeleton, indexed triangle meshes, four-influence skinning, PBR material records, morph deltas, and bounds metadata.

Validation rejects non-finite geometry, invalid indices, missing material or skeleton references, invalid skin weights, malformed morph arrays, and configured resource-limit violations. Unsupported shader features are represented explicitly; the existing unlit software material is not claimed to implement VRM MToon.

The header is independent of JSON, VRM, browser libraries, and renderer implementations. An importer must validate CIF before populating this structure. Existing animation, rendering, physics, and resource systems are not replaced.

The standalone test source is not registered in CMake because open PRs #9, #10, and #18 all modify CMakeLists.txt and overlapping skeletal runtime files. It is **NOT RUN** and must be registered after those PRs are reconciled.
