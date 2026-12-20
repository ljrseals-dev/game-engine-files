#include "character/character_asset.hpp"
#include <iostream>

using namespace ue::character;

int main() {
    CharacterAsset asset;
    asset.info.id = "fixture:1";
    asset.info.name = "fixture";
    asset.info.sourceFormat = "CIF";
    auto root = asset.skeleton.AddBone("root", -1, ue::anim::BoneTransform{});
    if (!root) return 1;

    Material material;
    material.id = "mat:1";
    material.name = "material";
    asset.materials.push_back(material);

    Mesh mesh;
    mesh.id = "mesh:1";
    mesh.name = "triangle";
    mesh.materialId = "mat:1";
    mesh.vertices.resize(3);
    mesh.vertices[0].position = {0, 0, 0};
    mesh.vertices[1].position = {1, 0, 0};
    mesh.vertices[2].position = {0, 1, 0};
    mesh.indices = {0, 1, 2};
    asset.meshes.push_back(mesh);

    if (!asset.Validate()) return 2;
    asset.meshes[0].indices[2] = 9;
    if (asset.Validate()) return 3;
    std::cout << "character asset checks passed\n";
    return 0;
}
