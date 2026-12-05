#pragma once
#include "../core/engine.hpp"
#include "../core/skinning.hpp"
namespace studio {
struct AssetData {
  std::vector<float> rest, normals, positions, posed_normals;
  std::vector<std::array<int, 4>> owners;
  std::vector<std::array<float, 4>> weights;
  std::vector<unsigned> indices;
  std::vector<Joint> joints;
  std::array<float, 3> center{};
  float radius = 1;
  void load(const std::string &path);
  void pose(const Document &d) {
    deform_mesh(rest, normals, owners, weights, d.skin, positions, posed_normals);
  }
  Json probes() const;
};
} // namespace studio
