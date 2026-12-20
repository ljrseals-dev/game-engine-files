#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>
#include "animation/skeletal_model.hpp"
#include "core/result.hpp"

namespace ue::character {
constexpr std::size_t kMaxBones = 4096, kMaxVertices = 2000000, kMaxIndices = 6000000;
struct Bounds { core::Vec3 minimum{}, maximum{}; bool valid = false; };
struct SkinInfluence { std::array<std::uint16_t,4> joints{{0,0,0,0}}; std::array<float,4> weights{{1,0,0,0}}; };
struct Vertex { core::Vec3 position{}, normal{0,1,0}; std::array<float,2> uv{{0,0}}; SkinInfluence skin{}; };
struct Mesh { std::string id,name,materialId; std::vector<Vertex> vertices; std::vector<std::uint32_t> indices; Bounds bounds{}; };
struct Material {
 std::string id,name; std::array<float,4> baseColor{{1,1,1,1}};
 float metallic=0,roughness=1; std::string baseColorTexture,normalTexture,emissiveTexture;
 bool hasUnsupportedShaderFeatures=false;
};
struct MorphTarget { std::string id,name,meshId; std::vector<core::Vec3> positionDeltas,normalDeltas; };
struct AssetInfo {
 std::string id,name,sourceFormat,sourceSha256,licenseName,licenseUrl,attribution;
 std::string handedness="right",upAxis="Y",forwardAxis="Z"; float metersPerUnit=1.0f;
};
struct CharacterAsset {
 AssetInfo info; anim::Skeleton skeleton; std::vector<Mesh> meshes; std::vector<Material> materials; std::vector<MorphTarget> morphTargets; Bounds bounds{};
 core::Status Validate() const {
  if(info.id.empty()||info.name.empty()) return {core::ErrorCode::InvalidArgument,"character identity is required"};
  if(!std::isfinite(info.metersPerUnit)||info.metersPerUnit<=0) return {core::ErrorCode::OutOfRange,"metersPerUnit must be finite and positive"};
  if(info.handedness!="right"&&info.handedness!="left") return {core::ErrorCode::InvalidArgument,"unsupported coordinate handedness"};
  if(skeleton.Size()>kMaxBones||meshes.size()>4096||materials.size()>4096||morphTargets.size()>4096) return {core::ErrorCode::OutOfRange,"character exceeds resource limits"};
  std::set<std::string> mids,meshIds;
  for(const auto& m:materials){
   if(m.id.empty()||!mids.insert(m.id).second) return {core::ErrorCode::InvalidArgument,"material ids must be unique"};
   for(float c:m.baseColor) if(!std::isfinite(c)||c<0||c>1) return {core::ErrorCode::OutOfRange,"base color outside [0,1]"};
   if(!std::isfinite(m.metallic)||!std::isfinite(m.roughness)||m.metallic<0||m.metallic>1||m.roughness<0||m.roughness>1) return {core::ErrorCode::OutOfRange,"invalid PBR material values"};
  }
  for(const auto& m:meshes){
   if(m.id.empty()||!meshIds.insert(m.id).second) return {core::ErrorCode::InvalidArgument,"mesh ids must be unique"};
   if(m.vertices.empty()||m.vertices.size()>kMaxVertices||m.indices.empty()||m.indices.size()>kMaxIndices||m.indices.size()%3) return {core::ErrorCode::OutOfRange,"invalid mesh sizes or non-triangle index count"};
   if(!m.materialId.empty()&&!mids.count(m.materialId)) return {core::ErrorCode::NotFound,"mesh references missing material"};
   for(const auto& v:m.vertices){
    if(!core::IsFinite(v.position)||!core::IsFinite(v.normal)||!std::isfinite(v.uv[0])||!std::isfinite(v.uv[1])) return {core::ErrorCode::InvalidArgument,"non-finite vertex data"};
    float sum=0; for(std::size_t i=0;i<4;++i){float w=v.skin.weights[i];if(!std::isfinite(w)||w<0)return {core::ErrorCode::InvalidArgument,"invalid skin weight"};if(w>0&&v.skin.joints[i]>=skeleton.Size())return {core::ErrorCode::OutOfRange,"skin joint exceeds skeleton"};sum+=w;}
    if(sum>0&&std::fabs(sum-1.0f)>0.02f)return {core::ErrorCode::InvalidArgument,"skin weights must sum to one"};
   }
   for(auto i:m.indices)if(i>=m.vertices.size())return {core::ErrorCode::OutOfRange,"mesh index exceeds vertex array"};
  }
  for(const auto& morph:morphTargets){
   auto it=std::find_if(meshes.begin(),meshes.end(),[&](const Mesh& m){return m.id==morph.meshId;});
   if(morph.id.empty()||it==meshes.end())return {core::ErrorCode::NotFound,"morph target references missing mesh"};
   if(morph.positionDeltas.size()!=it->vertices.size()||(!morph.normalDeltas.empty()&&morph.normalDeltas.size()!=it->vertices.size()))return {core::ErrorCode::InvalidArgument,"morph deltas must match vertex count"};
   for(const auto& v:morph.positionDeltas)if(!core::IsFinite(v))return {core::ErrorCode::InvalidArgument,"non-finite morph position delta"};
   for(const auto& v:morph.normalDeltas)if(!core::IsFinite(v))return {core::ErrorCode::InvalidArgument,"non-finite morph normal delta"};
  }
  return core::Status::Ok();
 }
};
} // namespace ue::character
