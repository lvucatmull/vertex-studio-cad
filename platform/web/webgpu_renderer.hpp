#pragma once

#include <webgpu/webgpu_cpp.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace cad::gpu {

struct Viewport {
  std::uint32_t x{};
  std::uint32_t y{};
  std::uint32_t width{1};
  std::uint32_t height{1};
};

struct alignas(16) SceneUniforms {
  std::array<float, 16> mvp{};
  std::array<float, 16> model{};
  std::array<float, 4> color{};
};

inline wgpu::Buffer create_buffer(
    const wgpu::Device& device,
    const wgpu::Queue& queue,
    const char* label,
    wgpu::BufferUsage usage,
    const void* data,
    std::size_t byte_size) {
  wgpu::BufferDescriptor descriptor{};
  descriptor.label = label;
  descriptor.size = std::max<std::size_t>(4, byte_size);
  descriptor.usage = usage | wgpu::BufferUsage::CopyDst;
  wgpu::Buffer buffer = device.CreateBuffer(&descriptor);
  if (data != nullptr && byte_size > 0) queue.WriteBuffer(buffer, 0, data, byte_size);
  return buffer;
}

class WebGpuRenderer {
 public:
  static constexpr wgpu::TextureFormat kDepthFormat = wgpu::TextureFormat::Depth24Plus;

  bool initialize(const wgpu::Device& device, const wgpu::Queue& queue, wgpu::TextureFormat surface_format) {
    device_ = device;
    queue_ = queue;
    surface_format_ = surface_format;
    background_pipeline_ = create_background_pipeline();
    mesh_pipeline_ = create_scene_pipeline(wgpu::PrimitiveTopology::TriangleList, true);
    line_pipeline_ = create_scene_pipeline(wgpu::PrimitiveTopology::LineList, false);
    if (!background_pipeline_ || !mesh_pipeline_ || !line_pipeline_) return false;

    mesh_uniform_buffer_ = create_buffer(device_, queue_, "Mesh uniforms", wgpu::BufferUsage::Uniform, nullptr, sizeof(SceneUniforms));
    bone_uniform_buffer_ = create_buffer(device_, queue_, "Bone uniforms", wgpu::BufferUsage::Uniform, nullptr, sizeof(SceneUniforms));
    point_uniform_buffer_ = create_buffer(device_, queue_, "Rig point uniforms", wgpu::BufferUsage::Uniform, nullptr, sizeof(SceneUniforms));
    mesh_bind_group_ = create_uniform_bind_group(mesh_pipeline_, mesh_uniform_buffer_, "Mesh bind group");
    bone_bind_group_ = create_uniform_bind_group(line_pipeline_, bone_uniform_buffer_, "Bone bind group");
    point_bind_group_ = create_uniform_bind_group(line_pipeline_, point_uniform_buffer_, "Rig point bind group");
    return mesh_bind_group_ && bone_bind_group_ && point_bind_group_;
  }

  void resize(std::uint32_t width, std::uint32_t height) {
    width = std::max<std::uint32_t>(1, width);
    height = std::max<std::uint32_t>(1, height);
    if (width == depth_width_ && height == depth_height_ && depth_view_) return;
    wgpu::TextureDescriptor descriptor{};
    descriptor.label = "Vertex Studio depth texture";
    descriptor.dimension = wgpu::TextureDimension::e2D;
    descriptor.size = {width, height, 1};
    descriptor.format = kDepthFormat;
    descriptor.mipLevelCount = 1;
    descriptor.sampleCount = 1;
    descriptor.usage = wgpu::TextureUsage::RenderAttachment;
    depth_texture_ = device_.CreateTexture(&descriptor);
    depth_view_ = depth_texture_.CreateView();
    depth_width_ = width;
    depth_height_ = height;
  }

  [[nodiscard]] const wgpu::TextureView& depth_view() const { return depth_view_; }

  void prepare_scene(
      const std::array<float, 16>& mvp,
      const std::array<float, 16>& model,
      bool show_rig) const {
    SceneUniforms mesh{};
    mesh.mvp = mvp;
    mesh.model = model;
    mesh.color = {0.56F, 0.58F, 0.61F, 1.0F};
    queue_.WriteBuffer(mesh_uniform_buffer_, 0, &mesh, sizeof(mesh));
    if (!show_rig) return;

    SceneUniforms bones{};
    bones.mvp = mvp;
    bones.model = model;
    bones.color = {0.12F, 0.68F, 0.90F, 1.0F};
    queue_.WriteBuffer(bone_uniform_buffer_, 0, &bones, sizeof(bones));

    SceneUniforms points{};
    points.mvp = mvp;
    points.model = model;
    points.color = {1.0F, 0.46F, 0.08F, 1.0F};
    queue_.WriteBuffer(point_uniform_buffer_, 0, &points, sizeof(points));
  }

  void draw_background(const wgpu::RenderPassEncoder& pass, const Viewport& viewport) const {
    set_viewport(pass, viewport);
    pass.SetPipeline(background_pipeline_);
    pass.Draw(3);
  }

