#pragma once

#include <cstddef>
#include <span>
#include <string_view>

namespace cad::morph {

struct Vec3 {
  float x{};
  float y{};
  float z{};
};

struct MutableGeometryView {
  float* positions{};
  std::size_t vertex_count{};
  std::size_t stride_floats{3};

  [[nodiscard]] bool valid() const {
    return positions != nullptr && vertex_count > 0 && stride_floats >= 3;
  }
};

struct ConstGeometryView {
  const float* positions{};
  std::size_t vertex_count{};
  std::size_t stride_floats{3};
};

struct BlendTarget {
  const float* deltas{};
  float weight{};
};

struct RbfHandle {
  Vec3 center{};
  Vec3 delta{};
  float radius{1.0F};
};

struct Lattice2x2x2 {
  Vec3 minimum{};
  Vec3 maximum{};
  Vec3 corner_delta[8]{};
};

enum class Error {
  none,
  invalid_geometry,
  mismatched_vertex_count,
  invalid_radius,
  degenerate_lattice,
};

struct Result {
  Error error{Error::none};
  std::size_t changed_vertices{};
  std::string_view message{"ok"};

  [[nodiscard]] explicit operator bool() const { return error == Error::none; }
};

class Library final {
 public:
  static Result reset(ConstGeometryView source, MutableGeometryView destination);
  static Result blend_shapes(
      ConstGeometryView base,
      MutableGeometryView destination,
      std::span<const BlendTarget> targets);
  static Result radial_basis(
      ConstGeometryView base,
      MutableGeometryView destination,
      std::span<const RbfHandle> handles);
  static Result lattice_ffd(
      ConstGeometryView base,
      MutableGeometryView destination,
      const Lattice2x2x2& lattice);
};

class GeometryAdapter {
 public:
  virtual ~GeometryAdapter() = default;
  virtual MutableGeometryView acquire_mutable_positions() = 0;
  virtual ConstGeometryView base_positions() const = 0;
  virtual bool validate_and_commit() = 0;
};

// Mesh adapters commit the modified geometry in place; a production renderer
// can translate the algorithm's affected region into GPU dirty ranges. A future
// OCCT adapter can expose BSpline surface poles through the same contract, then
// validate the rebuilt B-Rep before publishing a new document revision.
Result apply_rbf_and_commit(GeometryAdapter& geometry, std::span<const RbfHandle> handles);

}  // namespace cad::morph
