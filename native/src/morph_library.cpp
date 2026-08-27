#include "morph_library.hpp"

#include <algorithm>
#include <cmath>

namespace cad::morph {
namespace {

Vec3 read_vertex(ConstGeometryView view, std::size_t index) {
  const float* value = view.positions + index * view.stride_floats;
  return {value[0], value[1], value[2]};
}

void write_vertex(MutableGeometryView view, std::size_t index, Vec3 value) {
  float* destination = view.positions + index * view.stride_floats;
  destination[0] = value.x;
  destination[1] = value.y;
  destination[2] = value.z;
}

bool compatible(ConstGeometryView source, MutableGeometryView destination) {
  return source.positions != nullptr && destination.valid() &&
         source.vertex_count == destination.vertex_count && source.stride_floats >= 3;
}

float clamp01(float value) {
  return std::max(0.0F, std::min(1.0F, value));
}

Vec3 mix(Vec3 a, Vec3 b, float amount) {
  return {
      a.x + (b.x - a.x) * amount,
      a.y + (b.y - a.y) * amount,
      a.z + (b.z - a.z) * amount,
  };
}

}  // namespace

Result Library::reset(ConstGeometryView source, MutableGeometryView destination) {
  if (!compatible(source, destination)) {
    return {Error::mismatched_vertex_count, 0, "source and destination views do not match"};
  }
  for (std::size_t index = 0; index < source.vertex_count; ++index) {
    write_vertex(destination, index, read_vertex(source, index));
  }
  return {Error::none, source.vertex_count, "geometry reset"};
}

Result Library::blend_shapes(
    ConstGeometryView base,
    MutableGeometryView destination,
    std::span<const BlendTarget> targets) {
  if (!compatible(base, destination)) {
    return {Error::mismatched_vertex_count, 0, "base and destination views do not match"};
  }
  for (std::size_t index = 0; index < base.vertex_count; ++index) {
    Vec3 value = read_vertex(base, index);
    for (const BlendTarget& target : targets) {
      if (target.deltas == nullptr || target.weight == 0.0F) continue;
      const float* delta = target.deltas + index * 3;
      value.x += delta[0] * target.weight;
      value.y += delta[1] * target.weight;
      value.z += delta[2] * target.weight;
    }
    write_vertex(destination, index, value);
  }
  return {Error::none, base.vertex_count, "blend shapes applied in place"};
}

Result Library::radial_basis(
    ConstGeometryView base,
    MutableGeometryView destination,
    std::span<const RbfHandle> handles) {
  if (!compatible(base, destination)) {
    return {Error::mismatched_vertex_count, 0, "base and destination views do not match"};
  }
  for (const RbfHandle& handle : handles) {
    if (handle.radius <= 0.0F) return {Error::invalid_radius, 0, "RBF radius must be positive"};
  }

  for (std::size_t index = 0; index < base.vertex_count; ++index) {
    Vec3 value = read_vertex(base, index);
    Vec3 displacement{};
    for (const RbfHandle& handle : handles) {
      const float dx = value.x - handle.center.x;
      const float dy = value.y - handle.center.y;
      const float dz = value.z - handle.center.z;
      const float normalized_distance = (dx * dx + dy * dy + dz * dz) /
                                        (handle.radius * handle.radius);
      const float weight = std::exp(-normalized_distance * 2.0F);
      displacement.x += handle.delta.x * weight;
      displacement.y += handle.delta.y * weight;
      displacement.z += handle.delta.z * weight;
    }
    value.x += displacement.x;
    value.y += displacement.y;
    value.z += displacement.z;
    write_vertex(destination, index, value);
  }
  return {Error::none, base.vertex_count, "RBF deformation applied in place"};
}

Result Library::lattice_ffd(
    ConstGeometryView base,
    MutableGeometryView destination,
    const Lattice2x2x2& lattice) {
  if (!compatible(base, destination)) {
    return {Error::mismatched_vertex_count, 0, "base and destination views do not match"};
  }
  const Vec3 extent{
      lattice.maximum.x - lattice.minimum.x,
      lattice.maximum.y - lattice.minimum.y,
      lattice.maximum.z - lattice.minimum.z,
  };
  if (std::abs(extent.x) < 1e-6F || std::abs(extent.y) < 1e-6F || std::abs(extent.z) < 1e-6F) {
    return {Error::degenerate_lattice, 0, "FFD lattice has a zero-length axis"};
  }

  for (std::size_t index = 0; index < base.vertex_count; ++index) {
    Vec3 value = read_vertex(base, index);
    const float u = clamp01((value.x - lattice.minimum.x) / extent.x);
    const float v = clamp01((value.y - lattice.minimum.y) / extent.y);
    const float w = clamp01((value.z - lattice.minimum.z) / extent.z);

    const Vec3 c00 = mix(lattice.corner_delta[0], lattice.corner_delta[1], u);
    const Vec3 c10 = mix(lattice.corner_delta[2], lattice.corner_delta[3], u);
    const Vec3 c01 = mix(lattice.corner_delta[4], lattice.corner_delta[5], u);
    const Vec3 c11 = mix(lattice.corner_delta[6], lattice.corner_delta[7], u);
    const Vec3 c0 = mix(c00, c10, v);
    const Vec3 c1 = mix(c01, c11, v);
    const Vec3 delta = mix(c0, c1, w);
    value.x += delta.x;
    value.y += delta.y;
    value.z += delta.z;
    write_vertex(destination, index, value);
  }
  return {Error::none, base.vertex_count, "lattice FFD applied in place"};
}

Result apply_rbf_and_commit(GeometryAdapter& geometry, std::span<const RbfHandle> handles) {
  const Result result = Library::radial_basis(
      geometry.base_positions(), geometry.acquire_mutable_positions(), handles);
  if (!result) return result;
  if (!geometry.validate_and_commit()) {
    return {Error::invalid_geometry, result.changed_vertices, "CAD validation rejected the deformation"};
  }
  return result;
}

}  // namespace cad::morph
