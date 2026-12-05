#pragma once
#include "math.hpp"
#include <span>
namespace studio {
// Operates on the owning C++ arenas; no GPU, browser or JS dependency.
void deform_mesh(std::span<const float> rest, std::span<const float> normals,
                 std::span<const std::array<int, 4>> joints,
                 std::span<const std::array<float, 4>> weights, std::span<const Matrix> skin,
                 std::span<float> positions, std::span<float> output_normals);
} // namespace studio
