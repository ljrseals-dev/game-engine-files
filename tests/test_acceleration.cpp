#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <vector>
#include "graphics/acceleration_structure.hpp"
using namespace ue::graphics::accel;
static int failures=0;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "#x"\n";++failures;}}while(0)
static std::vector<Triangle> Grid(unsigned n){std::vector<Triangle> v;std::uint32_t id=0;for(unsigned y=0;y<n;++y)for(unsigned x=0;x<n;++x){float a=float(x),b=float(y);v.push_back({{a,b,0},{a+1,b,0},{a+1,b+1,0},id++});v.push_back({{a,b,0},{a+1,b+1,0},{a,b+1,0},id++});}return v;}
int main(){
 CpuBvh b;auto tris=Grid(16);CHECK(b.Build(tris));auto s=b.Stats();CHECK(s.primitive_count==512&&s.node_count>1&&s.leaf_count>1&&s.memory_bytes>512*sizeof(Triangle));
 Hit h;CHECK(b.Intersect({{4.25f,7.25f,5},{0,0,-1},0,10},h));CHECK(h.hit&&std::fabs(h.distance-5)<1e-5f&&h.primitive_id<512);
 CHECK(!b.Intersect({{30,30,5},{0,0,-1},0,10},h));CHECK(!b.Intersect({{0,0,0},{0,0,0}},h));CHECK(!b.Intersect({{0,0,5},{0,0,-1},8,2},h));
 std::vector<std::uint32_t> ids;CHECK(b.Query({{2.1f,3.1f,-.1f},{4.9f,5.9f,.1f}},ids));CHECK(!ids.empty()&&std::is_sorted(ids.begin(),ids.end()));
 CHECK(b.Query({{100,100,100},{101,101,101}},ids)&&ids.empty());CHECK(!b.Query({{2,2,2},{1,1,1}},ids));
 auto moved=tris;for(auto& t:moved){t.a.z+=2;t.b.z+=2;t.c.z+=2;}CHECK(b.Refit(moved));CHECK(b.Intersect({{4.25f,7.25f,5},{0,0,-1},0,10},h));CHECK(std::fabs(h.distance-3)<1e-5f);
 CHECK(!b.Refit({}));auto bad=tris;bad[0].a.x=std::numeric_limits<float>::quiet_NaN();CHECK(!b.Build(bad));CHECK(b.Stats().primitive_count==512);
 CpuBvh empty;CHECK(empty.Build({}));CHECK(!empty.Intersect({{0,0,1},{0,0,-1}},h));CHECK(empty.Query({{-1,-1,-1},{1,1,1}},ids)&&ids.empty());
 if (failures) return 1;
 std::cout << "BVH tests passed: nodes=" << s.node_count
           << " leaves=" << s.leaf_count
           << " bytes=" << s.memory_bytes << "\n";
 return 0;
}
