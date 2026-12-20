#pragma once
// Portable CPU BVH (binary, binned SAH). C++17; no graphics API or platform dependency.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <vector>

namespace ue::graphics::accel {

struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3 operator+(const Vec3& b) const { return {x+b.x,y+b.y,z+b.z}; }
    Vec3 operator-(const Vec3& b) const { return {x-b.x,y-b.y,z-b.z}; }
    Vec3 operator*(float s) const { return {x*s,y*s,z*s}; }
    float Dot(const Vec3& b) const { return x*b.x+y*b.y+z*b.z; }
    Vec3 Cross(const Vec3& b) const { return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x}; }
};

inline bool Finite(Vec3 v) { return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z); }

struct Ray {
    Vec3 origin, direction;
    float t_min = 1.0e-4f;
    float t_max = std::numeric_limits<float>::infinity();
    bool Valid() const {
        return Finite(origin)&&Finite(direction)&&std::isfinite(t_min)&&!std::isnan(t_max)
            &&t_min>=0&&t_max>=t_min&&direction.Dot(direction)>0;
    }
};

struct Triangle {
    Vec3 a, b, c;
    std::uint32_t primitive_id = 0;
};

struct Bounds3 {
    Vec3 min{std::numeric_limits<float>::infinity(),std::numeric_limits<float>::infinity(),std::numeric_limits<float>::infinity()};
    Vec3 max{-std::numeric_limits<float>::infinity(),-std::numeric_limits<float>::infinity(),-std::numeric_limits<float>::infinity()};
    bool Empty() const { return min.x>max.x||min.y>max.y||min.z>max.z; }
    bool Valid() const { return !Empty()&&Finite(min)&&Finite(max); }
    void Expand(Vec3 p) {
        min={std::min(min.x,p.x),std::min(min.y,p.y),std::min(min.z,p.z)};
        max={std::max(max.x,p.x),std::max(max.y,p.y),std::max(max.z,p.z)};
    }
    void Include(const Bounds3& b) { if(!b.Empty()){Expand(b.min);Expand(b.max);} }
    Vec3 Centroid() const { return (min+max)*0.5f; }
    float Area() const {
        if(Empty()) return 0;
        Vec3 d=max-min;
        return 2.0f*(d.x*d.y+d.y*d.z+d.z*d.x);
    }
};

struct Hit {
    float t = std::numeric_limits<float>::infinity();
    float u = 0, v = 0;
    std::uint32_t primitive_id = 0;
};

struct BuildStats {
    std::size_t input_triangles = 0;
    std::size_t nodes = 0;
    std::size_t leaves = 0;
    std::size_t degenerate_triangles = 0;
    std::size_t max_depth = 0;
};

class Bvh {
public:
    static constexpr std::size_t kBucketCount = 12;
    static constexpr std::size_t kDefaultLeafSize = 4;

    bool Build(const std::vector<Triangle>& triangles, std::size_t leaf_size = kDefaultLeafSize) {
        Clear();
        if(leaf_size==0||leaf_size>1024) return false;
        for(const Triangle& t:triangles) if(!Finite(t.a)||!Finite(t.b)||!Finite(t.c)) return false;
        triangles_=triangles;
        stats_.input_triangles=triangles_.size();
        for(const Triangle& t:triangles_) if(Degenerate(t)) ++stats_.degenerate_triangles;
        order_.resize(triangles_.size());
        std::iota(order_.begin(),order_.end(),std::size_t(0));
        leaf_size_=leaf_size;
        if(!order_.empty()) BuildRange(0,order_.size(),0);
        stats_.nodes=nodes_.size();
        return true;
    }

    // Refit preserves topology and primitive ordering. The replacement mesh must have identical cardinality.
    bool Refit(const std::vector<Triangle>& triangles) {
        if(triangles.size()!=triangles_.size()) return false;
        for(const Triangle& t:triangles) if(!Finite(t.a)||!Finite(t.b)||!Finite(t.c)) return false;
        triangles_=triangles;
        for(std::size_t i=nodes_.size();i>0;--i) {
            Node& n=nodes_[i-1];
            n.bounds=Bounds3{};
            if(n.Leaf()) {
                for(std::size_t j=0;j<n.count;++j) n.bounds.Include(TriangleBounds(triangles_[order_[n.first+j]]));
            } else {
                n.bounds.Include(nodes_[n.left].bounds);
                n.bounds.Include(nodes_[n.right].bounds);
            }
        }
        stats_.degenerate_triangles=0;
        for(const Triangle& t:triangles_) if(Degenerate(t)) ++stats_.degenerate_triangles;
        return true;
    }

    void Clear() {
        triangles_.clear(); order_.clear(); nodes_.clear(); stats_=BuildStats{}; leaf_size_=kDefaultLeafSize;
    }
    bool Empty() const { return nodes_.empty(); }
    std::size_t TriangleCount() const { return triangles_.size(); }
    std::size_t NodeCount() const { return nodes_.size(); }
    const BuildStats& Stats() const { return stats_; }

