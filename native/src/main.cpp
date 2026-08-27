#include <GLFW/glfw3.h>
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>
#include <webgpu/webgpu.h>
#include <webgpu/webgpu_cpp.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <span>
#include <string>
#include <utility>
#include <vector>

#define CGLTF_IMPLEMENTATION
#include "cgltf.h"
#include "cad_kernel.hpp"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_wgpu.h"
#include "morph_library.hpp"
#include "webgpu_renderer.hpp"

namespace {

constexpr float kPi = 3.14159265358979323846F;

struct Vec3 {
  float x{};
  float y{};
  float z{};
};

struct RigPoint {
  std::string name;
  Vec3 position;
  int parent{-1};
};

struct Mat4 {
  std::array<float, 16> value{};
};

Mat4 identity() {
  Mat4 result{};
  result.value = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  return result;
}

Mat4 multiply(const Mat4& a, const Mat4& b) {
  Mat4 result{};
  for (int column = 0; column < 4; ++column) {
    for (int row = 0; row < 4; ++row) {
      for (int index = 0; index < 4; ++index) {
        result.value[column * 4 + row] +=
            a.value[index * 4 + row] * b.value[column * 4 + index];
      }
    }
  }
  return result;
}

Vec3 normalize(Vec3 value) {
  const float length = std::sqrt(value.x * value.x + value.y * value.y + value.z * value.z);
  if (length < 1e-6F) return {0, 1, 0};
  return {value.x / length, value.y / length, value.z / length};
}

Vec3 cross(Vec3 a, Vec3 b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

float dot(Vec3 a, Vec3 b) {
  return a.x * b.x + a.y * b.y + a.z * b.z;
}

Mat4 perspective(float vertical_fov, float aspect, float near_plane, float far_plane) {
  const float scale = 1.0F / std::tan(vertical_fov * 0.5F);
  Mat4 result{};
  result.value[0] = scale / aspect;
  result.value[5] = scale;
  result.value[10] = (far_plane + near_plane) / (near_plane - far_plane);
  result.value[11] = -1.0F;
  result.value[14] = (2.0F * far_plane * near_plane) / (near_plane - far_plane);
  return result;
}

Mat4 look_at(Vec3 eye, Vec3 target, Vec3 up) {
  const Vec3 forward = normalize({target.x - eye.x, target.y - eye.y, target.z - eye.z});
  const Vec3 side = normalize(cross(forward, up));
  const Vec3 corrected_up = cross(side, forward);
  Mat4 result = identity();
  result.value[0] = side.x;
  result.value[4] = side.y;
  result.value[8] = side.z;
  result.value[1] = corrected_up.x;
  result.value[5] = corrected_up.y;
  result.value[9] = corrected_up.z;
  result.value[2] = -forward.x;
  result.value[6] = -forward.y;
  result.value[10] = -forward.z;
  result.value[12] = -dot(side, eye);
  result.value[13] = -dot(corrected_up, eye);
  result.value[14] = dot(forward, eye);
  return result;
}

Mat4 rotate_y(float angle) {
  Mat4 result = identity();
  result.value[0] = std::cos(angle);
  result.value[2] = -std::sin(angle);
  result.value[8] = std::sin(angle);
  result.value[10] = std::cos(angle);
  return result;
}

Vec3 transform_position(const float matrix[16], const float source[3]) {
  return {
      matrix[0] * source[0] + matrix[4] * source[1] + matrix[8] * source[2] + matrix[12],
      matrix[1] * source[0] + matrix[5] * source[1] + matrix[9] * source[2] + matrix[13],
      matrix[2] * source[0] + matrix[6] * source[1] + matrix[10] * source[2] + matrix[14],
  };
}

Vec3 transform_normal(const float matrix[16], const float source[3]) {
  return normalize({
      matrix[0] * source[0] + matrix[4] * source[1] + matrix[8] * source[2],
      matrix[1] * source[0] + matrix[5] * source[1] + matrix[9] * source[2],
      matrix[2] * source[0] + matrix[6] * source[1] + matrix[10] * source[2],
  });
}

class MeshAsset final : public cad::morph::GeometryAdapter {
 public:
  void initialize(const wgpu::Device& device, const wgpu::Queue& queue) {
    device_ = device;
    queue_ = queue;
  }

  bool load(const char* file_path) {
    cgltf_options options{};
    cgltf_data* data = nullptr;
    if (cgltf_parse_file(&options, file_path, &data) != cgltf_result_success) {
      error_ = "Unable to parse GLB";
      return false;
    }
    if (cgltf_load_buffers(&options, data, file_path) != cgltf_result_success) {
      cgltf_free(data);
      error_ = "Unable to load GLB buffers";
      return false;
    }

    positions_.clear();
    normals_.clear();
    indices_.clear();
    rig_points_.clear();
    rig_marker_positions_.clear();
    rig_line_positions_.clear();
    skin_count_ = data->skins_count;
    weighted_vertex_count_ = 0;
    minimum_ = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    maximum_ = {-minimum_.x, -minimum_.y, -minimum_.z};

    for (cgltf_size node_index = 0; node_index < data->nodes_count; ++node_index) {
      const cgltf_node& node = data->nodes[node_index];
      if (node.mesh == nullptr) continue;
      float world[16]{};
      cgltf_node_transform_world(&node, world);
      for (cgltf_size primitive_index = 0; primitive_index < node.mesh->primitives_count; ++primitive_index) {
        const cgltf_primitive& primitive = node.mesh->primitives[primitive_index];
        const cgltf_accessor* position_accessor = nullptr;
        const cgltf_accessor* normal_accessor = nullptr;
        const cgltf_accessor* joint_accessor = nullptr;
        const cgltf_accessor* weight_accessor = nullptr;
        for (cgltf_size attribute_index = 0; attribute_index < primitive.attributes_count; ++attribute_index) {
          const cgltf_attribute& attribute = primitive.attributes[attribute_index];
          if (attribute.type == cgltf_attribute_type_position) position_accessor = attribute.data;
          if (attribute.type == cgltf_attribute_type_normal) normal_accessor = attribute.data;
          if (attribute.type == cgltf_attribute_type_joints) joint_accessor = attribute.data;
          if (attribute.type == cgltf_attribute_type_weights) weight_accessor = attribute.data;
        }
        if (position_accessor == nullptr) continue;
        if (joint_accessor != nullptr && weight_accessor != nullptr &&
            joint_accessor->count == position_accessor->count && weight_accessor->count == position_accessor->count) {
          weighted_vertex_count_ += position_accessor->count;
        }

        const std::uint32_t base_vertex = static_cast<std::uint32_t>(positions_.size() / 3);
        for (cgltf_size vertex_index = 0; vertex_index < position_accessor->count; ++vertex_index) {
          float source_position[3]{};
          float source_normal[3]{0, 1, 0};
          cgltf_accessor_read_float(position_accessor, vertex_index, source_position, 3);
          if (normal_accessor != nullptr) cgltf_accessor_read_float(normal_accessor, vertex_index, source_normal, 3);
          const Vec3 position = transform_position(world, source_position);
          const Vec3 normal = transform_normal(world, source_normal);
          positions_.insert(positions_.end(), {position.x, position.y, position.z});
          normals_.insert(normals_.end(), {normal.x, normal.y, normal.z});
          minimum_.x = std::min(minimum_.x, position.x);
          minimum_.y = std::min(minimum_.y, position.y);
          minimum_.z = std::min(minimum_.z, position.z);
          maximum_.x = std::max(maximum_.x, position.x);
          maximum_.y = std::max(maximum_.y, position.y);
          maximum_.z = std::max(maximum_.z, position.z);
        }
        if (primitive.indices != nullptr) {
          for (cgltf_size index = 0; index < primitive.indices->count; ++index) {
            indices_.push_back(base_vertex + static_cast<std::uint32_t>(cgltf_accessor_read_index(primitive.indices, index)));
          }
        } else {
          for (cgltf_size index = 0; index < position_accessor->count; ++index) {
            indices_.push_back(base_vertex + static_cast<std::uint32_t>(index));
          }
        }
      }
    }

    std::vector<const cgltf_node*> joint_nodes;
    for (cgltf_size node_index = 0; node_index < data->nodes_count; ++node_index) {
      const cgltf_node* candidate = &data->nodes[node_index];
      bool used_by_skin = false;
      for (cgltf_size skin_index = 0; skin_index < data->skins_count && !used_by_skin; ++skin_index) {
        const cgltf_skin& skin = data->skins[skin_index];
        for (cgltf_size joint_index = 0; joint_index < skin.joints_count; ++joint_index) {
          if (skin.joints[joint_index] == candidate) {
            used_by_skin = true;
            break;
          }
        }
      }
      if (used_by_skin) joint_nodes.push_back(candidate);
    }
    for (const cgltf_node* joint : joint_nodes) {
      float world[16]{};
      cgltf_node_transform_world(joint, world);
      int parent_index = -1;
      const cgltf_node* parent = joint->parent;
      while (parent != nullptr && parent_index < 0) {
        const auto found = std::find(joint_nodes.begin(), joint_nodes.end(), parent);
        if (found != joint_nodes.end()) parent_index = static_cast<int>(std::distance(joint_nodes.begin(), found));
        parent = parent->parent;
      }
      rig_points_.push_back({joint->name != nullptr ? joint->name : "Unnamed_JNT", {world[12], world[13], world[14]}, parent_index});
    }
    cgltf_free(data);

    if (positions_.empty()) {
      error_ = "GLB contains no renderable mesh";
      return false;
    }
    upload_rig();
    base_positions_ = positions_;
    blend_delta_.resize(positions_.size());
    const float height = std::max(maximum_.y - minimum_.y, 0.001F);
    for (std::size_t index = 0; index < positions_.size() / 3; ++index) {
      const float normalized_height = (positions_[index * 3 + 1] - minimum_.y) / height;
      blend_delta_[index * 3] = std::sin(normalized_height * kPi) * 0.18F;
      blend_delta_[index * 3 + 1] = 0.0F;
      blend_delta_[index * 3 + 2] = normalized_height * normalized_height * 0.12F;
    }
    upload_all();
    error_.clear();
    return true;
  }

  bool load_generated(const cad::kernel::TriangleMesh& mesh) {
    if (mesh.positions.empty() || mesh.positions.size() != mesh.normals.size() || mesh.indices.empty()) {
      error_ = "CAD kernel returned an invalid render mesh";
      return false;
    }
    positions_ = mesh.positions;
    normals_ = mesh.normals;
    indices_ = mesh.indices;
    base_positions_ = positions_;
    blend_delta_.assign(positions_.size(), 0.0F);
    rig_points_.clear();
    rig_marker_positions_.clear();
    rig_line_positions_.clear();
    skin_count_ = 0;
    weighted_vertex_count_ = 0;
    minimum_ = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    maximum_ = {-minimum_.x, -minimum_.y, -minimum_.z};
    for (std::size_t index = 0; index < positions_.size() / 3; ++index) {
      minimum_.x = std::min(minimum_.x, positions_[index * 3]);
      minimum_.y = std::min(minimum_.y, positions_[index * 3 + 1]);
      minimum_.z = std::min(minimum_.z, positions_[index * 3 + 2]);
      maximum_.x = std::max(maximum_.x, positions_[index * 3]);
      maximum_.y = std::max(maximum_.y, positions_[index * 3 + 1]);
      maximum_.z = std::max(maximum_.z, positions_[index * 3 + 2]);
    }
    upload_all();
    ++revision_;
    error_.clear();
    return true;
  }

  void set_rig_points(std::vector<RigPoint> points) {
    rig_points_ = std::move(points);
    upload_rig();
  }

  void apply_morph(int algorithm, float strength) {
    using namespace cad::morph;
    const ConstGeometryView base{base_positions_.data(), vertex_count(), 3};
    const MutableGeometryView destination{positions_.data(), vertex_count(), 3};
    if (std::abs(strength) < 0.0001F) {
      Library::reset(base, destination);
    } else if (algorithm == 0) {
      const BlendTarget target{blend_delta_.data(), strength};
      Library::blend_shapes(base, destination, std::span<const BlendTarget>(&target, 1));
    } else if (algorithm == 1) {
      const Vec3 center{
          (minimum_.x + maximum_.x) * 0.5F,
          maximum_.y - (maximum_.y - minimum_.y) * 0.22F,
          (minimum_.z + maximum_.z) * 0.5F,
      };
      const float radius = std::max(maximum_.y - minimum_.y, maximum_.z - minimum_.z) * 0.38F;
      const RbfHandle handle{{center.x, center.y, center.z}, {strength * 0.3F, 0, strength * 0.15F}, radius};
      Library::radial_basis(base, destination, std::span<const RbfHandle>(&handle, 1));
    } else {
      Lattice2x2x2 lattice{};
      lattice.minimum = {minimum_.x, minimum_.y, minimum_.z};
      lattice.maximum = {maximum_.x, maximum_.y, maximum_.z};
      lattice.corner_delta[4] = {-0.16F * strength, 0, 0.12F * strength};
      lattice.corner_delta[5] = {0.16F * strength, 0, 0.12F * strength};
      lattice.corner_delta[6] = {-0.16F * strength, 0, -0.12F * strength};
      lattice.corner_delta[7] = {0.16F * strength, 0, -0.12F * strength};
      Library::lattice_ffd(base, destination, lattice);
    }
    queue_.WriteBuffer(position_buffer_, 0, positions_.data(), positions_.size() * sizeof(float));
    ++revision_;
  }

  [[nodiscard]] const wgpu::Buffer& position_buffer() const { return position_buffer_; }
  [[nodiscard]] const wgpu::Buffer& normal_buffer() const { return normal_buffer_; }
  [[nodiscard]] const wgpu::Buffer& index_buffer() const { return index_buffer_; }
  [[nodiscard]] const wgpu::Buffer& rig_line_buffer() const { return rig_line_buffer_; }
  [[nodiscard]] const wgpu::Buffer& rig_point_buffer() const { return rig_point_buffer_; }
  [[nodiscard]] std::uint32_t index_count() const { return static_cast<std::uint32_t>(indices_.size()); }
  [[nodiscard]] std::uint32_t rig_line_vertex_count() const { return static_cast<std::uint32_t>(rig_line_positions_.size() / 3); }
  [[nodiscard]] std::uint32_t rig_point_vertex_count() const { return static_cast<std::uint32_t>(rig_marker_positions_.size() / 3); }

  cad::morph::MutableGeometryView acquire_mutable_positions() override {
    return {positions_.data(), vertex_count(), 3};
  }

  cad::morph::ConstGeometryView base_positions() const override {
    return {base_positions_.data(), vertex_count(), 3};
  }

  bool validate_and_commit() override {
    queue_.WriteBuffer(position_buffer_, 0, positions_.data(), positions_.size() * sizeof(float));
    ++revision_;
    return true;
  }

  [[nodiscard]] std::size_t vertex_count() const { return positions_.size() / 3; }
  [[nodiscard]] std::size_t triangle_count() const { return indices_.size() / 3; }
  [[nodiscard]] std::size_t rig_point_count() const { return rig_points_.size(); }
  [[nodiscard]] std::size_t skin_count() const { return skin_count_; }
  [[nodiscard]] std::size_t weighted_vertex_count() const { return weighted_vertex_count_; }
  [[nodiscard]] const std::vector<RigPoint>& rig_points() const { return rig_points_; }
  [[nodiscard]] std::uint64_t revision() const { return revision_; }
  [[nodiscard]] Vec3 center() const {
    return {(minimum_.x + maximum_.x) * 0.5F, (minimum_.y + maximum_.y) * 0.5F, (minimum_.z + maximum_.z) * 0.5F};
  }
  [[nodiscard]] float radius() const {
    const Vec3 extent{maximum_.x - minimum_.x, maximum_.y - minimum_.y, maximum_.z - minimum_.z};
    return std::max({extent.x, extent.y, extent.z}) * 0.62F;
  }
  [[nodiscard]] const std::string& error() const { return error_; }

 private:
  void upload_rig() {
    rig_marker_positions_.clear();
    rig_line_positions_.clear();
    const float marker_radius = std::max(radius() * 0.035F, 0.025F);
    constexpr std::array<std::array<int, 2>, 12> marker_edges{{
        {0, 2}, {0, 3}, {0, 4}, {0, 5},
        {1, 2}, {1, 3}, {1, 4}, {1, 5},
        {2, 4}, {4, 3}, {3, 5}, {5, 2},
    }};
    for (const RigPoint& point : rig_points_) {
      const std::array<Vec3, 6> marker{{
          {point.position.x, point.position.y + marker_radius, point.position.z},
          {point.position.x, point.position.y - marker_radius, point.position.z},
          {point.position.x + marker_radius, point.position.y, point.position.z},
          {point.position.x - marker_radius, point.position.y, point.position.z},
          {point.position.x, point.position.y, point.position.z + marker_radius},
          {point.position.x, point.position.y, point.position.z - marker_radius},
      }};
      for (const auto& edge : marker_edges) {
        const Vec3& a = marker[static_cast<std::size_t>(edge[0])];
        const Vec3& b = marker[static_cast<std::size_t>(edge[1])];
        rig_marker_positions_.insert(rig_marker_positions_.end(), {a.x, a.y, a.z, b.x, b.y, b.z});
      }
      if (point.parent >= 0 && static_cast<std::size_t>(point.parent) < rig_points_.size()) {
        const RigPoint& parent = rig_points_[static_cast<std::size_t>(point.parent)];
        rig_line_positions_.insert(rig_line_positions_.end(), {
            parent.position.x, parent.position.y, parent.position.z,
            point.position.x, point.position.y, point.position.z,
        });
      }
    }
    rig_point_buffer_ = cad::gpu::create_buffer(
        device_, queue_, "Rig point markers", wgpu::BufferUsage::Vertex,
        rig_marker_positions_.data(), rig_marker_positions_.size() * sizeof(float));
    rig_line_buffer_ = cad::gpu::create_buffer(
        device_, queue_, "Rig bone lines", wgpu::BufferUsage::Vertex,
        rig_line_positions_.data(), rig_line_positions_.size() * sizeof(float));
  }

  void upload_all() {
    position_buffer_ = cad::gpu::create_buffer(
        device_, queue_, "C++ vertex arena positions", wgpu::BufferUsage::Vertex,
        positions_.data(), positions_.size() * sizeof(float));
    normal_buffer_ = cad::gpu::create_buffer(
        device_, queue_, "C++ vertex arena normals", wgpu::BufferUsage::Vertex,
        normals_.data(), normals_.size() * sizeof(float));
    index_buffer_ = cad::gpu::create_buffer(
        device_, queue_, "C++ vertex arena indices", wgpu::BufferUsage::Index,
        indices_.data(), indices_.size() * sizeof(std::uint32_t));
  }

  std::vector<float> base_positions_;
  std::vector<float> positions_;
  std::vector<float> normals_;
  std::vector<float> blend_delta_;
  std::vector<std::uint32_t> indices_;
  std::vector<RigPoint> rig_points_;
  std::vector<float> rig_marker_positions_;
  std::vector<float> rig_line_positions_;
  Vec3 minimum_{};
  Vec3 maximum_{};
  wgpu::Device device_;
  wgpu::Queue queue_;
  wgpu::Buffer position_buffer_;
  wgpu::Buffer normal_buffer_;
  wgpu::Buffer index_buffer_;
  wgpu::Buffer rig_point_buffer_;
  wgpu::Buffer rig_line_buffer_;
  std::size_t skin_count_{};
  std::size_t weighted_vertex_count_{};
  std::uint64_t revision_{1};
  std::string error_;
};

struct ViewportRect {
  int x{};
  int y{};
  int width{};
  int height{};
};

struct AppState {
  GLFWwindow* window{};
  wgpu::Instance instance;
  wgpu::Device device;
  wgpu::Surface surface;
  wgpu::Queue queue;
  wgpu::SurfaceConfiguration surface_configuration{};
  cad::gpu::WebGpuRenderer renderer;
  MeshAsset asset;
  int surface_width{1};
  int surface_height{1};
  int asset_index{};
  cad::kernel::PartParameters cad_parameters{};
  cad::kernel::TopologySummary cad_topology{};
  std::string cad_error;
  std::uint64_t cad_revision{1};
  int morph_algorithm{};
  float morph_strength{};
  float camera_yaw{0.72F};
  float camera_pitch{0.36F};
  float camera_distance{5.0F};
  float timeline_frame{48.0F};
  bool playing{};
  bool show_rig_points{true};
  double last_time{};
  ViewportRect viewport{};
};

wgpu::Adapter request_adapter(wgpu::Instance& instance) {
  wgpu::Adapter acquired_adapter;
  wgpu::RequestAdapterOptions options{};
  auto callback = [&](wgpu::RequestAdapterStatus status, wgpu::Adapter adapter, wgpu::StringView message) {
    if (status != wgpu::RequestAdapterStatus::Success) {
      std::fprintf(stderr, "WebGPU adapter request failed: %.*s\n", static_cast<int>(message.length), message.data);
      return;
    }
    acquired_adapter = std::move(adapter);
  };
  const wgpu::Future future = instance.RequestAdapter(&options, wgpu::CallbackMode::WaitAnyOnly, callback);
  const wgpu::WaitStatus wait_status = instance.WaitAny(future, UINT64_MAX);
  if (wait_status != wgpu::WaitStatus::Success) std::fprintf(stderr, "WebGPU adapter wait failed\n");
  return acquired_adapter;
}

wgpu::Device request_device(wgpu::Instance& instance, wgpu::Adapter& adapter) {
  wgpu::DeviceDescriptor descriptor{};
  descriptor.SetDeviceLostCallback(
      wgpu::CallbackMode::AllowSpontaneous,
      [](const wgpu::Device&, wgpu::DeviceLostReason reason, wgpu::StringView message) {
        std::fprintf(stderr, "WebGPU device lost (%d): %.*s\n", static_cast<int>(reason), static_cast<int>(message.length), message.data);
      });
  descriptor.SetUncapturedErrorCallback(
      [](const wgpu::Device&, wgpu::ErrorType type, wgpu::StringView message) {
        std::fprintf(stderr, "WebGPU validation error (%d): %.*s\n", static_cast<int>(type), static_cast<int>(message.length), message.data);
      });
  wgpu::Device acquired_device;
  auto callback = [&](wgpu::RequestDeviceStatus status, wgpu::Device device, wgpu::StringView message) {
    if (status != wgpu::RequestDeviceStatus::Success) {
      std::fprintf(stderr, "WebGPU device request failed: %.*s\n", static_cast<int>(message.length), message.data);
      return;
    }
    acquired_device = std::move(device);
  };
  const wgpu::Future future = adapter.RequestDevice(&descriptor, wgpu::CallbackMode::WaitAnyOnly, callback);
  const wgpu::WaitStatus wait_status = instance.WaitAny(future, UINT64_MAX);
  if (wait_status != wgpu::WaitStatus::Success) std::fprintf(stderr, "WebGPU device wait failed\n");
  return acquired_device;
}

bool initialize_webgpu(AppState& app, int width, int height) {
  wgpu::InstanceDescriptor instance_descriptor{};
  static constexpr wgpu::InstanceFeatureName timed_wait_any = wgpu::InstanceFeatureName::TimedWaitAny;
  instance_descriptor.requiredFeatureCount = 1;
  instance_descriptor.requiredFeatures = &timed_wait_any;
  app.instance = wgpu::CreateInstance(&instance_descriptor);
  if (!app.instance) return false;

  wgpu::Adapter adapter = request_adapter(app.instance);
  if (!adapter) return false;
  ImGui_ImplWGPU_DebugPrintAdapterInfo(adapter.Get());
  app.device = request_device(app.instance, adapter);
  if (!app.device) return false;
  app.queue = app.device.GetQueue();

  wgpu::EmscriptenSurfaceSourceCanvasHTMLSelector canvas_source{};
  canvas_source.selector = "#canvas";
  wgpu::SurfaceDescriptor surface_descriptor{};
  surface_descriptor.label = "Vertex Studio canvas surface";
  surface_descriptor.nextInChain = &canvas_source;
  app.surface = app.instance.CreateSurface(&surface_descriptor);
  if (!app.surface) return false;

  wgpu::SurfaceCapabilities capabilities{};
  if (app.surface.GetCapabilities(adapter, &capabilities) != wgpu::Status::Success || capabilities.formatCount == 0) {
    return false;
  }
  app.surface_configuration.device = app.device;
  app.surface_configuration.format = capabilities.formats[0];
  app.surface_configuration.usage = wgpu::TextureUsage::RenderAttachment;
  app.surface_configuration.presentMode = wgpu::PresentMode::Fifo;
  app.surface_configuration.alphaMode = wgpu::CompositeAlphaMode::Auto;
  app.surface_configuration.width = std::max(1, width);
  app.surface_configuration.height = std::max(1, height);
  app.surface.Configure(&app.surface_configuration);
  app.surface_width = std::max(1, width);
  app.surface_height = std::max(1, height);
  if (!app.renderer.initialize(app.device, app.queue, app.surface_configuration.format)) return false;
  app.renderer.resize(app.surface_width, app.surface_height);
  app.asset.initialize(app.device, app.queue);
  return true;
}

void resize_surface(AppState& app, int width, int height) {
  width = std::max(1, width);
  height = std::max(1, height);
  if (width == app.surface_width && height == app.surface_height) return;
  app.surface_width = width;
  app.surface_height = height;
  app.surface_configuration.width = static_cast<std::uint32_t>(width);
  app.surface_configuration.height = static_cast<std::uint32_t>(height);
  app.surface.Configure(&app.surface_configuration);
  app.renderer.resize(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height));
}

const char* kAssetPaths[] = {
    "/assets/meshes/industrial-robot-arm-rigged.glb",
    "/assets/meshes/quadruped-robot-rigged.glb",
};

const char* kAssetLabels[] = {"Parametric CAD Part", "Industrial Robot Arm", "Quadruped Robot"};
const char* kMorphLabels[] = {"Linear blend", "RBF handles", "Lattice FFD"};

void rebuild_cad(AppState& app) {
  const cad::kernel::BuildResult result = cad::kernel::ParametricPart::rebuild(app.cad_parameters);
  if (!result.valid()) {
    app.cad_error = result.error;
    return;
  }
  app.cad_topology = result.topology;
  app.cad_error.clear();
  app.asset.load_generated(result.mesh);
  const float half_width = app.cad_parameters.width * 0.5F;
  const float half_depth = app.cad_parameters.depth * 0.5F;
  const float bottom = -app.cad_parameters.height * 0.5F;
  const float top = app.cad_parameters.height * 0.5F;
  std::vector<RigPoint> controls{
      {"CAD_Root_CTRL", {0, 0, 0}, -1},
      {"Sketch_Corner_01_CTRL", {-half_width, bottom, -half_depth}, 0},
      {"Sketch_Corner_02_CTRL", {half_width, bottom, -half_depth}, 0},
      {"Sketch_Corner_03_CTRL", {half_width, bottom, half_depth}, 0},
      {"Sketch_Corner_04_CTRL", {-half_width, bottom, half_depth}, 0},
      {"Extrude_Distance_CTRL", {0, top, 0}, 0},
  };
  if (app.cad_parameters.through_hole) controls.push_back({"Hole_Axis_CTRL", {0, top + 0.04F, 0}, 0});
  app.asset.set_rig_points(std::move(controls));
  ++app.cad_revision;
}

void load_asset(AppState& app, int index) {
  app.asset_index = index;
  if (index == 0) {
    rebuild_cad(app);
  } else {
    app.asset.load(kAssetPaths[index - 1]);
  }
  app.camera_distance = std::max(2.5F, app.asset.radius() * 3.1F);
  app.morph_strength = 0.0F;
  app.playing = false;
}

void apply_technical_style() {
  ImGuiStyle& style = ImGui::GetStyle();
  style.WindowRounding = 0.0F;
  style.ChildRounding = 0.0F;
  style.FrameRounding = 2.0F;
  style.PopupRounding = 2.0F;
  style.ScrollbarRounding = 2.0F;
  style.TabRounding = 2.0F;
  style.WindowBorderSize = 1.0F;
  style.FrameBorderSize = 1.0F;
  style.ItemSpacing = {7, 5};
  style.WindowPadding = {9, 8};
  auto& colors = style.Colors;
  colors[ImGuiCol_WindowBg] = {0.16F, 0.17F, 0.19F, 0.98F};
  colors[ImGuiCol_Border] = {0.28F, 0.30F, 0.33F, 1.0F};
  colors[ImGuiCol_FrameBg] = {0.22F, 0.24F, 0.27F, 1.0F};
  colors[ImGuiCol_FrameBgHovered] = {0.28F, 0.31F, 0.35F, 1.0F};
  colors[ImGuiCol_FrameBgActive] = {0.22F, 0.37F, 0.52F, 1.0F};
  colors[ImGuiCol_Button] = {0.24F, 0.26F, 0.29F, 1.0F};
  colors[ImGuiCol_ButtonHovered] = {0.29F, 0.40F, 0.51F, 1.0F};
  colors[ImGuiCol_ButtonActive] = {0.18F, 0.42F, 0.66F, 1.0F};
  colors[ImGuiCol_Header] = {0.21F, 0.34F, 0.47F, 1.0F};
  colors[ImGuiCol_HeaderHovered] = {0.25F, 0.42F, 0.58F, 1.0F};
  colors[ImGuiCol_CheckMark] = {0.35F, 0.66F, 0.93F, 1.0F};
  colors[ImGuiCol_SliderGrab] = {0.35F, 0.66F, 0.93F, 1.0F};
  colors[ImGuiCol_TitleBg] = {0.12F, 0.13F, 0.15F, 1.0F};
  colors[ImGuiCol_TitleBgActive] = {0.15F, 0.16F, 0.18F, 1.0F};
}

ViewportRect draw_ui(AppState& app, float delta_time) {
  ImGuiIO& io = ImGui::GetIO();
  const float top = 38.0F;
  const float status_height = 28.0F;
  const float timeline_height = std::clamp(io.DisplaySize.y * 0.24F, 170.0F, 250.0F);
  const float left_width = 235.0F;
  const float right_width = 285.0F;
  const float work_height = io.DisplaySize.y - top - timeline_height - status_height;

  ImGui::SetNextWindowPos({0, 0});
  ImGui::SetNextWindowSize({io.DisplaySize.x, top});
  ImGui::Begin("TopBar", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
  ImGui::TextDisabled("VERTEX STUDIO / C++ WASM CAD");
  ImGui::SameLine(210);
  if (app.asset_index == 0) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18F, 0.42F, 0.66F, 1.0F));
  if (ImGui::Button("Model")) load_asset(app, 0);
  if (app.asset_index == 0) ImGui::PopStyleColor();
  ImGui::SameLine();
  if (ImGui::Button("Rig")) {}
  ImGui::SameLine();
  if (app.asset_index != 0) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18F, 0.42F, 0.66F, 1.0F));
  if (ImGui::Button("Animate")) {}
  if (app.asset_index != 0) ImGui::PopStyleColor();
  ImGui::SameLine(io.DisplaySize.x - 330.0F);
  ImGui::Text("WebGPU direct | WASM heap | %.1f FPS", io.Framerate);
  ImGui::End();

  ImGui::SetNextWindowPos({0, top});
  ImGui::SetNextWindowSize({left_width, work_height});
  ImGui::Begin("Scene", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);
  static char scene_search[64]{};
  ImGui::InputTextWithHint("##search", "Search native scene...", scene_search, sizeof(scene_search));
  if (ImGui::CollapsingHeader(kAssetLabels[app.asset_index], ImGuiTreeNodeFlags_DefaultOpen)) {
    ImGui::TreeNodeEx("Document_Root", ImGuiTreeNodeFlags_DefaultOpen);
    if (app.asset_index == 0) {
      ImGui::TreeNodeEx("Feature history", ImGuiTreeNodeFlags_DefaultOpen);
      ImGui::BulletText("Sketch_Rectangle");
      ImGui::BulletText("Extrude_Solid");
      if (app.cad_parameters.through_hole) ImGui::BulletText("Boolean_Cut_Cylinder");
      ImGui::TreePop();
      ImGui::TreeNodeEx("Result_Solid", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Leaf);
      ImGui::TreePop();
    } else {
      ImGui::TreeNodeEx("Geometry", ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Leaf);
      ImGui::TreePop();
      ImGui::TreeNodeEx("Morph stack", ImGuiTreeNodeFlags_DefaultOpen);
      ImGui::BulletText("%s", kMorphLabels[app.morph_algorithm]);
      ImGui::TreePop();
    }
    ImGui::TreeNodeEx(app.asset_index == 0 ? "Feature controls" : "Rig hierarchy", ImGuiTreeNodeFlags_DefaultOpen);
    for (const RigPoint& point : app.asset.rig_points()) ImGui::BulletText("%s", point.name.c_str());
    ImGui::TreePop();
    ImGui::TreePop();
  }
  ImGui::SeparatorText("Native documents");
  if (ImGui::Selectable("00 / Parametric CAD Part", app.asset_index == 0)) load_asset(app, 0);
  if (ImGui::Selectable("01 / Industrial Robot Arm", app.asset_index == 1)) load_asset(app, 1);
  if (ImGui::Selectable("02 / Quadruped Robot", app.asset_index == 2)) load_asset(app, 2);
  ImGui::End();

  ImGui::SetNextWindowPos({io.DisplaySize.x - right_width, top});
  ImGui::SetNextWindowSize({right_width, work_height});
  ImGui::Begin("Inspector", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);
  ImGui::TextDisabled("SELECTION");
  ImGui::Text("%s", kAssetLabels[app.asset_index]);
  ImGui::SeparatorText("Mesh arena");
  ImGui::Text("Vertices"); ImGui::SameLine(145); ImGui::Text("%zu", app.asset.vertex_count());
  ImGui::Text("Triangles"); ImGui::SameLine(145); ImGui::Text("%zu", app.asset.triangle_count());
  ImGui::Text("Revision"); ImGui::SameLine(145); ImGui::Text("%llu", static_cast<unsigned long long>(app.asset.revision()));
  ImGui::SeparatorText("Rig data / C++");
  ImGui::Checkbox("Show rig points", &app.show_rig_points);
  ImGui::Text("Rig points"); ImGui::SameLine(145); ImGui::Text("%zu", app.asset.rig_point_count());
  if (app.asset_index == 0) {
    ImGui::Text("Binding"); ImGui::SameLine(145); ImGui::TextDisabled("feature controls");
  } else {
    ImGui::Text("glTF skins"); ImGui::SameLine(145); ImGui::Text("%zu", app.asset.skin_count());
    ImGui::Text("Weighted verts"); ImGui::SameLine(145); ImGui::Text("%zu", app.asset.weighted_vertex_count());
    ImGui::TextColored({0.36F, 0.82F, 0.49F, 1.0F}, "All vertices bound 1.0");
  }
  if (app.asset_index == 0) {
    ImGui::SeparatorText("Parametric CAD / C++");
    bool rebuild_requested = false;
    bool sketch_changed = false;
    sketch_changed |= ImGui::SliderFloat("Width", &app.cad_parameters.width, 1.2F, 6.0F, "%.2f");
    sketch_changed |= ImGui::SliderFloat("Depth", &app.cad_parameters.depth, 1.2F, 5.0F, "%.2f");
    rebuild_requested |= sketch_changed;
    rebuild_requested |= ImGui::SliderFloat("Extrude", &app.cad_parameters.height, 0.25F, 2.4F, "%.2f");
    rebuild_requested |= ImGui::Checkbox("Through-hole cut", &app.cad_parameters.through_hole);
    if (sketch_changed) {
      const float maximum_radius = std::min(app.cad_parameters.width, app.cad_parameters.depth) * 0.44F;
      app.cad_parameters.hole_radius = std::min(app.cad_parameters.hole_radius, maximum_radius);
    }
    ImGui::BeginDisabled(!app.cad_parameters.through_hole);
    const float maximum_radius = std::min(app.cad_parameters.width, app.cad_parameters.depth) * 0.44F;
    rebuild_requested |= ImGui::SliderFloat("Hole radius", &app.cad_parameters.hole_radius, 0.12F, maximum_radius, "%.2f");
    rebuild_requested |= ImGui::SliderInt("Cut segments", &app.cad_parameters.radial_segments, 12, 96);
    ImGui::EndDisabled();
    if (rebuild_requested) rebuild_cad(app);
    ImGui::SeparatorText("Analytic topology");
    ImGui::Text("Features"); ImGui::SameLine(145); ImGui::Text("%zu", app.cad_topology.feature_count);
    ImGui::Text("Faces / edges"); ImGui::SameLine(145); ImGui::Text("%zu / %zu", app.cad_topology.analytic_faces, app.cad_topology.analytic_edges);
    ImGui::Text("Closed solid"); ImGui::SameLine(145); ImGui::TextColored(
        app.cad_topology.closed ? ImVec4(0.36F, 0.82F, 0.49F, 1.0F) : ImVec4(0.94F, 0.35F, 0.31F, 1.0F),
        app.cad_topology.closed ? "YES" : "NO");
    ImGui::Text("Volume"); ImGui::SameLine(145); ImGui::Text("%.3f u3", app.cad_topology.volume);
    if (!app.cad_error.empty()) ImGui::TextColored({0.94F, 0.35F, 0.31F, 1.0F}, "%s", app.cad_error.c_str());
  } else {
    ImGui::SeparatorText("Morphing / WASM");
    if (ImGui::Combo("Algorithm", &app.morph_algorithm, kMorphLabels, 3)) {
      app.asset.apply_morph(app.morph_algorithm, app.morph_strength);
    }
    if (ImGui::SliderFloat("Strength", &app.morph_strength, -1.0F, 1.0F, "%.3f")) {
      app.asset.apply_morph(app.morph_algorithm, app.morph_strength);
    }
    if (ImGui::Button("Reset morph", {-1, 0})) {
      app.morph_strength = 0.0F;
      app.asset.apply_morph(app.morph_algorithm, 0.0F);
    }
  }
  ImGui::SeparatorText("Memory contract");
  ImGui::TextWrapped("CAD feature evaluation, tessellation, morphing and VBO upload consume the same C++-owned vertex arena.");
  ImGui::Spacing();
  ImGui::TextColored({0.36F, 0.82F, 0.49F, 1.0F}, "No JS mesh copy");
  ImGui::TextDisabled("One required WASM CPU -> WebGPU buffer upload remains.");
  ImGui::End();

  ImGui::SetNextWindowPos({left_width, top});
  ImGui::SetNextWindowSize({io.DisplaySize.x - left_width - right_width, work_height});
  ImGui::Begin("Native viewport", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
      ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground);
  ImGui::TextDisabled("Perspective  |  RMB orbit  |  Wheel zoom");
  ImVec2 viewport_position = ImGui::GetCursorScreenPos();
  ImVec2 viewport_size = ImGui::GetContentRegionAvail();
  ImGui::InvisibleButton("DirectWebGPUViewport", viewport_size, ImGuiButtonFlags_MouseButtonRight);
  if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
    app.camera_yaw += io.MouseDelta.x * 0.006F;
    app.camera_pitch = std::clamp(app.camera_pitch + io.MouseDelta.y * 0.006F, -1.25F, 1.25F);
  }
  if (ImGui::IsItemHovered() && io.MouseWheel != 0.0F) {
    app.camera_distance = std::max(app.asset.radius() * 1.3F, app.camera_distance - io.MouseWheel * app.asset.radius() * 0.22F);
  }
  ImGui::End();

  ImGui::SetNextWindowPos({0, top + work_height});
  ImGui::SetNextWindowSize({io.DisplaySize.x, timeline_height});
  ImGui::Begin("Timeline", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);
  if (app.asset_index == 0) {
    ImGui::Text("FEATURE EVALUATION  |  topology revision %llu", static_cast<unsigned long long>(app.cad_revision));
    ImGui::Separator();
    ImGui::TextColored({0.35F, 0.66F, 0.93F, 1.0F}, "01"); ImGui::SameLine(48); ImGui::Text("Sketch_Rectangle");
    ImGui::SameLine(250); ImGui::TextDisabled("%.2f x %.2f", app.cad_parameters.width, app.cad_parameters.depth);
    ImGui::TextColored({0.35F, 0.66F, 0.93F, 1.0F}, "02"); ImGui::SameLine(48); ImGui::Text("Extrude_Solid");
    ImGui::SameLine(250); ImGui::TextDisabled("distance %.2f", app.cad_parameters.height);
    ImGui::TextColored({0.35F, 0.66F, 0.93F, 1.0F}, "03"); ImGui::SameLine(48); ImGui::Text("Boolean_Cut_Cylinder");
    ImGui::SameLine(250); ImGui::TextDisabled(app.cad_parameters.through_hole ? "radius %.2f / through all" : "suppressed", app.cad_parameters.hole_radius);
    ImGui::Spacing();
    ImGui::TextDisabled("Each parameter edit rebuilds topology and tessellation inside C++ WASM.");
  } else {
    if (ImGui::Button(app.playing ? "Pause" : "Play")) app.playing = !app.playing;
    ImGui::SameLine();
    if (ImGui::Button("Stop")) { app.playing = false; app.timeline_frame = 1.0F; }
    ImGui::SameLine();
    ImGui::Text("Frame %03.0f / 240  |  24 fps", app.timeline_frame);
    if (app.playing) {
      app.timeline_frame += delta_time * 24.0F;
      if (app.timeline_frame > 240.0F) app.timeline_frame = 1.0F;
      const float automated_strength = std::sin((app.timeline_frame / 240.0F) * kPi * 2.0F) * 0.42F;
      app.morph_strength = automated_strength;
      app.asset.apply_morph(app.morph_algorithm, app.morph_strength);
    }
    ImGui::SliderFloat("##frame", &app.timeline_frame, 1.0F, 240.0F, "");
    const float width = ImGui::GetContentRegionAvail().x;
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 cursor = ImGui::GetCursorScreenPos();
    for (int track = 0; track < 5; ++track) {
      const float y = cursor.y + 14.0F + track * 24.0F;
      draw->AddLine({cursor.x, y}, {cursor.x + width, y}, IM_COL32(82, 86, 92, 255));
      for (int key = 0; key < 7; ++key) {
        const float x = cursor.x + width * (0.08F + key * 0.14F);
        draw->AddCircleFilled({x, y}, 3.0F, IM_COL32(122, 165, 207, 255), 4);
      }
    }
    ImGui::Dummy({width, 126.0F});
  }
  ImGui::End();

  ImGui::SetNextWindowPos({0, io.DisplaySize.y - status_height});
  ImGui::SetNextWindowSize({io.DisplaySize.x, status_height});
  ImGui::Begin("Status", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
  ImGui::TextColored({0.36F, 0.82F, 0.49F, 1.0F}, "WASM READY");
  ImGui::SameLine(115); ImGui::TextDisabled("Dear ImGui / C++");
  ImGui::SameLine(275); ImGui::TextDisabled("Direct WebGPU");
  ImGui::SameLine(415);
  if (app.asset_index == 0) {
    ImGui::TextDisabled("CAD topology revision %llu", static_cast<unsigned long long>(app.cad_revision));
  } else {
    ImGui::TextDisabled("Morph arena revision %llu", static_cast<unsigned long long>(app.asset.revision()));
  }
  ImGui::SameLine(io.DisplaySize.x - 170); ImGui::Text("%.1f FPS", io.Framerate);
  ImGui::End();

  return {
      static_cast<int>(viewport_position.x),
      static_cast<int>(viewport_position.y),
      std::max(1, static_cast<int>(viewport_size.x)),
      std::max(1, static_cast<int>(viewport_size.y)),
  };
}

