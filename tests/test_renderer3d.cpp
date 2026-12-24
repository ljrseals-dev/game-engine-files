#include <cmath>
#include <cstdint>
#include <vector>
#include "test_util.hpp"
#include "graphics/renderer3d.hpp"

using namespace ue;
using namespace ue::graphics;
using namespace ue::graphics::three_d;

static Camera3D Camera(Viewport vp) {
    auto c=Camera3D::Create({0,0,3},{0,0,0},{0,1,0},core::DegToRad(60.0f),
                            (float)vp.w/(float)vp.h,0.1f,20.0f,vp);
    return c.value();
}
static Mesh3D Triangle(float z=0.0f) {
    Mesh3D m;
    m.vertices={
        {{-0.85f,-0.75f,z},{0,0,1},{0,0},{1,1,1}},
        {{ 0.85f,-0.75f,z},{0,0,1},{1,0},{1,1,1}},
        {{ 0.00f, 0.85f,z},{0,0,1},{0.5f,1},{1,1,1}}
    };
    m.indices={0,1,2};
    return m;
}
static Material3D Red() {
    Material3D m; m.baseColor={1,0,0}; m.ambientColor={0,0,0}; m.lightColor={1,1,1};
    m.lightDirection={0,0,1}; m.diffuseStrength=1; return m;
}

