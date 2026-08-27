#include "cad_kernel.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cad::kernel {
namespace {

struct Vec3 {
  float x{};
  float y{};
  float z{};
};

Vec3 subtract(Vec3 a, Vec3 b) {
  return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3 cross(Vec3 a, Vec3 b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

Vec3 normalize(Vec3 value) {
  const float length = std::sqrt(value.x * value.x + value.y * value.y + value.z * value.z);
  if (length < 1e-7F) return {0, 1, 0};
  return {value.x / length, value.y / length, value.z / length};
}

std::uint32_t append_vertex(TriangleMesh& mesh, Vec3 position, Vec3 normal) {
  const std::uint32_t index = static_cast<std::uint32_t>(mesh.positions.size() / 3);
  mesh.positions.insert(mesh.positions.end(), {position.x, position.y, position.z});
  mesh.normals.insert(mesh.normals.end(), {normal.x, normal.y, normal.z});
  return index;
}

void add_triangle(TriangleMesh& mesh, Vec3 a, Vec3 b, Vec3 c) {
  const Vec3 normal = normalize(cross(subtract(b, a), subtract(c, a)));
  const std::uint32_t base = append_vertex(mesh, a, normal);
  append_vertex(mesh, b, normal);
  append_vertex(mesh, c, normal);
  mesh.indices.insert(mesh.indices.end(), {base, base + 1, base + 2});
}

void add_triangle(
    TriangleMesh& mesh,
    Vec3 a,
    Vec3 b,
    Vec3 c,
    Vec3 normal_a,
    Vec3 normal_b,
    Vec3 normal_c) {
  const std::uint32_t base = append_vertex(mesh, a, normal_a);
  append_vertex(mesh, b, normal_b);
  append_vertex(mesh, c, normal_c);
  mesh.indices.insert(mesh.indices.end(), {base, base + 1, base + 2});
}

void add_quad(TriangleMesh& mesh, Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
  add_triangle(mesh, a, b, c);
  add_triangle(mesh, a, c, d);
}

void build_box(TriangleMesh& mesh, float half_width, float half_depth, float bottom, float top) {
  const Vec3 p000{-half_width, bottom, -half_depth};
  const Vec3 p001{-half_width, bottom, half_depth};
  const Vec3 p010{-half_width, top, -half_depth};
  const Vec3 p011{-half_width, top, half_depth};
  const Vec3 p100{half_width, bottom, -half_depth};
  const Vec3 p101{half_width, bottom, half_depth};
  const Vec3 p110{half_width, top, -half_depth};
  const Vec3 p111{half_width, top, half_depth};

  add_quad(mesh, p010, p110, p111, p011);  // top
  add_quad(mesh, p000, p001, p101, p100);  // bottom
  add_quad(mesh, p100, p101, p111, p110);  // +X
  add_quad(mesh, p000, p010, p011, p001);  // -X
  add_quad(mesh, p001, p011, p111, p101);  // +Z
  add_quad(mesh, p000, p100, p110, p010);  // -Z
}

std::vector<float> boundary_angles(int radial_segments, float half_width, float half_depth) {
  std::vector<float> angles;
  angles.reserve(static_cast<std::size_t>(radial_segments) + 4);
  const float two_pi = std::numbers::pi_v<float> * 2.0F;
  for (int index = 0; index < radial_segments; ++index) {
    angles.push_back(two_pi * static_cast<float>(index) / static_cast<float>(radial_segments));
  }
  const float corner = std::atan2(half_depth, half_width);
  angles.insert(angles.end(), {
      corner,
      std::numbers::pi_v<float> - corner,
      std::numbers::pi_v<float> + corner,
      two_pi - corner,
  });
  std::sort(angles.begin(), angles.end());
  angles.erase(std::unique(angles.begin(), angles.end(), [](float a, float b) {
    return std::abs(a - b) < 1e-5F;
  }), angles.end());
  return angles;
}

Vec3 rectangle_boundary(float angle, float half_width, float half_depth, float y) {
  const float direction_x = std::cos(angle);
  const float direction_z = std::sin(angle);
  const float scale_x = std::abs(direction_x) < 1e-7F ? 1e9F : half_width / std::abs(direction_x);
  const float scale_z = std::abs(direction_z) < 1e-7F ? 1e9F : half_depth / std::abs(direction_z);
  const float scale = std::min(scale_x, scale_z);
  return {direction_x * scale, y, direction_z * scale};
}

Vec3 circle_point(float angle, float radius, float y) {
  return {std::cos(angle) * radius, y, std::sin(angle) * radius};
}

void build_box_with_through_hole(
    TriangleMesh& mesh,
    float half_width,
    float half_depth,
    float bottom,
    float top,
    float radius,
    int radial_segments) {
  const std::vector<float> angles = boundary_angles(radial_segments, half_width, half_depth);
  const float two_pi = std::numbers::pi_v<float> * 2.0F;
  for (std::size_t index = 0; index < angles.size(); ++index) {
    const float angle_a = angles[index];
    const float angle_b = index + 1 < angles.size() ? angles[index + 1] : angles.front() + two_pi;

    const Vec3 outer_top_a = rectangle_boundary(angle_a, half_width, half_depth, top);
    const Vec3 outer_top_b = rectangle_boundary(angle_b, half_width, half_depth, top);
    const Vec3 inner_top_a = circle_point(angle_a, radius, top);
    const Vec3 inner_top_b = circle_point(angle_b, radius, top);
    const Vec3 outer_bottom_a{outer_top_a.x, bottom, outer_top_a.z};
    const Vec3 outer_bottom_b{outer_top_b.x, bottom, outer_top_b.z};
    const Vec3 inner_bottom_a{inner_top_a.x, bottom, inner_top_a.z};
    const Vec3 inner_bottom_b{inner_top_b.x, bottom, inner_top_b.z};

    add_triangle(mesh, outer_top_a, inner_top_a, inner_top_b);
    add_triangle(mesh, outer_top_a, inner_top_b, outer_top_b);
    add_triangle(mesh, outer_bottom_a, inner_bottom_b, inner_bottom_a);
    add_triangle(mesh, outer_bottom_a, outer_bottom_b, inner_bottom_b);
    add_quad(mesh, outer_bottom_a, outer_top_a, outer_top_b, outer_bottom_b);

    const Vec3 inward_a{-std::cos(angle_a), 0, -std::sin(angle_a)};
    const Vec3 inward_b{-std::cos(angle_b), 0, -std::sin(angle_b)};
    add_triangle(mesh, inner_bottom_a, inner_top_b, inner_top_a, inward_a, inward_b, inward_a);
    add_triangle(mesh, inner_bottom_a, inner_bottom_b, inner_top_b, inward_a, inward_b, inward_b);
  }
}

}  // namespace

BuildResult ParametricPart::rebuild(const PartParameters& parameters) {
  BuildResult result{};
  if (parameters.width <= 0.0F || parameters.depth <= 0.0F || parameters.height <= 0.0F) {
    result.error = "Sketch and extrusion dimensions must be positive";
    return result;
  }
  if (parameters.radial_segments < 12 || parameters.radial_segments > 256) {
    result.error = "Cylindrical cut segments must be between 12 and 256";
    return result;
  }
  const float maximum_radius = std::min(parameters.width, parameters.depth) * 0.48F;
  if (parameters.through_hole && (parameters.hole_radius <= 0.0F || parameters.hole_radius >= maximum_radius)) {
    result.error = "Through-hole radius must stay inside the sketch boundary";
    return result;
  }

  const float half_width = parameters.width * 0.5F;
  const float half_depth = parameters.depth * 0.5F;
  const float bottom = -parameters.height * 0.5F;
  const float top = parameters.height * 0.5F;
  if (parameters.through_hole) {
    build_box_with_through_hole(
        result.mesh,
        half_width,
        half_depth,
        bottom,
        top,
        parameters.hole_radius,
        parameters.radial_segments);
  } else {
    build_box(result.mesh, half_width, half_depth, bottom, top);
  }

  result.topology.sketch_edges = 4;
  result.topology.analytic_faces = parameters.through_hole ? 7 : 6;
  result.topology.analytic_edges = parameters.through_hole ? 14 : 12;
  result.topology.feature_count = parameters.through_hole ? 3 : 2;
  result.topology.volume = parameters.width * parameters.depth * parameters.height;
  if (parameters.through_hole) {
    result.topology.volume -= std::numbers::pi_v<float> * parameters.hole_radius *
                              parameters.hole_radius * parameters.height;
  }
  result.topology.closed = !result.mesh.indices.empty() && result.topology.volume > 0.0F;
  return result;
}

}  // namespace cad::kernel