void render_asset(const AppState& app, const wgpu::RenderPassEncoder& pass, ViewportRect viewport) {
  if (viewport.width <= 0 || viewport.height <= 0) return;
  const cad::gpu::Viewport gpu_viewport{
      static_cast<std::uint32_t>(std::clamp(viewport.x, 0, app.surface_width - 1)),
      static_cast<std::uint32_t>(std::clamp(viewport.y, 0, app.surface_height - 1)),
      static_cast<std::uint32_t>(std::clamp(viewport.width, 1, app.surface_width - std::clamp(viewport.x, 0, app.surface_width - 1))),
      static_cast<std::uint32_t>(std::clamp(viewport.height, 1, app.surface_height - std::clamp(viewport.y, 0, app.surface_height - 1))),
  };

  const Vec3 center = app.asset.center();
  const float cos_pitch = std::cos(app.camera_pitch);
  const Vec3 eye{
      center.x + std::sin(app.camera_yaw) * cos_pitch * app.camera_distance,
      center.y + std::sin(app.camera_pitch) * app.camera_distance,
      center.z + std::cos(app.camera_yaw) * cos_pitch * app.camera_distance,
  };
  const Mat4 view = look_at(eye, center, {0, 1, 0});
  const Mat4 projection = perspective(43.0F * kPi / 180.0F,
      static_cast<float>(viewport.width) / static_cast<float>(viewport.height), 0.01F, 100.0F);
  const Mat4 model = rotate_y(0.0F);
  const Mat4 mvp = multiply(projection, multiply(view, model));

  app.renderer.prepare_scene(mvp.value, model.value, app.show_rig_points);
  app.renderer.draw_background(pass, gpu_viewport);
  app.renderer.draw_mesh(
      pass, gpu_viewport,
      app.asset.position_buffer(), app.asset.normal_buffer(), app.asset.index_buffer(), app.asset.index_count());
  if (app.show_rig_points) {
    app.renderer.draw_rig(
        pass, gpu_viewport,
        app.asset.rig_line_buffer(), app.asset.rig_line_vertex_count(),
        app.asset.rig_point_buffer(), app.asset.rig_point_vertex_count());
  }
}

