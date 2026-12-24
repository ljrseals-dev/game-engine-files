#pragma once
// Deterministic CPU 3D triangle rasterizer. Homogeneous six-plane clipping, perspective-correct
// attributes, depth buffering, linear-light texture sampling and Lambert lighting.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>
#include "core/math.hpp"
#include "core/result.hpp"
#include "graphics/framebuffer.hpp"
#include "graphics/materials.hpp"

namespace ue::graphics {

namespace three_d {

using Vec2 = core::Vec2;
using Vec3 = core::Vec3;

struct Vec4 {
    float x = 0, y = 0, z = 0, w = 0;
};

inline bool Finite(Vec2 v) { return std::isfinite(v.x) && std::isfinite(v.y); }
inline bool Finite(Vec3 v) { return core::IsFinite(v); }
inline bool Finite(Vec4 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) && std::isfinite(v.w); }
inline Vec3 Hadamard(Vec3 a, Vec3 b) { return {a.x*b.x, a.y*b.y, a.z*b.z}; }
inline Vec3 ClampNonNegative(Vec3 v) { return {std::max(0.0f,v.x),std::max(0.0f,v.y),std::max(0.0f,v.z)}; }

struct Mat4 {
    // Column-major storage, column-vector multiplication: result = M * v.
    std::array<float,16> m{{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}};
    float& At(int row,int col) { return m[(size_t)col*4+(size_t)row]; }
    float At(int row,int col) const { return m[(size_t)col*4+(size_t)row]; }
    static Mat4 Identity() { return Mat4{}; }
    bool Valid() const { for(float v:m) if(!std::isfinite(v)) return false; return true; }
    Vec4 Transform(Vec4 v) const {
        return {
            At(0,0)*v.x+At(0,1)*v.y+At(0,2)*v.z+At(0,3)*v.w,
            At(1,0)*v.x+At(1,1)*v.y+At(1,2)*v.z+At(1,3)*v.w,
            At(2,0)*v.x+At(2,1)*v.y+At(2,2)*v.z+At(2,3)*v.w,
            At(3,0)*v.x+At(3,1)*v.y+At(3,2)*v.z+At(3,3)*v.w
        };
    }
    Mat4 operator*(const Mat4& b) const {
        Mat4 r; r.m.fill(0.0f);
        for(int row=0;row<4;++row) for(int col=0;col<4;++col)
            for(int k=0;k<4;++k) r.At(row,col)+=At(row,k)*b.At(k,col);
        return r;
    }
    static core::Result<Mat4> Perspective(float verticalFovRadians,float aspect,float nearPlane,float farPlane) {
        if(!std::isfinite(verticalFovRadians)||!std::isfinite(aspect)||!std::isfinite(nearPlane)||!std::isfinite(farPlane)||
           !(verticalFovRadians>0.0f&&verticalFovRadians<core::kPi)||!(aspect>0.0f)||!(nearPlane>0.0f)||!(farPlane>nearPlane))
            return core::Result<Mat4>(core::ErrorCode::InvalidArgument,"invalid perspective projection parameters");
        const float f=1.0f/std::tan(verticalFovRadians*0.5f);
        if(!std::isfinite(f)||!(f>0.0f)) return core::Result<Mat4>(core::ErrorCode::InvalidArgument,"invalid perspective field of view");
        Mat4 r; r.m.fill(0.0f);
        r.At(0,0)=f/aspect; r.At(1,1)=f;
        r.At(2,2)=(farPlane+nearPlane)/(nearPlane-farPlane);
        r.At(2,3)=(2.0f*farPlane*nearPlane)/(nearPlane-farPlane);
        r.At(3,2)=-1.0f;
        return r;
    }
    static core::Result<Mat4> LookAt(Vec3 eye,Vec3 target,Vec3 up) {
        if(!Finite(eye)||!Finite(target)||!Finite(up))
            return core::Result<Mat4>(core::ErrorCode::InvalidArgument,"look-at vectors must be finite");
        const Vec3 forward=(target-eye).Normalized();
        const Vec3 side=forward.Cross(up).Normalized();
        if(forward.LengthSq()<1e-10f||side.LengthSq()<1e-10f)
            return core::Result<Mat4>(core::ErrorCode::InvalidArgument,"look-at direction and up vector must not be parallel or zero");
        const Vec3 correctedUp=side.Cross(forward);
        Mat4 r; r.m.fill(0.0f);
        r.At(0,0)=side.x; r.At(0,1)=side.y; r.At(0,2)=side.z; r.At(0,3)=-side.Dot(eye);
        r.At(1,0)=correctedUp.x; r.At(1,1)=correctedUp.y; r.At(1,2)=correctedUp.z; r.At(1,3)=-correctedUp.Dot(eye);
        r.At(2,0)=-forward.x; r.At(2,1)=-forward.y; r.At(2,2)=-forward.z; r.At(2,3)=forward.Dot(eye);
        r.At(3,3)=1.0f;
        return r;
    }
};

struct Camera3D {
    Mat4 view;
    Mat4 projection;
    Viewport viewport;
    bool Valid() const { return view.Valid()&&projection.Valid()&&viewport.Valid(); }
    static core::Result<Camera3D> Create(Vec3 eye,Vec3 target,Vec3 up,float fovRadians,float aspect,
                                          float nearPlane,float farPlane,Viewport viewport) {
        if(!viewport.Valid()) return core::Result<Camera3D>(core::ErrorCode::InvalidArgument,"camera viewport must be valid");
        auto v=Mat4::LookAt(eye,target,up); if(!v) return v.status();
        auto p=Mat4::Perspective(fovRadians,aspect,nearPlane,farPlane); if(!p) return p.status();
        Camera3D c; c.view=v.value(); c.projection=p.value(); c.viewport=viewport; return c;
    }
};

struct Texture2D {
    int width=0,height=0;
    std::vector<float> rgba;
    bool Valid() const { return width>0&&height>0&&rgba.size()==(size_t)width*(size_t)height*4; }
    static core::Result<Texture2D> Create(int w,int h,const std::vector<float>& pixels) {
        if(w<1||h<1||w>4096||h>4096||(uint64_t)w*(uint64_t)h>=(1ull<<24)||pixels.size()!=(size_t)w*(size_t)h*4)
            return core::Result<Texture2D>(core::ErrorCode::InvalidArgument,"texture dimensions or RGBA storage are invalid");
        for(size_t i=0;i<pixels.size();i+=4)
            if(!std::isfinite(pixels[i])||!std::isfinite(pixels[i+1])||!std::isfinite(pixels[i+2])||
               !std::isfinite(pixels[i+3])||pixels[i]<0||pixels[i+1]<0||pixels[i+2]<0||pixels[i+3]<0||pixels[i+3]>1)
                return core::Result<Texture2D>(core::ErrorCode::InvalidArgument,"texture contains invalid linear RGBA values");
        Texture2D t; t.width=w; t.height=h; t.rgba=pixels; return t;
    }
    bool SetPixel(int x,int y,Vec4 c) {
        if(!Valid()||x<0||y<0||x>=width||y>=height||!Finite(c)||c.x<0||c.y<0||c.z<0||c.w<0||c.w>1) return false;
        const size_t i=((size_t)y*(size_t)width+(size_t)x)*4;
        rgba[i]=c.x; rgba[i+1]=c.y; rgba[i+2]=c.z; rgba[i+3]=c.w; return true;
    }
    // UV origin is bottom-left. Repeat wraps; otherwise coordinates clamp to [0,1].
    Vec4 Sample(Vec2 uv,bool repeat=true,bool bilinear=false) const {
        if(!Valid()||!Finite(uv)) return {1,1,1,1};
        auto coord=[&](float v){ return repeat ? v-std::floor(v) : std::min(1.0f,std::max(0.0f,v)); };
        const float u=coord(uv.x),v=coord(uv.y);
        const float fx=u*(float)(width-1), fy=(1.0f-v)*(float)(height-1);
        auto at=[&](int x,int y)->Vec4 { size_t i=((size_t)y*(size_t)width+(size_t)x)*4; return {rgba[i],rgba[i+1],rgba[i+2],rgba[i+3]}; };
        if(!bilinear) return at((int)std::floor(fx+0.5f),(int)std::floor(fy+0.5f));
        const int x0=(int)std::floor(fx),y0=(int)std::floor(fy),x1=std::min(x0+1,width-1),y1=std::min(y0+1,height-1);
        const float tx=fx-(float)x0,ty=fy-(float)y0;
        const Vec4 a=at(x0,y0),b=at(x1,y0),c=at(x0,y1),d=at(x1,y1);
        auto lerp=[](float x,float y,float t){return x+(y-x)*t;};
        auto channel=[&](float aa,float bb,float cc,float dd){return lerp(lerp(aa,bb,tx),lerp(cc,dd,tx),ty);};
        return {channel(a.x,b.x,c.x,d.x),channel(a.y,b.y,c.y,d.y),channel(a.z,b.z,c.z,d.z),channel(a.w,b.w,c.w,d.w)};
    }
};

struct Vertex3D {
    Vec3 position;
    Vec3 normal{0,0,1};
    Vec2 uv;
    Vec3 color{1,1,1};
    bool Valid() const { return Finite(position)&&Finite(normal)&&Finite(uv)&&Finite(color)&&color.x>=0&&color.y>=0&&color.z>=0; }
};

struct Mesh3D {
    std::vector<Vertex3D> vertices;
    std::vector<uint32_t> indices;
    bool Valid() const {
        if(vertices.empty()||indices.empty()||indices.size()%3!=0) return false;
        for(const auto& v:vertices) if(!v.Valid()) return false;
        for(uint32_t i:indices) if(i>=vertices.size()) return false;
        return true;
    }
};

struct Material3D {
    Vec3 baseColor{1,1,1};
    Vec3 ambientColor{0.12f,0.12f,0.12f};
    Vec3 lightColor{1,1,1};
    Vec3 lightDirection{0,0,1}; // direction from surface toward the light
    float diffuseStrength=0.88f;
    float intensity=1.0f;
    float alpha=1.0f;
    BlendMode blend=BlendMode::Opaque;
    bool depthTest=true,depthWrite=true;
    bool doubleSided=false;
    bool textureRepeat=true,bilinearTexture=false;
    const Texture2D* texture=nullptr;
    bool Valid() const {
        auto nonnegative=[](Vec3 v){return Finite(v)&&v.x>=0&&v.y>=0&&v.z>=0;};
        const float lightLengthSq=lightDirection.LengthSq();
        const bool blendValid=blend==BlendMode::Opaque||blend==BlendMode::Alpha||blend==BlendMode::Additive;
        return nonnegative(baseColor)&&nonnegative(ambientColor)&&nonnegative(lightColor)&&Finite(lightDirection)&&
               std::isfinite(lightLengthSq)&&lightLengthSq>1e-10f&&blendValid&&std::isfinite(diffuseStrength)&&diffuseStrength>=0&&
               std::isfinite(intensity)&&intensity>=0&&std::isfinite(alpha)&&alpha>=0&&alpha<=1&&
               (!texture||texture->Valid());
    }
};

struct RenderStats3D {
    size_t inputTriangles=0,clippedTriangles=0,rasterizedTriangles=0,culledTriangles=0,shadedFragments=0,rejectedTriangles=0;
};

// Converts affine screen-space barycentrics into perspective-correct weights.
// Exposed so the interpolation contract can be tested independently of pixel coverage.
inline bool PerspectiveWeights(float b0,float b1,float b2,float invW0,float invW1,float invW2,float out[3]) {
    if(!out||!std::isfinite(b0)||!std::isfinite(b1)||!std::isfinite(b2)||
       !std::isfinite(invW0)||!std::isfinite(invW1)||!std::isfinite(invW2)||
       invW0<=0||invW1<=0||invW2<=0) return false;
    const float d=b0*invW0+b1*invW1+b2*invW2;
    if(!std::isfinite(d)||d<=1e-12f) return false;
    out[0]=b0*invW0/d; out[1]=b1*invW1/d; out[2]=b2*invW2/d;
    return std::isfinite(out[0])&&std::isfinite(out[1])&&std::isfinite(out[2]);
}

class SoftwareRenderer3D {
public:
    explicit SoftwareRenderer3D(Framebuffer& target):target_(target){}
    core::Result<RenderStats3D> DrawMesh(const Mesh3D& mesh,const Mat4& model,const Camera3D& camera,
                                         const Material3D& material) const {
        if(!target_.Valid()) return core::Result<RenderStats3D>(core::ErrorCode::InvalidState,"3D renderer target is empty");
        if(!mesh.Valid()) return core::Result<RenderStats3D>(core::ErrorCode::InvalidArgument,"mesh indices or vertex data are invalid");
        if(!model.Valid()||!camera.Valid()||!material.Valid())
            return core::Result<RenderStats3D>(core::ErrorCode::InvalidArgument,"model, camera or material is invalid");
        const IRect clip=camera.viewport.ClipTo(target_.Width(),target_.Height());
        if(clip.Empty()) return core::Result<RenderStats3D>(core::ErrorCode::OutOfRange,"camera viewport does not intersect the framebuffer");
        float normalMatrix[9];
        if(!BuildNormalMatrix(model,normalMatrix))
            return core::Result<RenderStats3D>(core::ErrorCode::InvalidArgument,"model transform has a singular or non-finite normal matrix");
        const Mat4 viewProjection=camera.projection*camera.view;
        RenderStats3D stats;
        // Most triangles are wholly inside the frustum. Avoid heap allocation and six polygon
        // clipping passes for that common case; reuse bounded-capacity scratch buffers otherwise.
        std::vector<ClipVertex> polygonA,polygonB;
        polygonA.reserve(12); polygonB.reserve(12);
        for(size_t tri=0;tri<mesh.indices.size();tri+=3) {
            ++stats.inputTriangles;
            std::array<ClipVertex,3> input;
            bool valid=true;
            for(int k=0;k<3;++k) {
                const Vertex3D& src=mesh.vertices[mesh.indices[tri+(size_t)k]];
                Vec4 wp=model.Transform({src.position.x,src.position.y,src.position.z,1});
                if(!Finite(wp)||std::fabs(wp.w)<1e-8f) { valid=false; break; }
                Vec3 world{wp.x/wp.w,wp.y/wp.w,wp.z/wp.w};
                Vec3 normal=TransformNormal(normalMatrix,src.normal).Normalized();
                Vec4 clipPos=viewProjection.Transform({world.x,world.y,world.z,1});
                if(!Finite(world)||!Finite(normal)||!Finite(clipPos)) { valid=false; break; }
                input[(size_t)k]={clipPos,world,normal,src.uv,src.color};
            }
            if(!valid) { ++stats.rejectedTriangles; continue; }
            bool needsClip=false;
            for(int plane=0;plane<6&&!needsClip;++plane)
                for(const auto& v:input) if(PlaneDistance(v.clip,plane)<0.0f) { needsClip=true; break; }
            if(!needsClip) {
                RasterVertex a,b,c;
                if(ToRaster(input[0],camera.viewport,a)&&ToRaster(input[1],camera.viewport,b)&&ToRaster(input[2],camera.viewport,c)&&
                   Rasterize(a,b,c,clip,material,stats)) ++stats.rasterizedTriangles;
                else ++stats.culledTriangles;
                continue;
            }
            ++stats.clippedTriangles;
            polygonA.assign(input.begin(),input.end());
            for(int plane=0;plane<6&&!polygonA.empty();++plane) {
                ClipPolygon(polygonA,plane,polygonB);
                polygonA.swap(polygonB);
                polygonB.clear();
            }
            if(polygonA.size()<3) { ++stats.culledTriangles; continue; }
            for(size_t i=1;i+1<polygonA.size();++i) {
                RasterVertex a,b,c;
                if(!ToRaster(polygonA[0],camera.viewport,a)||!ToRaster(polygonA[i],camera.viewport,b)||!ToRaster(polygonA[i+1],camera.viewport,c)) {
                    ++stats.rejectedTriangles; continue;
                }
                if(Rasterize(a,b,c,clip,material,stats)) ++stats.rasterizedTriangles;
                else ++stats.culledTriangles;
            }
        }
        return stats;
    }
private:
    struct ClipVertex { Vec4 clip; Vec3 world,normal; Vec2 uv; Vec3 color; };
    struct RasterVertex { float x=0,y=0,invW=0,ndcZ=0; Vec3 world,normal,color; Vec2 uv; };
    Framebuffer& target_;

