#pragma once
#include "document.hpp"
#include <span>
namespace studio {
struct GlbMesh {
  std::span<const float> positions, normals;
  std::span<const unsigned> indices;
  std::span<const std::array<int,4>> owners;
  std::span<const std::array<float,4>> weights;
  std::span<const std::array<float,3>> colors;
};
// Pure, synchronous snapshot export. Does not modify authored state or playback.
std::vector<unsigned char> export_glb(Document document, const GlbMesh &mesh);
}
