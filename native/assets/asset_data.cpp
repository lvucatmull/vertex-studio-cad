#define CGLTF_IMPLEMENTATION
#include "asset_data.hpp"
#include "../core/imports.hpp"
#include "cgltf.h"
#include <algorithm>
#include <limits>
namespace studio {
void AssetData::load(const std::string &path) {
  cgltf_options opts{};
  cgltf_data *raw = nullptr;
  if (cgltf_parse_file(&opts, path.c_str(), &raw) != cgltf_result_success)
    throw std::runtime_error("Cannot parse asset: " + path);
  struct Release {
    cgltf_data *p;
    ~Release() { cgltf_free(p); }
  } release{raw};
  if (cgltf_load_buffers(&opts, raw, path.c_str()) != cgltf_result_success)
    throw std::runtime_error("Cannot load asset buffers");
  *this = AssetData{};
  std::vector<cgltf_node *> nodes;
  for (size_t i = 0; i < raw->nodes_count; i++)
    for (size_t s = 0; s < raw->skins_count; s++) {
      auto &skin = raw->skins[s];
      if (std::find(skin.joints, skin.joints + skin.joints_count, raw->nodes + i) !=
          skin.joints + skin.joints_count) {
        nodes.push_back(raw->nodes + i);
        break;
      }
    }
  for (auto *node : nodes) {
    Joint j;
    j.name = node->name ? node->name : "Joint";
    cgltf_node_transform_local(node, j.bind.data());
    auto p = std::find(nodes.begin(), nodes.end(), node->parent);
    j.parent = p == nodes.end() ? -1 : int(p - nodes.begin());
    joints.push_back(j);
  }
  std::array<float, 3> lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9};
  for (size_t ni = 0; ni < raw->nodes_count; ni++) {
    auto &node = raw->nodes[ni];
    if (!node.mesh)
      continue;
    Matrix world;
    cgltf_node_transform_world(&node, world.data());
    for (size_t pi = 0; pi < node.mesh->primitives_count; pi++) {
      auto &primitive = node.mesh->primitives[pi];
      const cgltf_accessor *p = nullptr, *n = nullptr, *j = nullptr, *w = nullptr, *tex = nullptr;
      for (size_t a = 0; a < primitive.attributes_count; a++) {
        auto &at = primitive.attributes[a];
        if(at.type==cgltf_attribute_type_texcoord && at.index==0)tex=at.data;
        if (at.type == cgltf_attribute_type_position)
          p = at.data;
        if (at.type == cgltf_attribute_type_normal)
          n = at.data;
        if (at.type == cgltf_attribute_type_joints)
          j = at.data;
        if (at.type == cgltf_attribute_type_weights)
          w = at.data;
      }
      if (!p)
        continue;
      unsigned base = rest.size() / 3;
      for (size_t v = 0; v < p->count; v++) {
        std::array<float, 3> pos{}, normal{0, 1, 0};
        cgltf_accessor_read_float(p, v, pos.data(), 3);
        if (n)
          cgltf_accessor_read_float(n, v, normal.data(), 3);
        pos = point(world, pos);
        std::array<float,2> coords{pos[0]*.2f+.5f,pos[1]*.2f+.5f};
        if(tex)cgltf_accessor_read_float(tex,v,coords.data(),2);
        uv.push_back(coords);
        normal = point(world, normal, true);
        for (int a = 0; a < 3; a++) {
          rest.push_back(pos[a]);
          normals.push_back(normal[a]);
          lo[a] = std::min(lo[a], pos[a]);
          hi[a] = std::max(hi[a], pos[a]);
        }
        std::array<int, 4> owner{-1, -1, -1, -1};
        std::array<float, 4> weight{};
        if (j && w && node.skin) {
          cgltf_uint ids[4]{};
          cgltf_accessor_read_uint(j, v, ids, 4);
          cgltf_accessor_read_float(w, v, weight.data(), 4);
          for (int a = 0; a < 4; a++)
            if (ids[a] < node.skin->joints_count) {
              auto it = std::find(nodes.begin(), nodes.end(), node.skin->joints[ids[a]]);
              if (it != nodes.end())
                owner[a] = it - nodes.begin();
            }
        }
        owners.push_back(owner);
        weights.push_back(weight);
      }
      size_t count = primitive.indices ? primitive.indices->count : p->count;
      for (size_t v = 0; v < count; v++)
        indices.push_back(
            base + (primitive.indices ? cgltf_accessor_read_index(primitive.indices, v) : v));
    }
  }
  for (int a = 0; a < 3; a++)
    center[a] = (lo[a] + hi[a]) * .5f;
  radius = std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]}) * .62f;
  positions = rest;
  posed_normals = normals;
  base_vertices=owners.size();base_indices=indices.size();base_joint_count=joints.size();colors.resize(base_vertices,{145.f/255,178.f/255,195.f/255});
}
void AssetData::pose(const Document &d) {
  if(applied_imports!=d.imports){
    rest.resize(base_vertices*3);normals.resize(base_vertices*3);owners.resize(base_vertices);weights.resize(base_vertices);uv.resize(base_vertices);indices.resize(base_indices);joints.resize(base_joint_count);colors.resize(base_vertices);import_ranges=Json::array();
    for(auto &m:d.imports){
      int owner=m.value("jointOffset",int(joints.size()));auto js=imported_joints(m,owner);joints.resize(std::max(joints.size(),size_t(owner)));joints.insert(joints.end(),js.begin(),js.end());unsigned base=rest.size()/3;size_t first=indices.size()/3;
      auto p=m.at("positions").get<std::vector<float>>(),n=m.at("normals").get<std::vector<float>>();rest.insert(rest.end(),p.begin(),p.end());normals.insert(normals.end(),n.begin(),n.end());
      for(size_t i=0;i<p.size()/3;i++){if(m.contains("rig")){auto ids=m.at("owners")[i].get<std::array<int,4>>();for(auto &id:ids)if(id>=0)id+=owner;owners.push_back(ids);weights.push_back(m.at("weights")[i].get<std::array<float,4>>());}else{owners.push_back({owner,-1,-1,-1});weights.push_back({1,0,0,0});}uv.push_back({0,0});colors.push_back({1,1,1});}
      auto ix=m.at("indices").get<std::vector<unsigned>>();auto cs=m.at("colors").get<std::vector<float>>();
      for(size_t i=0;i<ix.size();i+=3){std::array<float,3> color{cs[i],cs[i+1],cs[i+2]};for(size_t k=0;k<3;k++){indices.push_back(base+ix[i+k]);colors[base+ix[i+k]]=color;}if(!import_ranges.empty()&&import_ranges.back()["color"]==Json(color)&&import_ranges.back()["lastTriangle"].get<size_t>()+1==first+i/3)import_ranges.back()["lastTriangle"]=first+i/3;else import_ranges.push_back({{"firstTriangle",first+i/3},{"lastTriangle",first+i/3},{"color",color}});}
    }
    applied_imports=d.imports;
    positions.resize(rest.size());posed_normals.resize(normals.size());
  }
  auto edited=rest;auto ns=normals;
  for(auto &[id,delta]:d.vertex_offsets){if(id<0||size_t(id)>=owners.size())throw std::runtime_error("Vertex schema mismatch");for(int a=0;a<3;a++)edited[id*3+a]+=delta[a];}
  if(!d.vertex_offsets.empty()){
    std::fill(ns.begin(),ns.end(),0.f);
    for(size_t t=0;t+2<indices.size();t+=3){auto a=indices[t],b=indices[t+1],c=indices[t+2];
      std::array<float,3> u{},v{};for(int k=0;k<3;k++){u[k]=edited[b*3+k]-edited[a*3+k];v[k]=edited[c*3+k]-edited[a*3+k];}
      std::array<float,3> n{u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]};
      for(auto id:{a,b,c})for(int k=0;k<3;k++)ns[id*3+k]+=n[k];
    }
  }
  deform_mesh(edited, ns, owners, weights, d.skin, positions, posed_normals);
}
Json AssetData::probes() const {
  Json result = Json::array();
  std::vector<bool> seen(joints.size());
  for (size_t i = 0; i < owners.size(); i++) {
    int j = owners[i][0];
    if (j < 0 || seen[j])
      continue;
    seen[j] = true;
    result.push_back({{"joint", j},
                      {"position", {positions[i * 3], positions[i * 3 + 1], positions[i * 3 + 2]}},
                      {"rest", {rest[i * 3], rest[i * 3 + 1], rest[i * 3 + 2]}}});
  }
  return result;
}
} // namespace studio