  void draw_mesh(
      const wgpu::RenderPassEncoder& pass,
      const Viewport& viewport,
      const wgpu::Buffer& position_buffer,
      const wgpu::Buffer& normal_buffer,
      const wgpu::Buffer& index_buffer,
      std::uint32_t index_count) const {
    if (!position_buffer || !normal_buffer || !index_buffer || index_count == 0) return;
    set_viewport(pass, viewport);
    pass.SetPipeline(mesh_pipeline_);
    pass.SetBindGroup(0, mesh_bind_group_);
    pass.SetVertexBuffer(0, position_buffer);
    pass.SetVertexBuffer(1, normal_buffer);
    pass.SetIndexBuffer(index_buffer, wgpu::IndexFormat::Uint32);
    pass.DrawIndexed(index_count);
  }

  void draw_rig(
      const wgpu::RenderPassEncoder& pass,
      const Viewport& viewport,
      const wgpu::Buffer& bone_buffer,
      std::uint32_t bone_vertex_count,
      const wgpu::Buffer& point_buffer,
      std::uint32_t point_vertex_count) const {
    set_viewport(pass, viewport);
    pass.SetPipeline(line_pipeline_);
    if (bone_buffer && bone_vertex_count > 0) {
      pass.SetBindGroup(0, bone_bind_group_);
      pass.SetVertexBuffer(0, bone_buffer);
      pass.Draw(bone_vertex_count);
    }
    if (point_buffer && point_vertex_count > 0) {
      pass.SetBindGroup(0, point_bind_group_);
      pass.SetVertexBuffer(0, point_buffer);
      pass.Draw(point_vertex_count);
    }
  }

 private:
  static void set_viewport(const wgpu::RenderPassEncoder& pass, const Viewport& viewport) {
    pass.SetViewport(
        static_cast<float>(viewport.x), static_cast<float>(viewport.y),
        static_cast<float>(viewport.width), static_cast<float>(viewport.height), 0.0F, 1.0F);
    pass.SetScissorRect(viewport.x, viewport.y, viewport.width, viewport.height);
  }

  wgpu::ShaderModule create_shader(const char* label, const char* source) const {
    wgpu::ShaderSourceWGSL wgsl{};
    wgsl.code = source;
    wgpu::ShaderModuleDescriptor descriptor{};
    descriptor.label = label;
    descriptor.nextInChain = &wgsl;
    return device_.CreateShaderModule(&descriptor);
  }