    bool Trace(const Ray& ray, Hit& hit) const {
        if(Empty()||!ray.Valid()) return false;
        Hit closest; closest.t=ray.t_max;
        std::vector<std::uint32_t> stack;
        stack.reserve(stats_.max_depth+1);
        stack.push_back(0);
        bool found=false;
        while(!stack.empty()) {
            const std::uint32_t index=stack.back(); stack.pop_back();
            const Node& node=nodes_[index];
            if(!IntersectBounds(ray,node.bounds,closest.t)) continue;
            if(node.Leaf()) {
                for(std::size_t i=0;i<node.count;++i) {
                    const Triangle& tri=triangles_[order_[node.first+i]];
                    float t,u,v;
                    if(IntersectTriangle(ray,tri,closest.t,t,u,v)) {
                        closest={t,u,v,tri.primitive_id}; found=true;
                    }
                }
            } else {
                float left_t=0,right_t=0;
                const bool lh=IntersectBounds(ray,nodes_[node.left].bounds,closest.t,&left_t);
                const bool rh=IntersectBounds(ray,nodes_[node.right].bounds,closest.t,&right_t);
                if(lh&&rh) {
                    if(left_t<right_t){stack.push_back(node.right);stack.push_back(node.left);}
                    else {stack.push_back(node.left);stack.push_back(node.right);}
                } else if(lh) stack.push_back(node.left);
                else if(rh) stack.push_back(node.right);
            }
        }
        if(found) hit=closest;
        return found;
    }

    bool Occluded(const Ray& ray) const {
        if(Empty()||!ray.Valid()) return false;
        std::vector<std::uint32_t> stack; stack.reserve(stats_.max_depth+1); stack.push_back(0);
        while(!stack.empty()) {
            const Node& node=nodes_[stack.back()]; stack.pop_back();
            if(!IntersectBounds(ray,node.bounds,ray.t_max)) continue;
            if(node.Leaf()) {
                for(std::size_t i=0;i<node.count;++i) {
                    float t,u,v;
                    if(IntersectTriangle(ray,triangles_[order_[node.first+i]],ray.t_max,t,u,v)) return true;
                }
            } else { stack.push_back(node.left); stack.push_back(node.right); }
        }
        return false;
    }

    static bool IntersectBounds(const Ray& ray,const Bounds3& b,float limit,float* near_out=nullptr) {
        if(!ray.Valid()||!b.Valid()) return false;
        float lo=ray.t_min,hi=std::min(ray.t_max,limit);
        const float o[3]={ray.origin.x,ray.origin.y,ray.origin.z};
        const float d[3]={ray.direction.x,ray.direction.y,ray.direction.z};
        const float mn[3]={b.min.x,b.min.y,b.min.z};
        const float mx[3]={b.max.x,b.max.y,b.max.z};
        for(int axis=0;axis<3;++axis) {
            if(std::fabs(d[axis])<1.0e-20f) {
                if(o[axis]<mn[axis]||o[axis]>mx[axis]) return false;
            } else {
                float a=(mn[axis]-o[axis])/d[axis],c=(mx[axis]-o[axis])/d[axis];
                if(a>c) std::swap(a,c);
                lo=std::max(lo,a); hi=std::min(hi,c);
                if(hi<lo) return false;
            }
        }
        if(near_out) *near_out=lo;
        return true;
    }

    static bool IntersectTriangle(const Ray& ray,const Triangle& tri,float limit,float& t,float& u,float& v) {
        if(!ray.Valid()||!Finite(tri.a)||!Finite(tri.b)||!Finite(tri.c)) return false;
        const Vec3 e1=tri.b-tri.a,e2=tri.c-tri.a;
        const Vec3 p=ray.direction.Cross(e2);
        const float det=e1.Dot(p);
        if(!std::isfinite(det)||std::fabs(det)<1.0e-8f) return false;
        const float inv=1.0f/det;
        const Vec3 s=ray.origin-tri.a;
        const float bu=s.Dot(p)*inv;
        if(bu<0||bu>1) return false;
        const Vec3 q=s.Cross(e1);
        const float bv=ray.direction.Dot(q)*inv;
        if(bv<0||bu+bv>1) return false;
        const float bt=e2.Dot(q)*inv;
        if(!std::isfinite(bt)||bt<ray.t_min||bt>std::min(ray.t_max,limit)) return false;
        t=bt;u=bu;v=bv;return true;
    }

private:
    struct Node {
        Bounds3 bounds;
        std::uint32_t left=0,right=0;
        std::size_t first=0,count=0;
        bool Leaf() const { return count!=0; }
    };
    struct Bucket { Bounds3 bounds; std::size_t count=0; };

