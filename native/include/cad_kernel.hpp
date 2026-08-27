#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cad::kernel {

struct PartParameters {
  float width{3.6F};
  float depth{2.6F};
  float height{0.9F};
  float hole_radius{0.52F};
  int radial_segments{48};
  bool through_hole{true};
};

struct TriangleMesh {
  std::vector<float> positions;
  std::vector<float> normals;
  std::vector<std::uint32_t> indices;
};

struct TopologySummary {
  std::size_t sketch_edges{};
  std::size_t analytic_faces{};
  std::size_t analytic_edges{};
  std::size_t feature_count{};
  float volume{};
  bool closed{};
};

struct BuildResult {
  TriangleMesh mesh;
  TopologySummary topology;
  std::string error;

  [[nodiscard]] bool valid() const { return error.empty() && topology.closed; }
};

// Minimal parametric CAD vertical slice:
//   rectangle sketch -> linear extrusion -> optional cylindrical through cut.
// The result keeps an analytic topology summary and produces a render mesh in
// the same C++ runtime. It is intentionally smaller than a full OCCT B-Rep.
class ParametricPart final {
 public:
  static BuildResult rebuild(const PartParameters& parameters);
};

}  // namespace cad::kernel