  wgpu::RenderPipeline create_background_pipeline() const {
    constexpr const char* shader_source = R"(
      struct VertexOut { @builtin(position) position: vec4<f32> };
      @vertex fn vs_main(@builtin(vertex_index) index: u32) -> VertexOut {
        var positions = array<vec2<f32>, 3>(vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));
        var out: VertexOut;
        out.position = vec4(positions[index], 0.999, 1.0);
        return out;
      }
      @fragment fn fs_main(@builtin(position) p: vec4<f32>) -> @location(0) vec4<f32> {
        let cell = abs(fract(p.xy / 40.0 - 0.5) - 0.5) * 40.0;
        let grid = 1.0 - smoothstep(0.0, 0.8, min(cell.x, cell.y));
        return vec4(vec3(0.105, 0.125, 0.15) + grid * 0.023, 1.0);
      }
    )";
    wgpu::ShaderModule shader = create_shader("Viewport background WGSL", shader_source);
    wgpu::ColorTargetState target{};
    target.format = surface_format_;
    wgpu::FragmentState fragment{};
    fragment.module = shader;
    fragment.entryPoint = "fs_main";
    fragment.targetCount = 1;
    fragment.targets = &target;
    wgpu::RenderPipelineDescriptor descriptor{};
    descriptor.label = "Viewport background pipeline";
    descriptor.vertex.module = shader;
    descriptor.vertex.entryPoint = "vs_main";
    descriptor.primitive.topology = wgpu::PrimitiveTopology::TriangleList;
    descriptor.primitive.frontFace = wgpu::FrontFace::CCW;
    descriptor.primitive.cullMode = wgpu::CullMode::None;
    wgpu::DepthStencilState depth{};
    depth.format = kDepthFormat;
    depth.depthWriteEnabled = wgpu::OptionalBool::False;
    depth.depthCompare = wgpu::CompareFunction::Always;
    descriptor.depthStencil = &depth;
    descriptor.fragment = &fragment;
    return device_.CreateRenderPipeline(&descriptor);
  }

  wgpu::RenderPipeline create_scene_pipeline(wgpu::PrimitiveTopology topology, bool mesh) const {
    constexpr const char* mesh_shader = R"(
      struct SceneUniforms { mvp: mat4x4<f32>, model: mat4x4<f32>, color: vec4<f32> };
      @group(0) @binding(0) var<uniform> scene: SceneUniforms;
      struct VertexOut { @builtin(position) position: vec4<f32>, @location(0) normal: vec3<f32> };
      @vertex fn vs_main(@location(0) position: vec3<f32>, @location(1) normal: vec3<f32>) -> VertexOut {
        var out: VertexOut;
        out.position = scene.mvp * vec4(position, 1.0);
        out.normal = normalize((scene.model * vec4(normal, 0.0)).xyz);
        return out;
      }
      @fragment fn fs_main(in: VertexOut) -> @location(0) vec4<f32> {
        let light = normalize(vec3(0.45, 0.85, 0.35));
        let diffuse = max(dot(normalize(in.normal), light), 0.0);
        let rim = pow(1.0 - max(abs(in.normal.z), 0.0), 2.0);
        return vec4(scene.color.rgb * (0.38 + diffuse * 0.62) + vec3(0.12) * rim, 1.0);
      }
    )";
    constexpr const char* line_shader = R"(
      struct SceneUniforms { mvp: mat4x4<f32>, model: mat4x4<f32>, color: vec4<f32> };
      @group(0) @binding(0) var<uniform> scene: SceneUniforms;
      struct VertexOut { @builtin(position) position: vec4<f32> };
      @vertex fn vs_main(@location(0) position: vec3<f32>) -> VertexOut {
        var out: VertexOut;
        out.position = scene.mvp * vec4(position, 1.0);
        return out;
      }
      @fragment fn fs_main() -> @location(0) vec4<f32> { return scene.color; }
    )";
    wgpu::ShaderModule shader = create_shader(mesh ? "Mesh WGSL" : "Rig WGSL", mesh ? mesh_shader : line_shader);
    std::array<wgpu::VertexAttribute, 2> attributes{};
    attributes[0].format = wgpu::VertexFormat::Float32x3;
    attributes[0].offset = 0;
    attributes[0].shaderLocation = 0;
    attributes[1].format = wgpu::VertexFormat::Float32x3;
    attributes[1].offset = 0;
    attributes[1].shaderLocation = 1;
    std::array<wgpu::VertexBufferLayout, 2> layouts{};
    layouts[0].arrayStride = sizeof(float) * 3;
    layouts[0].stepMode = wgpu::VertexStepMode::Vertex;
    layouts[0].attributeCount = 1;
    layouts[0].attributes = &attributes[0];
    layouts[1].arrayStride = sizeof(float) * 3;
    layouts[1].stepMode = wgpu::VertexStepMode::Vertex;
    layouts[1].attributeCount = 1;
    layouts[1].attributes = &attributes[1];

    wgpu::ColorTargetState target{};
    target.format = surface_format_;
    wgpu::FragmentState fragment{};
    fragment.module = shader;
    fragment.entryPoint = "fs_main";
    fragment.targetCount = 1;
    fragment.targets = &target;
    wgpu::DepthStencilState depth{};
    depth.format = kDepthFormat;
    depth.depthWriteEnabled = mesh ? wgpu::OptionalBool::True : wgpu::OptionalBool::False;
    depth.depthCompare = mesh ? wgpu::CompareFunction::Less : wgpu::CompareFunction::Always;

    wgpu::RenderPipelineDescriptor descriptor{};
    descriptor.label = mesh ? "CAD mesh pipeline" : "Rig overlay pipeline";
    descriptor.vertex.module = shader;
    descriptor.vertex.entryPoint = "vs_main";
    descriptor.vertex.bufferCount = mesh ? 2 : 1;
    descriptor.vertex.buffers = layouts.data();
    descriptor.primitive.topology = topology;
    descriptor.primitive.frontFace = wgpu::FrontFace::CCW;
    descriptor.primitive.cullMode = mesh ? wgpu::CullMode::Back : wgpu::CullMode::None;
    descriptor.depthStencil = &depth;
    descriptor.fragment = &fragment;
    return device_.CreateRenderPipeline(&descriptor);
  }

  wgpu::BindGroup create_uniform_bind_group(
      const wgpu::RenderPipeline& pipeline,
      const wgpu::Buffer& buffer,
      const char* label) const {
    wgpu::BindGroupLayout layout = pipeline.GetBindGroupLayout(0);
    wgpu::BindGroupEntry entry{};
    entry.binding = 0;
    entry.buffer = buffer;
    entry.offset = 0;
    entry.size = sizeof(SceneUniforms);
    wgpu::BindGroupDescriptor descriptor{};
    descriptor.label = label;
    descriptor.layout = layout;
    descriptor.entryCount = 1;
    descriptor.entries = &entry;
    return device_.CreateBindGroup(&descriptor);
  }

  wgpu::Device device_;
  wgpu::Queue queue_;
  wgpu::TextureFormat surface_format_{wgpu::TextureFormat::Undefined};
  wgpu::RenderPipeline background_pipeline_;
  wgpu::RenderPipeline mesh_pipeline_;
  wgpu::RenderPipeline line_pipeline_;
  wgpu::Buffer mesh_uniform_buffer_;
  wgpu::Buffer bone_uniform_buffer_;
  wgpu::Buffer point_uniform_buffer_;
  wgpu::BindGroup mesh_bind_group_;
  wgpu::BindGroup bone_bind_group_;
  wgpu::BindGroup point_bind_group_;
  wgpu::Texture depth_texture_;
  wgpu::TextureView depth_view_;
  std::uint32_t depth_width_{};
  std::uint32_t depth_height_{};
};

}  // namespace cad::gpu