    static Bounds3 TriangleBounds(const Triangle& t) {
        Bounds3 b;b.Expand(t.a);b.Expand(t.b);b.Expand(t.c);return b;
    }
    static Vec3 Centroid(const Triangle& t) { return (t.a+t.b+t.c)*(1.0f/3.0f); }
    static bool Degenerate(const Triangle& t) {
        const Vec3 n=(t.b-t.a).Cross(t.c-t.a); return n.Dot(n)<1.0e-20f;
    }
    static float Component(Vec3 v,int axis) { return axis==0?v.x:(axis==1?v.y:v.z); }
    static float BucketCost(const Bucket& b) { return float(b.count)*b.bounds.Area(); }

    std::uint32_t BuildRange(std::size_t begin,std::size_t end,std::size_t depth) {
        const std::uint32_t index=static_cast<std::uint32_t>(nodes_.size());
        nodes_.push_back(Node{});
        stats_.max_depth=std::max(stats_.max_depth,depth);
        Bounds3 bounds,centroids;
        for(std::size_t i=begin;i<end;++i) {
            const Triangle& t=triangles_[order_[i]];
            bounds.Include(TriangleBounds(t));centroids.Expand(Centroid(t));
        }
        const std::size_t count=end-begin;
        auto make_leaf=[&](){nodes_[index].bounds=bounds;nodes_[index].first=begin;nodes_[index].count=count;++stats_.leaves;return index;};
        if(count<=leaf_size_||depth>=64||count<2) return make_leaf();

        const float parent_area=bounds.Area();
        float best_cost=std::numeric_limits<float>::infinity();
        int best_axis=-1,best_split=-1;
        if(parent_area>1.0e-20f) {
            for(int axis=0;axis<3;++axis) {
                const float cmin=Component(centroids.min,axis),extent=Component(centroids.max-centroids.min,axis);
                if(!(extent>1.0e-8f)) continue;
                std::array<Bucket,kBucketCount> buckets{};
                for(std::size_t i=begin;i<end;++i) {
                    const float c=Component(Centroid(triangles_[order_[i]]),axis);
                    const std::size_t b=std::min(kBucketCount-1,static_cast<std::size_t>((c-cmin)/extent*kBucketCount));
                    ++buckets[b].count;buckets[b].bounds.Include(TriangleBounds(triangles_[order_[i]]));
                }
                for(std::size_t split=0;split+1<kBucketCount;++split) {
                    Bucket left,right;
                    for(std::size_t b=0;b<=split;++b){left.count+=buckets[b].count;left.bounds.Include(buckets[b].bounds);}
                    for(std::size_t b=split+1;b<kBucketCount;++b){right.count+=buckets[b].count;right.bounds.Include(buckets[b].bounds);}
                    if(!left.count||!right.count) continue;
                    const float cost=1.0f+(BucketCost(left)+BucketCost(right))/parent_area;
                    if(cost<best_cost){best_cost=cost;best_axis=axis;best_split=static_cast<int>(split);}
                }
            }
        }
        std::size_t mid=begin;
        if(best_axis>=0&&best_cost<float(count)) {
            const float cmin=Component(centroids.min,best_axis);
            const float extent=Component(centroids.max-centroids.min,best_axis);
            auto pivot=[&](std::size_t primitive){
                const float c=Component(Centroid(triangles_[primitive]),best_axis);
                const std::size_t b=std::min(kBucketCount-1,static_cast<std::size_t>((c-cmin)/extent*kBucketCount));
                return static_cast<int>(b)<=best_split;
            };
            auto it=std::stable_partition(order_.begin()+static_cast<std::ptrdiff_t>(begin),order_.begin()+static_cast<std::ptrdiff_t>(end),
                [&](std::size_t p){return pivot(p);});
            mid=static_cast<std::size_t>(it-order_.begin());
        }
        if(mid==begin||mid==end) {
            int axis=0;
            Vec3 e=centroids.max-centroids.min;
            if(e.y>e.x&&e.y>=e.z) axis=1; else if(e.z>e.x&&e.z>e.y) axis=2;
            mid=begin+count/2;
            std::nth_element(order_.begin()+static_cast<std::ptrdiff_t>(begin),order_.begin()+static_cast<std::ptrdiff_t>(mid),
                order_.begin()+static_cast<std::ptrdiff_t>(end),[&](std::size_t a,std::size_t b){
                    return Component(Centroid(triangles_[a]),axis)<Component(Centroid(triangles_[b]),axis);
                });
        }
        const std::uint32_t left=BuildRange(begin,mid,depth+1);
        const std::uint32_t right=BuildRange(mid,end,depth+1);
        nodes_[index].bounds=bounds;nodes_[index].left=left;nodes_[index].right=right;
        return index;
    }

    std::vector<Triangle> triangles_;
    std::vector<std::size_t> order_;
    std::vector<Node> nodes_;
    BuildStats stats_;
    std::size_t leaf_size_=kDefaultLeafSize;
};

} // namespace ue::graphics::accel
