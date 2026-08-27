#include "cad_kernel.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

namespace {

bool near(float actual, float expected) {
  return std::abs(actual - expected) < 1e-4F;
}

}  // namespace

int main() {
  using namespace cad::kernel;

  PartParameters parameters{};
  const BuildResult cut = ParametricPart::rebuild(parameters);
  assert(cut.valid());
  assert(cut.topology.closed);
  assert(cut.topology.feature_count == 3);
  assert(cut.topology.analytic_faces == 7);
  assert(cut.topology.analytic_edges == 14);
  assert(cut.mesh.positions.size() == cut.mesh.normals.size());
  assert(cut.mesh.indices.size() % 3 == 0);
  const float expected_volume = parameters.width * parameters.depth * parameters.height -
                                3.14159265358979323846F * parameters.hole_radius *
                                    parameters.hole_radius * parameters.height;
  assert(near(cut.topology.volume, expected_volume));

  parameters.through_hole = false;
  const BuildResult extrusion = ParametricPart::rebuild(parameters);
  assert(extrusion.valid());
  assert(extrusion.topology.feature_count == 2);
  assert(extrusion.topology.analytic_faces == 6);
  assert(extrusion.mesh.indices.size() / 3 == 12);
  assert(near(extrusion.topology.volume, parameters.width * parameters.depth * parameters.height));

  parameters.through_hole = true;
  parameters.hole_radius = parameters.depth;
  const BuildResult invalid = ParametricPart::rebuild(parameters);
  assert(!invalid.valid());
  assert(!invalid.error.empty());

  std::cout << "cad_kernel: sketch, extrusion, cylindrical cut passed\n";
}
