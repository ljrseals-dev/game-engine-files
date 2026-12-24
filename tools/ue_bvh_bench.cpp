#include <chrono>
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
#include "graphics/acceleration_structure.hpp"
using namespace ue::graphics::accel;using Clock=std::chrono::steady_clock;
template<class F>double Ms(F f){auto a=Clock::now();f();return std::chrono::duration<double,std::milli>(Clock::now()-a).count();}
int main(int argc,char** argv){
 unsigned side=argc>1?static_cast<unsigned>(std::stoul(argv[1])):128u;std::size_t count=argc>2?std::stoull(argv[2]):200000u;
 if(!side||side>2048||!count){std::cerr<<"usage: ue_bvh_bench [grid_side 1..2048] [ray_count >0]\n";return 2;}
 std::vector<Triangle> tris;tris.reserve(std::size_t(side)*side*2);std::uint32_t id=0;
 for(unsigned y=0;y<side;++y)for(unsigned x=0;x<side;++x){float a=float(x),b=float(y);tris.push_back({{a,b,0},{a+1,b,0},{a+1,b+1,0},id++});tris.push_back({{a,b,0},{a+1,b+1,0},{a,b+1,0},id++});}
 std::mt19937 rng(0x55455031u);std::uniform_real_distribution<float> xy(0,float(side));std::vector<Ray> rays;rays.reserve(count);
 for(std::size_t i=0;i<count;++i)rays.push_back({{xy(rng),xy(rng),10},{0,0,-1},0,20});
 CpuBvh b;double build=Ms([&]{if(!b.Build(tris))throw std::runtime_error("build failed");});std::size_t hits=0;
 double trace=Ms([&]{Hit h;for(const auto& r:rays)if(b.Intersect(r,h))++hits;});
 auto moved=tris;for(auto& t:moved){t.a.z+=.25f;t.b.z+=.25f;t.c.z+=.25f;}double refit=Ms([&]{if(!b.Refit(moved))throw std::runtime_error("refit failed");});
 std::vector<std::uint32_t> ids;Aabb q{{side*.25f,side*.25f,-1},{side*.75f,side*.75f,1}};
 double query=Ms([&]{for(int i=0;i<100;++i)if(!b.Query(q,ids))throw std::runtime_error("query failed");});auto s=b.Stats();
 std::cout<<"workload,grid_side,triangles,rays,build_ms,trace_ms,refit_ms,query_100_ms,hits,rays_per_second,nodes,leaves,memory_bytes\n";
 std::cout<<"cpu_bvh,"<<side<<","<<tris.size()<<","<<count<<","<<build<<","<<trace<<","<<refit<<","<<query<<","<<hits<<","<<(trace>0?count/(trace/1000):0)<<","<<s.node_count<<","<<s.leaf_count<<","<<s.memory_bytes<<"\n";
 return hits?0:1;
}
