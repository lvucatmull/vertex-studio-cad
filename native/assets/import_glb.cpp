#include "asset_data.hpp"
#include "../core/imports.hpp"
#include "cgltf.h"
#include <filesystem>
#include <cctype>
namespace studio {
Json parse_static_glb(const std::vector<unsigned char> &bytes,const std::string &name){
 if(bytes.empty()||bytes.size()>8*1024*1024)throw std::runtime_error("Choose a GLB file up to 8 MB");
 cgltf_options options{};cgltf_data *raw=nullptr;
 if(cgltf_parse(&options,bytes.data(),bytes.size(),&raw)!=cgltf_result_success)throw std::runtime_error("Invalid GLB file");
 struct Guard{cgltf_data *p;~Guard(){cgltf_free(p);}}guard{raw};
 if(raw->file_type!=cgltf_file_type_glb||raw->buffers_count!=1||raw->buffers[0].uri||raw->extensions_used_count)throw std::runtime_error("Only self-contained GLB 2.0 buffers without extensions are supported");
 if(raw->skins_count||raw->animations_count)throw std::runtime_error("GLB import currently supports static meshes; skins and source animations are not supported");
 if(raw->cameras_count||raw->lights_count)throw std::runtime_error("Import mesh-only GLB files; source cameras and lights are not supported");
 if(cgltf_load_buffers(&options,raw,nullptr)!=cgltf_result_success||cgltf_validate(raw)!=cgltf_result_success)throw std::runtime_error("Invalid GLB buffers or accessors");
 std::string label=std::filesystem::path(name).stem().string();for(auto &c:label)if(!std::isalnum(static_cast<unsigned char>(c))&&c!='_'&&c!='-')c='_';if(label.empty())label="Imported";if(label.size()>96)label.resize(96);
 Json result={{"name",label},{"positions",Json::array()},{"normals",Json::array()},{"indices",Json::array()},{"colors",Json::array()}};
 // Only nodes in the active scene participate; orphan meshes are not imported.
 auto active=[&](cgltf_node *node){auto scene=raw->scene?raw->scene:(raw->scenes_count?raw->scenes:nullptr);if(!scene)return false;while(node->parent)node=node->parent;for(size_t i=0;i<scene->nodes_count;i++)if(scene->nodes[i]==node)return true;return false;};
 for(size_t ni=0;ni<raw->nodes_count;ni++){
  auto &node=raw->nodes[ni];if(!node.mesh||!active(&node))continue;
  Matrix world;cgltf_node_transform_world(&node,world.data());auto inv=inverse(world);
  float determinant=world[0]*(world[5]*world[10]-world[9]*world[6])-world[4]*(world[1]*world[10]-world[9]*world[2])+world[8]*(world[1]*world[6]-world[5]*world[2]);
  for(size_t pi=0;pi<node.mesh->primitives_count;pi++){
   auto &primitive=node.mesh->primitives[pi];if(primitive.type!=cgltf_primitive_type_triangles||primitive.targets_count)throw std::runtime_error("Only triangle meshes without morph targets are supported");
   std::array<float,3> color{1,1,1};if(auto *m=primitive.material){if(m->alpha_mode!=cgltf_alpha_mode_opaque||m->pbr_metallic_roughness.base_color_texture.texture||m->normal_texture.texture||m->emissive_texture.texture||m->occlusion_texture.texture||m->pbr_metallic_roughness.metallic_roughness_texture.texture)throw std::runtime_error("Import supports opaque base-color factors; texture maps and transparency are not supported");if(m->has_pbr_metallic_roughness&&(m->pbr_metallic_roughness.metallic_factor!=0||m->pbr_metallic_roughness.roughness_factor!=1))throw std::runtime_error("Import supports matte diffuse materials (metallic 0, roughness 1)");for(int a=0;a<3;a++){if(m->emissive_factor[a]!=0)throw std::runtime_error("Emissive materials are not supported");color[a]=m->pbr_metallic_roughness.base_color_factor[a];}}
   const cgltf_accessor *positions=nullptr,*normals=nullptr;for(size_t a=0;a<primitive.attributes_count;a++){auto &at=primitive.attributes[a];if(at.type==cgltf_attribute_type_color||at.type==cgltf_attribute_type_joints||at.type==cgltf_attribute_type_weights)throw std::runtime_error("Vertex colors and skin attributes are not supported");if(at.type==cgltf_attribute_type_position)positions=at.data;if(at.type==cgltf_attribute_type_normal)normals=at.data;}
   if(!positions||positions->type!=cgltf_type_vec3||(normals&&normals->count!=positions->count))throw std::runtime_error("Invalid GLB positions or normals");
   size_t count=primitive.indices?primitive.indices->count:positions->count;if(!count||count%3)throw std::runtime_error("Incomplete GLB triangles");
   // Expand triangles so each primitive retains its own material and flat normals
   // when normals are absent. Authored normals use the inverse transpose.
   if(result["positions"].size()/3+count>65536)throw std::runtime_error("Import limit: 65536 expanded vertices");
   for(size_t i=0;i<count;i+=3){
    std::array<std::array<float,3>,3> p{},n{};
    for(int k=0;k<3;k++){size_t id=primitive.indices?cgltf_accessor_read_index(primitive.indices,i+k):i+k;if(id>=positions->count)throw std::runtime_error("GLB index out of range");if(!cgltf_accessor_read_float(positions,id,p[k].data(),3))throw std::runtime_error("Invalid GLB position accessor");p[k]=point(world,p[k]);if(normals){std::array<float,3> v{};if(!cgltf_accessor_read_float(normals,id,v.data(),3))throw std::runtime_error("Invalid GLB normal accessor");for(int a=0;a<3;a++)n[k][a]=inv[a*4]*v[0]+inv[a*4+1]*v[1]+inv[a*4+2]*v[2];}}
    if(!normals){std::array<float,3> u{},v{};for(int a=0;a<3;a++){u[a]=p[1][a]-p[0][a];v[a]=p[2][a]-p[0][a];}n[0]={u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]};n[1]=n[2]=n[0];}
    if(determinant<0){std::swap(p[1],p[2]);std::swap(n[1],n[2]);if(!normals)for(auto &v:n)for(float &a:v)a=-a;}
    for(int k=0;k<3;k++){float len=std::sqrt(n[k][0]*n[k][0]+n[k][1]*n[k][1]+n[k][2]*n[k][2]);if(len<1e-8)throw std::runtime_error("Degenerate GLB triangle or normal");result["indices"].push_back(result["positions"].size()/3);for(int a=0;a<3;a++){result["positions"].push_back(p[k][a]);result["normals"].push_back(n[k][a]/len);}}
    for(float c:color)result["colors"].push_back(c);
   }
  }
 }
 std::array<float,3> lo{1e9,1e9,1e9},hi{-1e9,-1e9,-1e9};for(size_t i=0;i<result["positions"].size();i++){float v=result["positions"][i];lo[i%3]=std::min(lo[i%3],v);hi[i%3]=std::max(hi[i%3],v);}std::array<float,3> pivot;for(int a=0;a<3;a++)pivot[a]=(lo[a]+hi[a])*.5f;result["pivot"]=pivot;
 validate_imports(Json::array({result}),{});return result;
}
}
