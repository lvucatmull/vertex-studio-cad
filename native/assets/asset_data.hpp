#pragma once
#include "../core/engine.hpp"
#include "../core/skinning.hpp"
namespace studio {
struct AssetData {
  std::vector<float> rest, normals, positions, posed_normals;
  std::vector<std::array<int, 4>> owners;
  std::vector<std::array<float, 4>> weights;
  std::vector<std::array<float,2>> uv;
  std::vector<unsigned> indices;
  std::vector<Joint> joints;
  std::array<float, 3> center{};
  float radius = 1;
  size_t base_vertices=0,base_indices=0,base_joint_count=0;
  Json applied_imports=Json::array(),import_ranges=Json::array();
  std::vector<std::array<float,3>> colors;
  void load(const std::string &path);
  void pose(const Document &d);
  Json probes() const;
};
Json parse_static_glb(const std::vector<unsigned char> &bytes,const std::string &name,int fps=24,bool matte_conversion=false,int clip_index=-1);
Json inspect_glb_clips(const std::vector<unsigned char>&bytes);
} // namespace studio
