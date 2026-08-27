#include "morph_library.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <iostream>
#include <span>

namespace {

bool near(float actual, float expected) {
  return std::abs(actual - expected) < 1e-4F;
}

}  // namespace

int main() {
  using namespace cad::morph;
  const std::array<float, 6> base{0, 0, 0, 1, 1, 1};
  std::array<float, 6> output{};

  const std::array<float, 6> delta{1, 0, 0, 0, 2, 0};
  const BlendTarget target{delta.data(), 0.5F};
  Result result = Library::blend_shapes(
      {base.data(), 2, 3}, {output.data(), 2, 3}, std::span<const BlendTarget>(&target, 1));
  assert(result);
  assert(near(output[0], 0.5F));
  assert(near(output[4], 2.0F));

  const RbfHandle handle{{0, 0, 0}, {0, 1, 0}, 1.0F};
  result = Library::radial_basis(
      {base.data(), 2, 3}, {output.data(), 2, 3}, std::span<const RbfHandle>(&handle, 1));
  assert(result);
  assert(near(output[1], 1.0F));
  assert(output[4] > 1.0F && output[4] < 1.01F);

  Lattice2x2x2 lattice{};
  lattice.minimum = {0, 0, 0};
  lattice.maximum = {1, 1, 1};
  lattice.corner_delta[7] = {0, 1, 0};
  result = Library::lattice_ffd({base.data(), 2, 3}, {output.data(), 2, 3}, lattice);
  assert(result);
  assert(near(output[1], 0.0F));
  assert(near(output[4], 2.0F));

  result = Library::reset({base.data(), 2, 3}, {output.data(), 2, 3});
  assert(result);
  assert(output == base);

  std::cout << "morph_library: blend, RBF, FFD, reset passed\n";
}
