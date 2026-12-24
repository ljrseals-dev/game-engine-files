#pragma once
// Backend-independent BVH contract and deterministic CPU reference implementation.
// C++17, standard-library only. GPU/Metal/SH-4 implementations may implement IBvh separately.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <numeric>
#include <vector>
namespace ue::graphics::accel {
struct Vec3 {
 float x=0,y=0,z=0;
 Vec3 operator+(Vec3 b) const{return{x+b.x,y+b.y,z+b.z};}
 Vec3 operator-(Vec3 b) const{return{x-b.x,y-b.y,z-b.z};}
 Vec3 operator*(float s) const{return{x*s,y*s,z*s};}
 float Dot(Vec3 b) const{return x*b.x+y*b.y+z*b.z;}
 Vec3 Cross(Vec3 b) const{return{y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
 bool Finite() const{return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z);}
};
struct Aabb {
 Vec3 min,max;
 bool Valid() const{return min.Finite()&&max.Finite()&&min.x<=max.x&&min.y<=max.y&&min.z<=max.z;}
 Vec3 Center() const{return(min+max)*.5f;}
 Vec3 Extent() const{return max-min;}
 float SurfaceArea() const{Vec3 e=Extent();return 2*(e.x*e.y+e.y*e.z+e.z*e.x);}
 bool Overlaps(const Aabb& b) const{return min.x<=b.max.x&&max.x>=b.min.x&&min.y<=b.max.y&&max.y>=b.min.y&&min.z<=b.max.z&&max.z>=b.min.z;}
 void Include(Vec3 p){min={std::min(min.x,p.x),std::min(min.y,p.y),std::min(min.z,p.z)};max={std::max(max.x,p.x),std::max(max.y,p.y),std::max(max.z,p.z)};}
 void Include(const Aabb& b){Include(b.min);Include(b.max);}
 static Aabb Empty(){float i=std::numeric_limits<float>::infinity();return{{i,i,i},{-i,-i,-i}};}
};
struct Ray {
 Vec3 origin,direction;float t_min=1e-4f,t_max=std::numeric_limits<float>::infinity();
 bool Valid() const{return origin.Finite()&&direction.Finite()&&direction.Dot(direction)>1e-20f&&std::isfinite(t_min)&&t_min>=0&&t_max>=t_min&&!std::isnan(t_max);}
};
struct Triangle {
 Vec3 a,b,c;std::uint32_t primitive_id=0;
 bool Valid() const{return a.Finite()&&b.Finite()&&c.Finite();}
 Aabb Bounds() const{Aabb box=Aabb::Empty();box.Include(a);box.Include(b);box.Include(c);return box;}
 Vec3 Centroid() const{return(a+b+c)*(1.0f/3.0f);}
};
struct Hit {bool hit=false;float distance=std::numeric_limits<float>::infinity(),u=0,v=0;std::uint32_t primitive_id=0;};
struct BuildOptions {std::size_t leaf_size=4,max_depth=64;};
struct BvhStats {std::size_t primitive_count=0,node_count=0,leaf_count=0,max_depth=0,memory_bytes=0;};
class IBvh {
public:
 virtual ~IBvh()=default;
 virtual bool Build(const std::vector<Triangle>&,const BuildOptions& = BuildOptions{})=0;
 virtual bool Refit(const std::vector<Triangle>&)=0;
 virtual bool Intersect(const Ray&,Hit&) const=0;
 virtual bool Query(const Aabb&,std::vector<std::uint32_t>&) const=0;
 virtual BvhStats Stats() const=0;
};
class CpuBvh final:public IBvh {
 struct Node {Aabb bounds=Aabb::Empty();std::uint32_t first=0,count=0,left=0,right=0;bool Leaf()const{return count!=0;}};
public:
 bool Build(const std::vector<Triangle>& tris,const BuildOptions& opt=BuildOptions{}) override {
  if(opt.leaf_size==0||opt.leaf_size>1024||opt.max_depth==0||opt.max_depth>128)return false;
  for(const auto& t:tris)if(!t.Valid())return false;
  triangles_=tris;indices_.resize(tris.size());std::iota(indices_.begin(),indices_.end(),std::uint32_t{0});
  nodes_.clear();options_=opt;stats_={};stats_.primitive_count=tris.size();
  if(!tris.empty()){nodes_.reserve(tris.size()*2);BuildNode(0,static_cast<std::uint32_t>(indices_.size()),0);}
  UpdateStats();return true;
 }
 bool Refit(const std::vector<Triangle>& tris) override {
  if(tris.size()!=triangles_.size())return false;
  for(const auto& t:tris)if(!t.Valid())return false;
  triangles_=tris;if(!nodes_.empty())RefitNode(0);UpdateStats();return true;
 }
 bool Intersect(const Ray& ray,Hit& hit) const override {
  hit=Hit{};if(!ray.Valid()||nodes_.empty())return false;
  float closest=ray.t_max;std::vector<std::uint32_t> stack;stack.reserve(stats_.max_depth+1);stack.push_back(0);bool found=false;
  while(!stack.empty()){
   const Node& n=nodes_[stack.back()];stack.pop_back();
   if(!IntersectsBounds(ray,n.bounds,closest))continue;
   if(n.Leaf()){
    for(std::uint32_t i=0;i<n.count;++i){const Triangle& t=triangles_[indices_[n.first+i]];float d=0,u=0,v=0;
     if(IntersectTriangle(ray,t,d,u,v)&&d<closest){closest=d;hit={true,d,u,v,t.primitive_id};found=true;}}
   }else{
    float ln=0,rn=0;bool l=IntersectsBounds(ray,nodes_[n.left].bounds,closest,&ln),r=IntersectsBounds(ray,nodes_[n.right].bounds,closest,&rn);
    if(l&&r){if(ln<rn){stack.push_back(n.right);stack.push_back(n.left);}else{stack.push_back(n.left);stack.push_back(n.right);}}
    else if(l)stack.push_back(n.left);else if(r)stack.push_back(n.right);
   }
  }return found;
 }
 bool Query(const Aabb& box,std::vector<std::uint32_t>& ids) const override {
  ids.clear();if(!box.Valid())return false;if(nodes_.empty())return true;std::vector<std::uint32_t> stack{0};
  while(!stack.empty()){const Node& n=nodes_[stack.back()];stack.pop_back();if(!n.bounds.Overlaps(box))continue;
   if(n.Leaf())for(std::uint32_t i=0;i<n.count;++i){const Triangle& t=triangles_[indices_[n.first+i]];if(t.Bounds().Overlaps(box))ids.push_back(t.primitive_id);}
   else{stack.push_back(n.left);stack.push_back(n.right);}
  }std::sort(ids.begin(),ids.end());return true;
 }
 BvhStats Stats()const override{return stats_;}
private:
 static bool IntersectsBounds(const Ray& r,const Aabb& b,float limit,float* near_out=nullptr){
  float lo=r.t_min,hi=std::min(r.t_max,limit);float o[3]={r.origin.x,r.origin.y,r.origin.z},d[3]={r.direction.x,r.direction.y,r.direction.z};
  float mn[3]={b.min.x,b.min.y,b.min.z},mx[3]={b.max.x,b.max.y,b.max.z};
  for(int a=0;a<3;++a){if(std::fabs(d[a])<1e-20f){if(o[a]<mn[a]||o[a]>mx[a])return false;continue;}
   float x=(mn[a]-o[a])/d[a],y=(mx[a]-o[a])/d[a];if(x>y)std::swap(x,y);lo=std::max(lo,x);hi=std::min(hi,y);if(hi<lo)return false;}
  if (near_out) *near_out = lo;
  return true;
 }
 static bool IntersectTriangle(const Ray& r,const Triangle& t,float& distance,float& u,float& v){
  Vec3 e1=t.b-t.a,e2=t.c-t.a,p=r.direction.Cross(e2);float det=e1.Dot(p);if(std::fabs(det)<1e-8f)return false;
  float inv=1.0f/det;Vec3 s=r.origin-t.a;u=s.Dot(p)*inv;if(u<0||u>1)return false;
  Vec3 q=s.Cross(e1);v=r.direction.Dot(q)*inv;if(v<0||u+v>1)return false;
  distance=e2.Dot(q)*inv;return distance>=r.t_min&&distance<=r.t_max&&std::isfinite(distance);
 }
 std::uint32_t BuildNode(std::uint32_t first,std::uint32_t count,std::size_t depth){
  std::uint32_t index=static_cast<std::uint32_t>(nodes_.size());nodes_.push_back(Node{});Node n;n.first=first;n.count=count;
  Aabb bounds=Aabb::Empty(),centers=Aabb::Empty();
  for(std::uint32_t i=first;i<first+count;++i){const auto& t=triangles_[indices_[i]];bounds.Include(t.Bounds());centers.Include(t.Centroid());}
  n.bounds=bounds;stats_.max_depth=std::max(stats_.max_depth,depth);
  if(count<=options_.leaf_size||depth>=options_.max_depth){nodes_[index]=n;++stats_.leaf_count;return index;}
  Vec3 e=centers.Extent();int axis=e.y>e.x?1:0;if((axis==0?e.x:e.y)<e.z)axis=2;
  float span=axis==0?e.x:(axis==1?e.y:e.z);if(span<=1e-8f){nodes_[index]=n;++stats_.leaf_count;return index;}
  std::uint32_t mid=first+count/2;
  auto coord=[&](std::uint32_t id){Vec3 c=triangles_[id].Centroid();return axis==0?c.x:(axis==1?c.y:c.z);};
  std::nth_element(indices_.begin()+first,indices_.begin()+mid,indices_.begin()+first+count,[&](std::uint32_t a,std::uint32_t b){float x=coord(a),y=coord(b);return x==y?triangles_[a].primitive_id<triangles_[b].primitive_id:x<y;});
  n.count=0;n.left=BuildNode(first,mid-first,depth+1);n.right=BuildNode(mid,first+count-mid,depth+1);nodes_[index]=n;return index;
 }
 Aabb RefitNode(std::uint32_t i){Node& n=nodes_[i];Aabb b=Aabb::Empty();if(n.Leaf()){for(std::uint32_t j=0;j<n.count;++j)b.Include(triangles_[indices_[n.first+j]].Bounds());}
  else{b.Include(RefitNode(n.left));b.Include(RefitNode(n.right));}n.bounds=b;return b;}
 void UpdateStats(){stats_.node_count=nodes_.size();stats_.memory_bytes=nodes_.capacity()*sizeof(Node)+indices_.capacity()*sizeof(std::uint32_t)+triangles_.capacity()*sizeof(Triangle);}
 std::vector<Triangle> triangles_;std::vector<std::uint32_t> indices_;std::vector<Node> nodes_;BuildOptions options_;BvhStats stats_;
};
inline std::unique_ptr<IBvh> CreateCpuBvh(){return std::unique_ptr<IBvh>(new CpuBvh());}
} // namespace ue::graphics::accel
