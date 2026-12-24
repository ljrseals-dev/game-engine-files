#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <vector>

#include "meshopt_asset_pipeline.hpp"

namespace {
int failures = 0;
#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << __LINE__ << ": " #x "\n"; ++failures; } } while (0)

using ue::tools::meshopt::IndexedMesh;
using ue::tools::meshopt::Vertex;

using Point = std::array<float, 3>;
using TriangleKey = std::array<Point, 3>;

std::vector<TriangleKey> Geometry(const IndexedMesh& mesh) {
    std::vector<TriangleKey> out;
    for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
        TriangleKey key{{
            Point{{mesh.vertices[mesh.indices[i]].position[0], mesh.vertices[mesh.indices[i]].position[1], mesh.vertices[mesh.indices[i]].position[2]}},
            Point{{mesh.vertices[mesh.indices[i + 1]].position[0], mesh.vertices[mesh.indices[i + 1]].position[1], mesh.vertices[mesh.indices[i + 1]].position[2]}},
            Point{{mesh.vertices[mesh.indices[i + 2]].position[0], mesh.vertices[mesh.indices[i + 2]].position[1], mesh.vertices[mesh.indices[i + 2]].position[2]}}
        }};
        std::sort(key.begin(), key.end());
        out.push_back(key);
    }
    std::sort(out.begin(), out.end());
    return out;
}
}

int main() {
    using namespace ue::tools::meshopt;

    IndexedMesh mesh = MakeGrid(32);
    const auto original_geometry = Geometry(mesh);
    const std::size_t original_indices = mesh.indices.size();
    const auto result = Optimize(mesh);
    CHECK(result.ok);
    CHECK(result.stats.input_vertices == 1089);
    CHECK(result.stats.output_vertices == 1089);
    CHECK(result.stats.index_count == original_indices);
    CHECK(result.stats.triangles == 2048);
    CHECK(mesh.indices.size() == original_indices);
    CHECK(Geometry(mesh) == original_geometry);
    for (unsigned int i : mesh.indices) CHECK(i < mesh.vertices.size());

    IndexedMesh invalid;
    CHECK(!Optimize(invalid).ok);
    invalid.vertices.push_back(Vertex{});
    invalid.indices = {0, 1, 2};
    CHECK(!Optimize(invalid).ok);
    invalid.vertices.resize(3);
    invalid.indices = {0, 1};
    CHECK(!Optimize(invalid).ok);
    invalid.indices = {0, 1, 9};
    CHECK(!Optimize(invalid).ok);
    invalid.indices = {0, 1, 2};
    OptimizeOptions bad_threshold;
    bad_threshold.overdraw_threshold = 0.99f;
    CHECK(!Optimize(invalid, bad_threshold).ok);

    IndexedMesh no_overdraw = MakeGrid(4);
    OptimizeOptions cache_fetch_only;
    cache_fetch_only.optimize_overdraw = false;
    CHECK(Optimize(no_overdraw, cache_fetch_only).ok);
    CHECK(no_overdraw.indices.size() == 96);
    CHECK(Geometry(no_overdraw).size() == 32);

    if (failures) return 1;
    std::cout << "meshoptimizer adapter tests passed: triangles=" << result.stats.triangles
              << " vertices=" << result.stats.input_vertices << "->" << result.stats.output_vertices << "\n";
    return 0;
}
