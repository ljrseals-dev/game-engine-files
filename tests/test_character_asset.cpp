#include "character/character_asset.hpp"
#include <iostream>
using namespace ue::character;
int main(){
 CharacterAsset a; a.info.id="fixture:1"; a.info.name="fixture"; a.info.sourceFormat="CIF";
 auto root=a.skeleton.AddBone("root",-1,ue::anim::BoneTransform{}); if(!root)return 1;
 Material mat;mat.id="mat:1";mat.name="mat";a.materials.push_back(mat);
 Mesh m;m.id="mesh:1";m.name="triangle";m.materialId="mat:1";m.vertices.resize(3);
 m.vertices[0].position={0,0,0};m.vertices[1].position={1,0,0};m.vertices[2].position={0,1,0};m.indices={0,1,2};a.meshes.push_back(m);
 if(!a.Validate())return 2;a.meshes[0].indices[2]=9;if(a.Validate())return 3;
 std::cout<<"character asset checks passed\n";return 0;
}
