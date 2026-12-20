// CPU BVH construction, traversal, refit and invalid-input regression tests.
#include <cmath>
#include <limits>
#include <vector>
#include "test_util.hpp"
#include "graphics/bvh.hpp"

using namespace ue::graphics::accel;

static Triangle Tri(float x,float y,float z,std::uint32_t id) {
    return {{x,y,z},{x+1,y,z},{x,y+1,z},id};
}
static bool Brute(const std::vector<Triangle>& ts,const Ray& ray,Hit& out) {
    bool found=false;Hit best;best.t=ray.t_max;
    for(const auto& t:ts){float d,u,v;if(Bvh::IntersectTriangle(ray,t,best.t,d,u,v)){best={d,u,v,t.primitive_id};found=true;}}
    if(found) out=best;
    return found;
}
int main() {
    Bvh bvh;Hit h;
    CHECK(bvh.Build({}));
    CHECK(bvh.Empty()&&bvh.TriangleCount()==0);
    CHECK(!bvh.Trace({{0,0,0},{0,0,1}},h));
    CHECK(bvh.Build({Tri(0,0,5,7),Tri(2,0,8,8),Tri(-2,0,3,9)}));
    CHECK(!bvh.Empty()&&bvh.NodeCount()>=1&&bvh.Stats().input_triangles==3);
    CHECK(bvh.Trace({{0.2f,0.2f,0},{0,0,1}},h));
    CHECK(h.primitive_id==9&&std::fabs(h.t-3.0f)<1e-5f);
    CHECK(bvh.Occluded({{0.2f,0.2f,0},{0,0,1},0,4}));
    CHECK(!bvh.Occluded({{0.2f,0.2f,0},{0,0,1},0,2}));
    CHECK(!bvh.Trace({{4,4,0},{0,0,1}},h));
    CHECK(!bvh.Trace({{0,0,0},{0,0,0}},h));

    // Parallel slab rays and rays starting inside a box.
    Bounds3 box;box.Expand(Vec3{-1,-1,-1});box.Expand(Vec3{1,1,1});
    CHECK(Bvh::IntersectBounds({{0,0,-3},{0,0,1}},box,10));
    CHECK(!Bvh::IntersectBounds({{2,0,-3},{0,0,1}},box,10));
    CHECK(Bvh::IntersectBounds({{0,0,0},{1,0,0}},box,10));

    // Degenerate triangles remain safe but cannot produce hits.
    CHECK(bvh.Build({{{0,0,2},{1,0,2},{2,0,2},42}}));
    CHECK(bvh.Stats().degenerate_triangles==1);
    CHECK(!bvh.Trace({{0.2f,0.2f,0},{0,0,1}},h));

    // Non-finite geometry is rejected transactionally.
    CHECK(!bvh.Build({{{NAN,0,0},{1,0,0},{0,1,0},1}}));
    CHECK(bvh.Empty());
    CHECK(!bvh.Build({Tri(0,0,1,1)},0));
    CHECK(bvh.Build({Tri(0,0,2,1)}));
    CHECK(!bvh.Refit({}));
    auto moved=std::vector<Triangle>{Tri(0,0,6,1)};
    CHECK(bvh.Refit(moved));
    CHECK(bvh.Trace({{0.2f,0.2f,0},{0,0,1}},h)&&std::fabs(h.t-6.0f)<1e-5f);

    // Deterministic randomized parity against a brute-force reference.
    std::vector<Triangle> many;
    for(std::uint32_t i=0;i<240;++i) many.push_back(Tri(float(int(i%17)-8)*1.7f,float(int(i/17)-7)*1.4f,2.0f+float(i%13),i));
    CHECK(bvh.Build(many,3));
    std::uint32_t seed=0x12345678u;
    for(int i=0;i<300;++i) {
        seed=seed*1664525u+1013904223u;float x=float(seed>>8)*(1.0f/16777216.0f)*34.0f-17.0f;
        seed=seed*1664525u+1013904223u;float y=float(seed>>8)*(1.0f/16777216.0f)*24.0f-12.0f;
        Ray ray{{x,y,0},{0,0,1},0,100};Hit accelerated,reference;
        bool a=bvh.Trace(ray,accelerated),r=Brute(many,ray,reference);
        CHECK(a==r);
        if(a&&r){CHECK(accelerated.primitive_id==reference.primitive_id);CHECK(std::fabs(accelerated.t-reference.t)<1e-5f);}
    }
    // Large flat workload exercises partitioning and bounded recursion.
    std::vector<Triangle> large;
    for(std::uint32_t i=0;i<4096;++i) large.push_back(Tri(float(i%64),float(i/64),10.0f,i));
    CHECK(bvh.Build(large));
    CHECK(bvh.NodeCount()>1&&bvh.Stats().max_depth<64);
    CHECK(bvh.Trace({{10.2f,10.2f,0},{0,0,1}},h));
    return tu::Finish("ue_bvh");
}
