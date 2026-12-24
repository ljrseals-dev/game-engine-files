#include <cstdio>
#include <string>
#include <vector>
#include "graphics/renderer3d.hpp"
#include "graphics/image_io.hpp"
#include "pipeline/hdr.hpp"

using namespace ue;
using namespace ue::graphics;
using namespace ue::graphics::three_d;

static void AddFace(Mesh3D& mesh,Vec3 a,Vec3 b,Vec3 c,Vec3 d,Vec3 normal) {
    const uint32_t base=(uint32_t)mesh.vertices.size();
    mesh.vertices.push_back({a,normal,{0,0},{1,1,1}});
    mesh.vertices.push_back({b,normal,{1,0},{1,1,1}});
    mesh.vertices.push_back({c,normal,{1,1},{1,1,1}});
    mesh.vertices.push_back({d,normal,{0,1},{1,1,1}});
    mesh.indices.insert(mesh.indices.end(),{base,base+1,base+2,base,base+2,base+3});
}

int main(int argc,char** argv) {
    const std::string outDir=argc>1?argv[1]:".";
    auto target=Framebuffer::Create(320,240);
    if(!target) { std::fprintf(stderr,"framebuffer: %s\n",target.status().ToString().c_str()); return 2; }
    Mesh3D cube;
    AddFace(cube,{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1},{0,0,1});
    AddFace(cube, {1,-1,-1},{-1,-1,-1},{-1,1,-1},{1,1,-1},{0,0,-1});
    AddFace(cube,{1,-1,1},{1,-1,-1},{1,1,-1},{1,1,1},{1,0,0});
    AddFace(cube,{-1,-1,-1},{-1,-1,1},{-1,1,1},{-1,1,-1},{-1,0,0});
    AddFace(cube,{-1,1,1},{1,1,1},{1,1,-1},{-1,1,-1},{0,1,0});
    AddFace(cube,{-1,-1,-1},{1,-1,-1},{1,-1,1},{-1,-1,1},{0,-1,0});

    auto camera=Camera3D::Create({3.2f,2.4f,4.2f},{0,0,0},{0,1,0},core::DegToRad(52.0f),
                                  320.0f/240.0f,0.1f,50.0f,{0,0,320,240});
    if(!camera) { std::fprintf(stderr,"camera: %s\n",camera.status().ToString().c_str()); return 3; }
    Material3D material;
    material.baseColor={0.16f,0.48f,0.88f};
    material.ambientColor={0.08f,0.09f,0.12f};
    material.lightColor={1.0f,0.92f,0.78f};
    material.lightDirection={0.4f,0.8f,0.55f};
    material.diffuseStrength=0.92f;
    material.doubleSided=true;

    target.value().Clear(0.012f,0.018f,0.03f,1.0f);
    SoftwareRenderer3D renderer(target.value());
    auto stats=renderer.DrawMesh(cube,Mat4::Identity(),camera.value(),material);
    if(!stats) { std::fprintf(stderr,"render: %s\n",stats.status().ToString().c_str()); return 4; }

    Image8 image; image.width=target.value().Width(); image.height=target.value().Height();
    image.rgb.resize((size_t)image.width*(size_t)image.height*3);
    const auto& rgba=target.value().Color();
    for(size_t i=0,j=0;i<rgba.size();i+=4,j+=3) {
        image.rgb[j]=ue::pipeline::ToByte(ue::pipeline::LinearToSrgb(rgba[i]));
        image.rgb[j+1]=ue::pipeline::ToByte(ue::pipeline::LinearToSrgb(rgba[i+1]));
        image.rgb[j+2]=ue::pipeline::ToByte(ue::pipeline::LinearToSrgb(rgba[i+2]));
    }
    auto encoded=EncodePng(image);
    if(!encoded) { std::fprintf(stderr,"png: %s\n",encoded.status().ToString().c_str()); return 5; }
    const std::string path=outDir+"/demo_renderer3d.png";
    auto written=WriteFile(path,encoded.value());
    if(!written) { std::fprintf(stderr,"write: %s\n",written.ToString().c_str()); return 6; }
    std::printf("renderer3d triangles=%zu rasterized=%zu fragments=%zu output=%s\n",
                stats.value().inputTriangles,stats.value().rasterizedTriangles,stats.value().shadedFragments,path.c_str());
    return stats.value().shadedFragments>0?0:7;
}