int main() {
    // Projection and view matrices reject invalid or degenerate camera inputs.
    {
        CHECK(!Mat4::Perspective(0,1,0.1f,10).ok());
        CHECK(!Mat4::Perspective(core::DegToRad(60),0,0.1f,10).ok());
        CHECK(!Mat4::Perspective(core::DegToRad(60),1,1,1).ok());
        CHECK(!Mat4::LookAt({0,0,0},{0,0,0},{0,1,0}).ok());
        CHECK(!Mat4::LookAt({0,0,0},{0,0,-1},{0,0,-1}).ok());
        CHECK(Mat4::Perspective(core::DegToRad(60),1,0.1f,100).ok());
        CHECK(Mat4::LookAt({0,0,3},{0,0,0},{0,1,0}).ok());
    }
    // Perspective-correct interpolation weights differ from affine barycentrics when clip W differs.
    {
        float w[3]={0,0,0};
        CHECK(PerspectiveWeights(1.0f/3,1.0f/3,1.0f/3,1.0f,0.5f,0.25f,w));
        CHECK(std::fabs(w[0]-4.0f/7.0f)<1e-5f);
        CHECK(std::fabs(w[1]-2.0f/7.0f)<1e-5f);
        CHECK(std::fabs(w[2]-1.0f/7.0f)<1e-5f);
        CHECK(!PerspectiveWeights(0.3f,0.3f,0.4f,0,1,1,w));
        CHECK(!PerspectiveWeights(NAN,0.3f,0.4f,1,1,1,w));
    }
    // Texture storage, clamp/repeat addressing and bilinear sampling are deterministic and linear-light.
    {
        const std::vector<float> pixels={
            1,0,0,1,  0,1,0,1,
            0,0,1,1,  1,1,1,1
        };
        auto t=Texture2D::Create(2,2,pixels); CHECK(t.ok());
        Vec4 red=t.value().Sample({0,1},false,false);
        CHECK(red.x==1&&red.y==0&&red.z==0&&red.w==1);
        Vec4 white=t.value().Sample({1,0},false,false);
        CHECK(white.x==1&&white.y==1&&white.z==1);
        Vec4 wrap=t.value().Sample({1,1},true,false);
        CHECK(wrap.x==1&&wrap.y==0&&wrap.z==0);
        Vec4 mid=t.value().Sample({0.5f,0.5f},false,true);
        CHECK(std::fabs(mid.x-0.5f)<1e-6f&&std::fabs(mid.y-0.5f)<1e-6f&&std::fabs(mid.z-0.5f)<1e-6f);
        CHECK(!Texture2D::Create(0,2,pixels).ok());
        CHECK(!Texture2D::Create(1,1,{1,0,0}).ok());
    }
    // Triangle rasterization produces deterministic lit pixels and reports fragment/triangle counts.
    {
        auto fb=Framebuffer::Create(64,64); CHECK(fb.ok()); fb.value().Clear(0,0,0);
        const Camera3D camera=Camera({0,0,64,64});
        SoftwareRenderer3D renderer(fb.value());
        auto stats=renderer.DrawMesh(Triangle(),Mat4::Identity(),camera,Red());
        CHECK(stats.ok());
        CHECK(stats.value().inputTriangles==1&&stats.value().rasterizedTriangles==1);
        CHECK(stats.value().shadedFragments>100);
        float p[4]={0,0,0,0}; CHECK(fb.value().GetPixel(32,32,p));
        CHECK(p[0]>0.9f&&p[1]<0.01f&&p[2]<0.01f);
    }
    // Depth testing is independent of submission order: nearer fragments win and occlude later far fragments.
    {
        auto fb=Framebuffer::Create(64,64); CHECK(fb.ok()); fb.value().Clear(0,0,0);
        const Camera3D camera=Camera({0,0,64,64});
        SoftwareRenderer3D renderer(fb.value());
        Material3D blue=Red(); blue.baseColor={0,0,1};
        CHECK(renderer.DrawMesh(Triangle(-0.5f),Mat4::Identity(),camera,blue).ok());
        CHECK(renderer.DrawMesh(Triangle(0.5f),Mat4::Identity(),camera,Red()).ok());
        CHECK(renderer.DrawMesh(Triangle(-0.5f),Mat4::Identity(),camera,blue).ok());
        float p[4]; CHECK(fb.value().GetPixel(32,32,p));
        CHECK(p[0]>0.9f&&p[2]<0.01f);
    }
    // A triangle crossing the near plane is clipped in homogeneous coordinates, not discarded wholesale.
    {
        auto fb=Framebuffer::Create(64,64); CHECK(fb.ok()); fb.value().Clear(0,0,0);
        auto camera=Camera3D::Create({0,0,0},{0,0,-1},{0,1,0},core::DegToRad(60),1,0.1f,10,{0,0,64,64});
        CHECK(camera.ok());
        Mesh3D mesh=Triangle(-1.0f); mesh.vertices[0].position.z=-0.05f;
        SoftwareRenderer3D renderer(fb.value());
        auto stats=renderer.DrawMesh(mesh,Mat4::Identity(),camera.value(),Red());
        CHECK(stats.ok()&&stats.value().clippedTriangles==1&&stats.value().shadedFragments>0);
    }
    // Non-uniform model scale uses inverse-transpose normal transformation.
    {
        auto fb=Framebuffer::Create(64,64); CHECK(fb.ok()); fb.value().Clear(0,0,0);
        Mat4 model=Mat4::Identity(); model.At(0,0)=2; model.At(1,1)=0.5f; model.At(2,2)=1.5f;
        SoftwareRenderer3D renderer(fb.value());
        auto stats=renderer.DrawMesh(Triangle(),model,Camera({0,0,64,64}),Red());
        CHECK(stats.ok()&&stats.value().shadedFragments>0);
        model.At(1,1)=0;
        CHECK(!renderer.DrawMesh(Triangle(),model,Camera({0,0,64,64}),Red()).ok());
    }
    // Lighting changes with the surface normal/light direction and material validation rejects bad values.
    {
        auto fb=Framebuffer::Create(64,64); CHECK(fb.ok()); const Camera3D camera=Camera({0,0,64,64});
        SoftwareRenderer3D renderer(fb.value());
        fb.value().Clear(0,0,0); Material3D lit=Red();
        CHECK(renderer.DrawMesh(Triangle(),Mat4::Identity(),camera,lit).ok());
        float bright[4]; fb.value().GetPixel(32,32,bright);
        fb.value().Clear(0,0,0); lit.lightDirection={0,0,-1};
        CHECK(renderer.DrawMesh(Triangle(),Mat4::Identity(),camera,lit).ok());
        float dark[4]; fb.value().GetPixel(32,32,dark);
        CHECK(bright[0]>dark[0]+0.5f);
        lit.baseColor.x=-1; CHECK(!renderer.DrawMesh(Triangle(),Mat4::Identity(),camera,lit).ok());
    }
    // Invalid index data is rejected before rasterization; viewport clipping remains bounded by the framebuffer.
    {
        auto fb=Framebuffer::Create(32,32); CHECK(fb.ok());
        Mesh3D bad=Triangle(); bad.indices[2]=99;
        SoftwareRenderer3D renderer(fb.value());
        CHECK(!renderer.DrawMesh(bad,Mat4::Identity(),Camera({0,0,32,32}),Red()).ok());
        auto outside=Camera3D::Create({0,0,3},{0,0,0},{0,1,0},core::DegToRad(60),1,0.1f,20,{100,100,32,32});
        CHECK(outside.ok());
        CHECK(!renderer.DrawMesh(Triangle(),Mat4::Identity(),outside.value(),Red()).ok());
    }
    // Repeated renders of identical input produce byte-identical colour buffers.
    {
        auto a=Framebuffer::Create(48,48),b=Framebuffer::Create(48,48); CHECK(a.ok()&&b.ok());
        a.value().Clear(0.01f,0.02f,0.03f); b.value().Clear(0.01f,0.02f,0.03f);
        const Camera3D camera=Camera({0,0,48,48});
        SoftwareRenderer3D ra(a.value()),rb(b.value());
        CHECK(ra.DrawMesh(Triangle(),Mat4::Identity(),camera,Red()).ok());
        CHECK(rb.DrawMesh(Triangle(),Mat4::Identity(),camera,Red()).ok());
        CHECK(a.value().Color()==b.value().Color());
        CHECK(a.value().Depth()==b.value().Depth());
    }
    return 0;
}
