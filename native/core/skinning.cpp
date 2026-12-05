#include "skinning.hpp"
#include <vector>
namespace studio {
void deform_mesh(std::span<const float> rest, std::span<const float> normals,
                 std::span<const std::array<int, 4>> joints,
                 std::span<const std::array<float, 4>> weights, std::span<const Matrix> skin,
                 std::span<float> positions, std::span<float> output_normals) {
  if (rest.size() != normals.size() || rest.size() != positions.size() ||
      rest.size() != output_normals.size() || rest.size() != joints.size() * 3 ||
      joints.size() != weights.size())
    throw std::runtime_error("Invalid mesh arena sizes");
  std::vector<Matrix> normal_matrices;
  for (auto &m : skin)
    normal_matrices.push_back(inverse(m));
  for (size_t i = 0; i < joints.size(); i++) {
    std::array<float, 3> p{rest[i * 3], rest[i * 3 + 1], rest[i * 3 + 2]},
        n{normals[i * 3], normals[i * 3 + 1], normals[i * 3 + 2]}, v{}, vn{};
    float total = 0;
    for (int k = 0; k < 4; k++) {
      int owner = joints[i][k];
      float w = weights[i][k];
      if (owner < 0 || w == 0)
        continue;
      if (owner >= int(skin.size()))
        throw std::runtime_error("Invalid skin joint");
      total += w;
      auto q = point(skin[owner], p);
      const auto &m = normal_matrices[owner];
      std::array<float, 3> qn{m[0] * n[0] + m[1] * n[1] + m[2] * n[2],
                              m[4] * n[0] + m[5] * n[1] + m[6] * n[2],
                              m[8] * n[0] + m[9] * n[1] + m[10] * n[2]};
      for (int a = 0; a < 3; a++) {
        v[a] += q[a] * w;
        vn[a] += qn[a] * w;
      }
    }
    if (total == 0) {
      v = p;
      vn = n;
    }
    float length = std::max(std::hypot(vn[0], vn[1], vn[2]), 1e-8f);
    for (int a = 0; a < 3; a++) {
      positions[i * 3 + a] = v[a];
      output_normals[i * 3 + a] = vn[a] / length;
    }
  }
}
} // namespace studio