void frame(void* user_data) {
  auto& app = *static_cast<AppState*>(user_data);
  const double now = glfwGetTime();
  const float delta_time = static_cast<float>(std::min(0.1, now - app.last_time));
  app.last_time = now;
  glfwPollEvents();

  ImGui_ImplWGPU_NewFrame();
  ImGui_ImplGlfw_NewFrame();
  ImGui::NewFrame();
  const ViewportRect viewport = draw_ui(app, delta_time);
  ImGui::Render();

  int display_width = 0;
  int display_height = 0;
  glfwGetFramebufferSize(app.window, &display_width, &display_height);
  if (display_width <= 0 || display_height <= 0) return;
  resize_surface(app, display_width, display_height);

  wgpu::SurfaceTexture surface_texture{};
  app.surface.GetCurrentTexture(&surface_texture);
  const auto surface_status = static_cast<WGPUSurfaceGetCurrentTextureStatus>(surface_texture.status);
  if (ImGui_ImplWGPU_IsSurfaceStatusError(surface_status)) {
    std::fprintf(stderr, "WebGPU surface acquisition failed: %d\n", static_cast<int>(surface_texture.status));
    return;
  }
  if (ImGui_ImplWGPU_IsSurfaceStatusSubOptimal(surface_status)) {
    app.surface.Configure(&app.surface_configuration);
    return;
  }

  wgpu::TextureViewDescriptor view_descriptor{};
  view_descriptor.format = app.surface_configuration.format;
  view_descriptor.dimension = wgpu::TextureViewDimension::e2D;
  view_descriptor.aspect = wgpu::TextureAspect::All;
  wgpu::TextureView surface_view = surface_texture.texture.CreateView(&view_descriptor);
  wgpu::RenderPassColorAttachment color_attachment{};
  color_attachment.view = surface_view;
  color_attachment.loadOp = wgpu::LoadOp::Clear;
  color_attachment.storeOp = wgpu::StoreOp::Store;
  color_attachment.clearValue = {0.11, 0.12, 0.14, 1.0};
  wgpu::RenderPassDepthStencilAttachment depth_attachment{};
  depth_attachment.view = app.renderer.depth_view();
  depth_attachment.depthLoadOp = wgpu::LoadOp::Clear;
  depth_attachment.depthStoreOp = wgpu::StoreOp::Store;
  depth_attachment.depthClearValue = 1.0F;
  depth_attachment.depthReadOnly = false;
  depth_attachment.stencilLoadOp = wgpu::LoadOp::Undefined;
  depth_attachment.stencilStoreOp = wgpu::StoreOp::Undefined;

  wgpu::RenderPassDescriptor pass_descriptor{};
  pass_descriptor.label = "Vertex Studio frame";
  pass_descriptor.colorAttachmentCount = 1;
  pass_descriptor.colorAttachments = &color_attachment;
  pass_descriptor.depthStencilAttachment = &depth_attachment;
  wgpu::CommandEncoderDescriptor encoder_descriptor{};
  encoder_descriptor.label = "Vertex Studio command encoder";
  wgpu::CommandEncoder encoder = app.device.CreateCommandEncoder(&encoder_descriptor);
  wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&pass_descriptor);
  render_asset(app, pass, viewport);
  ImGui_ImplWGPU_RenderDrawData(ImGui::GetDrawData(), pass.Get());
  pass.End();

  wgpu::CommandBufferDescriptor command_buffer_descriptor{};
  wgpu::CommandBuffer command_buffer = encoder.Finish(&command_buffer_descriptor);
  app.queue.Submit(1, &command_buffer);
}

}  // namespace

