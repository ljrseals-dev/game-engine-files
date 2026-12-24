#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

#include "meshopt_asset_pipeline.hpp"

using Clock = std::chrono::steady_clock;

int main(int argc, char** argv) {
    const unsigned int side = argc > 1 ? static_cast<unsigned int>(std::stoul(argv[1])) : 256u;
    if (side == 0 || side > 2048) {
        std::cerr << "usage: ue_meshopt_asset_bench [grid_side 1..2048]\n";
        return 2;
    }

    auto mesh = ue::tools::meshopt::MakeGrid(side);
    const std::size_t input_bytes = mesh.vertices.size() * sizeof(ue::tools::meshopt::Vertex)
                                  + mesh.indices.size() * sizeof(unsigned int);
    const auto start = Clock::now();
    const auto result = ue::tools::meshopt::Optimize(mesh);
    const auto stop = Clock::now();
    if (!result.ok) {
        std::cerr << "optimization failed: " << result.error << "\n";
        return 1;
    }

    const double elapsed_ms = std::chrono::duration<double, std::milli>(stop - start).count();
    const std::size_t output_bytes = mesh.vertices.size() * sizeof(ue::tools::meshopt::Vertex)
                                   + mesh.indices.size() * sizeof(unsigned int);
    std::cout << "workload,grid_side,triangles,input_vertices,output_vertices,index_count,input_bytes,output_bytes,optimize_ms\n";
    std::cout << std::setprecision(10) << "meshopt_grid," << side << ","
              << result.stats.triangles << "," << result.stats.input_vertices << ","
              << result.stats.output_vertices << "," << result.stats.index_count << ","
              << input_bytes << "," << output_bytes << "," << elapsed_ms << "\n";
    return 0;
}
