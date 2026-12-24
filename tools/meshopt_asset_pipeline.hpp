#pragma once

// Optional offline asset-cooking adapter. This header is built only when
// UE_ENABLE_MESHOPT_TOOLS is enabled; it is not part of the engine runtime API.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include <meshoptimizer.h>

namespace ue::tools::meshopt {

struct Vertex {
    float position[3]{};
    float normal[3]{0.0f, 0.0f, 1.0f};
    float uv[2]{};
};

struct IndexedMesh {
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
};

struct OptimizeOptions {
    bool optimize_overdraw = true;
    float overdraw_threshold = 1.05f;
};

struct OptimizeStats {
    std::size_t input_vertices = 0;
    std::size_t output_vertices = 0;
    std::size_t index_count = 0;
    std::size_t triangles = 0;
};

struct OptimizeResult {
    bool ok = false;
    std::string error;
    OptimizeStats stats;
};

inline bool Valid(const IndexedMesh& mesh, const OptimizeOptions& options) {
    if (mesh.vertices.empty() || mesh.indices.empty() || mesh.indices.size() % 3 != 0)
        return false;
    if (!std::isfinite(options.overdraw_threshold) || options.overdraw_threshold < 1.0f)
        return false;
    for (const Vertex& v : mesh.vertices) {
        for (float x : v.position) if (!std::isfinite(x)) return false;
        for (float x : v.normal) if (!std::isfinite(x)) return false;
        for (float x : v.uv) if (!std::isfinite(x)) return false;
    }
    for (unsigned int i : mesh.indices) if (i >= mesh.vertices.size()) return false;
    return true;
}

// Performs the stable core pipeline for an already-indexed triangle list:
// vertex-cache order -> optional overdraw order -> vertex-fetch remap.
// No simplification, quantization, welding, or topology-changing step occurs.
inline OptimizeResult Optimize(IndexedMesh& mesh, const OptimizeOptions& options = {}) {
    OptimizeResult result;
    if (!Valid(mesh, options)) {
        result.error = "mesh must contain finite vertices and a non-empty in-range triangle index list; threshold must be >= 1";
        return result;
    }

    result.stats.input_vertices = mesh.vertices.size();
    result.stats.index_count = mesh.indices.size();
    result.stats.triangles = mesh.indices.size() / 3;

    meshopt_optimizeVertexCache(
        mesh.indices.data(), mesh.indices.data(), mesh.indices.size(), mesh.vertices.size());

    if (options.optimize_overdraw) {
        meshopt_optimizeOverdraw(
            mesh.indices.data(), mesh.indices.data(), mesh.indices.size(),
            mesh.vertices.front().position, mesh.vertices.size(), sizeof(Vertex),
            options.overdraw_threshold);
    }

    std::vector<Vertex> reordered(mesh.vertices.size());
    const std::size_t used = meshopt_optimizeVertexFetch(
        reordered.data(), mesh.indices.data(), mesh.indices.size(),
        mesh.vertices.data(), mesh.vertices.size(), sizeof(Vertex));
    if (used == 0 || used > reordered.size()) {
        result.error = "meshoptimizer returned an invalid vertex-fetch count";
        return result;
    }
    reordered.resize(used);
    mesh.vertices.swap(reordered);

    // Validate the adapter's postcondition rather than trusting an external
    // optimizer to have preserved index bounds.
    for (unsigned int i : mesh.indices) {
        if (i >= mesh.vertices.size()) {
            result.error = "optimized index references a vertex outside the output buffer";
            return result;
        }
    }

    result.stats.output_vertices = mesh.vertices.size();
    result.ok = true;
    return result;
}

inline IndexedMesh MakeGrid(unsigned int side) {
    IndexedMesh mesh;
    if (side == 0 || side > 2048) return mesh;

    const std::size_t vertex_count = (static_cast<std::size_t>(side) + 1) * (side + 1);
    const std::size_t index_count = static_cast<std::size_t>(side) * side * 6;
    mesh.vertices.reserve(vertex_count);
    mesh.indices.reserve(index_count);

    for (unsigned int y = 0; y <= side; ++y) {
        for (unsigned int x = 0; x <= side; ++x) {
            Vertex v;
            v.position[0] = static_cast<float>(x);
            v.position[1] = static_cast<float>(y);
            v.position[2] = 0.0f;
            v.uv[0] = static_cast<float>(x) / static_cast<float>(side);
            v.uv[1] = static_cast<float>(y) / static_cast<float>(side);
            mesh.vertices.push_back(v);
        }
    }

    const unsigned int row = side + 1;
    for (unsigned int y = 0; y < side; ++y) {
        for (unsigned int x = 0; x < side; ++x) {
            const unsigned int a = y * row + x;
            const unsigned int b = a + 1;
            const unsigned int c = a + row + 1;
            const unsigned int d = a + row;
            mesh.indices.insert(mesh.indices.end(), {a, b, c, a, c, d});
        }
    }
    return mesh;
}

} // namespace ue::tools::meshopt