int main() {
  if (glfwInit() == GLFW_FALSE) return 1;
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  GLFWwindow* window = glfwCreateWindow(1440, 900, "Vertex Studio Native WASM", nullptr, nullptr);
  if (window == nullptr) return 2;

  static AppState app;
  app.window = window;
  int display_width = 0;
  int display_height = 0;
  glfwGetFramebufferSize(window, &display_width, &display_height);
  if (!initialize_webgpu(app, display_width, display_height)) {
    std::fprintf(stderr, "Unable to initialize WebGPU\n");
    return 3;
  }

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  apply_technical_style();
  ImGui_ImplGlfw_InitForOther(window, true);
  ImGui_ImplGlfw_InstallEmscriptenCallbacks(window, "#canvas");
  ImGui_ImplWGPU_InitInfo init_info{};
  init_info.Device = app.device.Get();
  init_info.NumFramesInFlight = 3;
  init_info.RenderTargetFormat = static_cast<WGPUTextureFormat>(app.surface_configuration.format);
  init_info.DepthStencilFormat = static_cast<WGPUTextureFormat>(cad::gpu::WebGpuRenderer::kDepthFormat);
  if (!ImGui_ImplWGPU_Init(&init_info)) return 4;

  app.last_time = glfwGetTime();
  load_asset(app, 0);
  EM_ASM({
    const loading = document.getElementById("loading");
    if (loading) loading.remove();
    document.getElementById("runtime-status").textContent =
        "C++ WebAssembly CAD runtime is ready. Dear ImGui and the CAD viewport render directly with WebGPU.";
  });
  emscripten_set_main_loop_arg(frame, &app, 0, true);
  return 0;
}