    static bool BuildNormalMatrix(const Mat4& m,float out[9]) {
        const float a=m.At(0,0),b=m.At(0,1),c=m.At(0,2);
        const float d=m.At(1,0),e=m.At(1,1),f=m.At(1,2);
        const float g=m.At(2,0),h=m.At(2,1),i=m.At(2,2);
        const float c00=e*i-f*h,c01=f*g-d*i,c02=d*h-e*g;
        const float c10=c*h-b*i,c11=a*i-c*g,c12=b*g-a*h;
        const float c20=b*f-c*e,c21=c*d-a*f,c22=a*e-b*d;
        const float det=a*c00+b*c01+c*c02;
        if(!std::isfinite(det)||std::fabs(det)<1e-10f) return false;
        const float inv=1.0f/det;
        const float values[9]={c00*inv,c01*inv,c02*inv,c10*inv,c11*inv,c12*inv,c20*inv,c21*inv,c22*inv};
        for(int n=0;n<9;++n) { if(!std::isfinite(values[n])) return false; out[n]=values[n]; }
        return true;
    }
    static Vec3 TransformNormal(const float n[9],Vec3 v) {
        return {n[0]*v.x+n[1]*v.y+n[2]*v.z,n[3]*v.x+n[4]*v.y+n[5]*v.z,n[6]*v.x+n[7]*v.y+n[8]*v.z};
    }
    static float PlaneDistance(const Vec4& p,int plane) {
        switch(plane) {
            case 0:return p.x+p.w; case 1:return p.w-p.x;
            case 2:return p.y+p.w; case 3:return p.w-p.y;
            case 4:return p.z+p.w; default:return p.w-p.z;
        }
    }
    static ClipVertex Lerp(const ClipVertex& a,const ClipVertex& b,float t) {
        auto f=[&](float x,float y){return x+(y-x)*t;};
        return {{f(a.clip.x,b.clip.x),f(a.clip.y,b.clip.y),f(a.clip.z,b.clip.z),f(a.clip.w,b.clip.w)},
                a.world+(b.world-a.world)*t,a.normal+(b.normal-a.normal)*t,
                a.uv+(b.uv-a.uv)*t,a.color+(b.color-a.color)*t};
    }
    static void ClipPolygon(const std::vector<ClipVertex>& input,int plane,std::vector<ClipVertex>& out) {
        out.clear();
        if(input.empty()) return;
        if(out.capacity()<input.size()+1) out.reserve(input.size()+1);
        for(size_t i=0;i<input.size();++i) {
            const ClipVertex& a=input[i]; const ClipVertex& b=input[(i+1)%input.size()];
            const float da=PlaneDistance(a.clip,plane),db=PlaneDistance(b.clip,plane);
            const bool ia=da>=0.0f,ib=db>=0.0f;
            if(ia&&ib) out.push_back(b);
            else if(ia&&!ib) { const float den=da-db; if(std::fabs(den)>1e-20f) out.push_back(Lerp(a,b,da/den)); }
            else if(!ia&&ib) { const float den=da-db; if(std::fabs(den)>1e-20f) out.push_back(Lerp(a,b,da/den)); out.push_back(b); }
        }
    }
    static bool ToRaster(const ClipVertex& v,const Viewport& vp,RasterVertex& out) {
        if(!Finite(v.clip)||v.clip.w<=1e-8f) return false;
        const float iw=1.0f/v.clip.w,nx=v.clip.x*iw,ny=v.clip.y*iw,nz=v.clip.z*iw;
        if(!std::isfinite(nx)||!std::isfinite(ny)||!std::isfinite(nz)) return false;
        out.x=(float)vp.x+(nx*0.5f+0.5f)*(float)vp.w;
        out.y=(float)vp.y+(1.0f-(ny*0.5f+0.5f))*(float)vp.h;
        out.invW=iw; out.ndcZ=nz; out.world=v.world; out.normal=v.normal; out.uv=v.uv; out.color=v.color;
        return std::isfinite(out.x)&&std::isfinite(out.y);
    }
    static float Edge(const RasterVertex& a,const RasterVertex& b,float x,float y) {
        return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
    }
    bool Rasterize(RasterVertex a,RasterVertex b,RasterVertex c,const IRect& clip,
                   const Material3D& material,RenderStats3D& stats) const {
        float area=Edge(a,b,c.x,c.y);
        if(!std::isfinite(area)||std::fabs(area)<1e-8f) return false;
        // CCW in NDC appears clockwise after the viewport's Y flip (negative screen-space area).
        if(!material.doubleSided&&area>=0.0f) return false;
        if(area<0.0f) { std::swap(b,c); area=-area; }
        const float minX=std::min(a.x,std::min(b.x,c.x)),maxX=std::max(a.x,std::max(b.x,c.x));
        const float minY=std::min(a.y,std::min(b.y,c.y)),maxY=std::max(a.y,std::max(b.y,c.y));
        const int x0=std::max(clip.x0,(int)std::floor(minX)),x1=std::min(clip.x1-1,(int)std::ceil(maxX)-1);
        const int y0=std::max(clip.y0,(int)std::floor(minY)),y1=std::min(clip.y1-1,(int)std::ceil(maxY)-1);
        if(x1<x0||y1<y0) return false;
        const Vec3 light=material.lightDirection.Normalized();
        bool wrote=false;
        for(int y=y0;y<=y1;++y) for(int x=x0;x<=x1;++x) {
            const float px=(float)x+0.5f,py=(float)y+0.5f;
            const float e0=Edge(b,c,px,py),e1=Edge(c,a,px,py),e2=Edge(a,b,px,py);
            if(e0<-1e-6f||e1<-1e-6f||e2<-1e-6f) continue;
            const float l0=e0/area,l1=e1/area,l2=e2/area;
            float w[3];
            if(!PerspectiveWeights(l0,l1,l2,a.invW,b.invW,c.invW,w)) continue;
            const float ndcZ=l0*a.ndcZ+l1*b.ndcZ+l2*c.ndcZ;
            const float depth=std::min(1.0f,std::max(0.0f,ndcZ*0.5f+0.5f));
            Vec3 world=a.world*w[0]+b.world*w[1]+c.world*w[2];
            Vec3 normal=(a.normal*w[0]+b.normal*w[1]+c.normal*w[2]).Normalized();
            if(normal.LengthSq()<1e-10f) normal=(b.world-a.world).Cross(c.world-a.world).Normalized();
            const Vec2 uv=a.uv*w[0]+b.uv*w[1]+c.uv*w[2];
            const Vec3 vertexColor=a.color*w[0]+b.color*w[1]+c.color*w[2];
            const Vec4 tex=material.texture?material.texture->Sample(uv,material.textureRepeat,material.bilinearTexture):Vec4{1,1,1,1};
            const float lambert=std::max(0.0f,normal.Dot(light));
            const Vec3 illumination=material.ambientColor+material.lightColor*(material.diffuseStrength*lambert);
            Vec3 rgb=Hadamard(Hadamard(Hadamard(material.baseColor,vertexColor),{tex.x,tex.y,tex.z}),illumination);
            rgb=ClampNonNegative(rgb);
            Material fragment;
            fragment.r=rgb.x; fragment.g=rgb.y; fragment.b=rgb.z; fragment.intensity=material.intensity;
            fragment.alpha=material.alpha*tex.w; fragment.blend=material.blend;
            fragment.depthTest=material.depthTest; fragment.depthWrite=material.depthWrite;
            if(!Finite(rgb)||rgb.x<0||rgb.y<0||rgb.z<0||!std::isfinite(fragment.alpha)) continue;
            if(target_.WriteFragmentUnchecked(x,y,depth,fragment)) { ++stats.shadedFragments; wrote=true; }
            (void)world; // world position remains perspective-correct and available for future view-dependent shading.
        }
        return wrote;
    }
};

} // namespace three_d
} // namespace ue::graphics
