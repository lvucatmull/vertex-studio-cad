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

#include "../../native/core/engine.hpp"
#include "../../native/core/glb.hpp"
#include "../../native/core/skinning.hpp"
#include "../../native/editor/editor.hpp"
#include "../../native/editor/theme.hpp"
#include "cad_kernel.hpp"
#include "cgltf.h"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_wgpu.h"
#include "imgui_internal.h"
#include "../../native/core/export.hpp"
#include "morph_library.hpp"
#include "webgpu_renderer.hpp"
#include <memory>

namespace {
studio::Engine engine;
std::unique_ptr<studio::Editor> shared_editor;
bool shared_ui = false;
auto &document = engine.document;
bool studio_ready = false;
std::string studio_error;
int &selected_joint = engine.selected;
studio::Json projected_axes = studio::Json::array();
std::array<std::array<float, 2>, 64> screen_points{};

#include "../../native/editor/view_math.hpp"

#include "legacy_mesh_asset.hpp"

struct AppState {
  GLFWwindow *window{};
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
  unsigned long long rendered_frames=0;
  ViewportRect viewport{};
};

AppState *active_app = nullptr;
struct SceneExport {
  studio::Document original;
  bool playing;
  studio::ExportSequence sequence;
  int width,height,rendered=0;
  bool gpu_complete=false;
  wgpu::Surface surface;
  wgpu::Texture depth;
  SceneExport(int w,int h):original(document),playing(engine.playing),sequence(document.end,document.fps),width(w),height(h){}
};
std::unique_ptr<SceneExport> scene_export;
studio::Json export_info(){
  if(!scene_export)return {{"error","No active scene export"}};
  auto &s=*scene_export;
  studio::Json info={{"total",s.sequence.count()},{"fps",s.sequence.fps()},{"complete",s.sequence.complete()},{"gpuComplete",s.gpu_complete},{"renderedFrame",s.rendered},{"meshProbe",shared_editor->asset.probes()},{"framing",shared_editor->framing()}};
  if(!s.sequence.complete()){info["frame"]=s.sequence.frame();info["timestampUs"]=s.sequence.timestamp_us();info["durationUs"]=s.sequence.duration_us();}
  if(!studio_error.empty())info["error"]=studio_error;
  return info;
}

wgpu::Adapter request_adapter(wgpu::Instance &instance) {
  wgpu::Adapter acquired_adapter;
  wgpu::RequestAdapterOptions options{};
  auto callback = [&](wgpu::RequestAdapterStatus status, wgpu::Adapter adapter,
                      wgpu::StringView message) {
    if (status != wgpu::RequestAdapterStatus::Success) {
      std::fprintf(stderr, "WebGPU adapter request failed: %.*s\n",
                   static_cast<int>(message.length), message.data);
      return;
    }
    acquired_adapter = std::move(adapter);
  };
  const wgpu::Future future =
      instance.RequestAdapter(&options, wgpu::CallbackMode::WaitAnyOnly, callback);
  const wgpu::WaitStatus wait_status = instance.WaitAny(future, UINT64_MAX);
  if (wait_status != wgpu::WaitStatus::Success)
    std::fprintf(stderr, "WebGPU adapter wait failed\n");
  return acquired_adapter;
}

wgpu::Device request_device(wgpu::Instance &instance, wgpu::Adapter &adapter) {
  wgpu::DeviceDescriptor descriptor{};
  descriptor.SetDeviceLostCallback(
      wgpu::CallbackMode::AllowSpontaneous,
      [](const wgpu::Device &, wgpu::DeviceLostReason reason, wgpu::StringView message) {
        std::fprintf(stderr, "WebGPU device lost (%d): %.*s\n", static_cast<int>(reason),
                     static_cast<int>(message.length), message.data);
      });
  descriptor.SetUncapturedErrorCallback(
      [](const wgpu::Device &, wgpu::ErrorType type, wgpu::StringView message) {
        std::fprintf(stderr, "WebGPU validation error (%d): %.*s\n", static_cast<int>(type),
                     static_cast<int>(message.length), message.data);
      });
  wgpu::Device acquired_device;
  auto callback = [&](wgpu::RequestDeviceStatus status, wgpu::Device device,
                      wgpu::StringView message) {
    if (status != wgpu::RequestDeviceStatus::Success) {
      std::fprintf(stderr, "WebGPU device request failed: %.*s\n", static_cast<int>(message.length),
                   message.data);
      return;
    }
    acquired_device = std::move(device);
  };
  const wgpu::Future future =
      adapter.RequestDevice(&descriptor, wgpu::CallbackMode::WaitAnyOnly, callback);
  const wgpu::WaitStatus wait_status = instance.WaitAny(future, UINT64_MAX);
  if (wait_status != wgpu::WaitStatus::Success)
    std::fprintf(stderr, "WebGPU device wait failed\n");
  return acquired_device;
}

bool initialize_webgpu(AppState &app, int width, int height) {
  wgpu::InstanceDescriptor instance_descriptor{};
  static constexpr wgpu::InstanceFeatureName timed_wait_any =
      wgpu::InstanceFeatureName::TimedWaitAny;
  instance_descriptor.requiredFeatureCount = 1;
  instance_descriptor.requiredFeatures = &timed_wait_any;
  app.instance = wgpu::CreateInstance(&instance_descriptor);
  if (!app.instance)
    return false;

  wgpu::Adapter adapter = request_adapter(app.instance);
  if (!adapter)
    return false;
  ImGui_ImplWGPU_DebugPrintAdapterInfo(adapter.Get());
  app.device = request_device(app.instance, adapter);
  if (!app.device)
    return false;
  app.queue = app.device.GetQueue();

  wgpu::EmscriptenSurfaceSourceCanvasHTMLSelector canvas_source{};
  canvas_source.selector = "#canvas";
  wgpu::SurfaceDescriptor surface_descriptor{};
  surface_descriptor.label = "Vertex Studio canvas surface";
  surface_descriptor.nextInChain = &canvas_source;
  app.surface = app.instance.CreateSurface(&surface_descriptor);
  if (!app.surface)
    return false;

  wgpu::SurfaceCapabilities capabilities{};
  if (app.surface.GetCapabilities(adapter, &capabilities) != wgpu::Status::Success ||
      capabilities.formatCount == 0) {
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
  if (!app.renderer.initialize(app.device, app.queue, app.surface_configuration.format))
    return false;
  app.renderer.resize(app.surface_width, app.surface_height);
  app.asset.initialize(app.device, app.queue);
  return true;
}

void resize_surface(AppState &app, int width, int height) {
  width = std::max(1, width);
  height = std::max(1, height);
  if (width == app.surface_width && height == app.surface_height)
    return;
  app.surface_width = width;
  app.surface_height = height;
  app.surface_configuration.width = static_cast<std::uint32_t>(width);
  app.surface_configuration.height = static_cast<std::uint32_t>(height);
  app.surface.Configure(&app.surface_configuration);
  app.renderer.resize(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height));
}

const char *kAssetPaths[] = {
    "/assets/meshes/industrial-robot-arm-rigged.glb",
    "/assets/meshes/quadruped-robot-rigged.glb",
    "/assets/meshes/portfolio-human-rigged.glb",
};

const char *kAssetLabels[] = {"Parametric CAD Part", "Industrial Robot Arm", "Quadruped Robot"};
const char *kMorphLabels[] = {"Linear blend", "RBF handles", "Lattice FFD"};

void rebuild_cad(AppState &app) {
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
  if (app.cad_parameters.through_hole)
    controls.push_back({"Hole_Axis_CTRL", {0, top + 0.04F, 0}, 0});
  app.asset.set_rig_points(std::move(controls));
  ++app.cad_revision;
}

void load_asset(AppState &app, int index) {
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
  ImGuiStyle &style = ImGui::GetStyle();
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
  auto &colors = style.Colors;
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

ViewportRect draw_ui(AppState &app, float delta) {
  if (shared_ui) {
    shared_editor->draw(delta);
    return {0, 0, int(ImGui::GetIO().DisplaySize.x), int(ImGui::GetIO().DisplaySize.y)};
  }
  auto &io = ImGui::GetIO();
  if (ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
    app.camera_yaw += io.MouseDelta.x * 0.006f;
    app.camera_pitch = std::clamp(app.camera_pitch + io.MouseDelta.y * 0.006f, -1.25f, 1.25f);
  }
  if (io.MouseWheel)
    app.camera_distance = std::clamp(app.camera_distance - io.MouseWheel * 0.4f, 2.f, 16.f);
  document.camera = {app.camera_yaw, app.camera_pitch, app.camera_distance};
  if (ImGui::IsMouseReleased(ImGuiMouseButton_Right) || io.MouseWheel)
    EM_ASM({ parent.postMessage({type : "studio-camera"}, location.origin); });
  return {0, 0, int(io.DisplaySize.x), int(io.DisplaySize.y)};
}

void render_asset(const AppState &app, const wgpu::RenderPassEncoder &pass, ViewportRect viewport) {
  if (viewport.width <= 0 || viewport.height <= 0)
    return;
  const cad::gpu::Viewport gpu_viewport{
      static_cast<std::uint32_t>(std::clamp(viewport.x, 0, app.surface_width - 1)),
      static_cast<std::uint32_t>(std::clamp(viewport.y, 0, app.surface_height - 1)),
      static_cast<std::uint32_t>(std::clamp(
          viewport.width, 1, app.surface_width - std::clamp(viewport.x, 0, app.surface_width - 1))),
      static_cast<std::uint32_t>(
          std::clamp(viewport.height, 1,
                     app.surface_height - std::clamp(viewport.y, 0, app.surface_height - 1))),
  };

  const Vec3 center = app.asset.center();
  const float cos_pitch = std::cos(app.camera_pitch);
  const Vec3 eye{
      center.x + std::sin(app.camera_yaw) * cos_pitch * app.camera_distance,
      center.y + std::sin(app.camera_pitch) * app.camera_distance,
      center.z + std::cos(app.camera_yaw) * cos_pitch * app.camera_distance,
  };
  const Mat4 view = look_at(eye, center, {0, 1, 0});
  const Mat4 projection = perspective(
      43.0F * kPi / 180.0F,
      static_cast<float>(viewport.width) / static_cast<float>(viewport.height), 0.01F, 100.0F);
  const Mat4 model = rotate_y(0.0F);
  const Mat4 mvp = multiply(projection, multiply(view, model));
  for (size_t i = 0; i < document.world.size(); i++) {
    auto p = studio::point(document.world[i], {0, 0, 0});
    float w = mvp.value[3] * p[0] + mvp.value[7] * p[1] + mvp.value[11] * p[2] + mvp.value[15];
    auto q = studio::point(mvp.value, p);
    screen_points[i] = {float(viewport.x) + (q[0] / w + 1) * viewport.width / 2,
                        float(viewport.y) + (1 - q[1] / w) * viewport.height / 2};
  }
  if (ImGui::IsMouseClicked(0)) {
    auto mouse = ImGui::GetIO().MousePos;
    float best = 28;
    int picked = -1;
    for (size_t i = 0; i < document.world.size(); i++) {
      float d = std::hypot(screen_points[i][0] - mouse.x, screen_points[i][1] - mouse.y);
      if (d < best) {
        best = d;
        picked = int(i);
      }
    }
    if (picked >= 0) {
      selected_joint = picked;
      EM_ASM(
          { parent.postMessage({type : "studio-select", joint : $0}, location.origin); }, picked);
    }
  }

  app.renderer.prepare_scene(mvp.value, model.value, app.show_rig_points);
  projected_axes = studio::Json::array();
  auto project = [&](std::array<float, 3> p) {
    float w = mvp.value[3] * p[0] + mvp.value[7] * p[1] + mvp.value[11] * p[2] + mvp.value[15];
    auto q = studio::point(mvp.value, p);
    return std::array<float, 2>{float(viewport.x) + (q[0] / w + 1) * viewport.width / 2,
                                float(viewport.y) + (1 - q[1] / w) * viewport.height / 2};
  };
  for (auto &p : studio::evaluated_rig(document)) {
    studio::Json axes = studio::Json::array();
    for (auto &v : p.axes) {
      auto tip = p.position;
      for (int a = 0; a < 3; a++)
        tip[a] += v[a] * app.camera_distance * .12f;
      axes.push_back(project(tip));
    }
    projected_axes.push_back(axes);
  }
  auto payload = studio::Json{{"type", "studio-screen"},
                              {"points", screen_points},
                              {"axes", projected_axes},
                              {"frame", document.frame},
                              {"selected", selected_joint}}
                     .dump();
  EM_ASM({ parent.postMessage(JSON.parse(UTF8ToString($0)), location.origin); }, payload.c_str());
  app.renderer.draw_background(pass, gpu_viewport);
  app.renderer.draw_mesh(pass, gpu_viewport, app.asset.position_buffer(), app.asset.normal_buffer(),
                         app.asset.index_buffer(), app.asset.index_count());
  if (app.show_rig_points) {
    app.renderer.draw_rig(pass, gpu_viewport, app.asset.rig_line_buffer(),
                          app.asset.rig_line_vertex_count(), app.asset.rig_point_buffer(),
                          app.asset.rig_point_vertex_count());
  }
}

void frame(void *user_data) {
  auto &app = *static_cast<AppState *>(user_data);
  const double now = glfwGetTime();
  const float delta_time = static_cast<float>(std::min(0.1, now - app.last_time));
  app.last_time = now;
  glfwPollEvents();
  // The iframe can be smaller than GLFW's startup size. Keep projected rig
  // coordinates and native pointer input in the same logical CSS pixels.
  double css_width=0, css_height=0;
  emscripten_get_element_css_size("body",&css_width,&css_height);
  int window_width=0, window_height=0;
  glfwGetWindowSize(app.window,&window_width,&window_height);
  if(css_width>0 && css_height>0 &&
     (window_width!=int(css_width) || window_height!=int(css_height)))
    glfwSetWindowSize(app.window,int(css_width),int(css_height));

  ImGui_ImplWGPU_NewFrame();
  ImGui_ImplGlfw_NewFrame();
  ImGui::NewFrame();
  const ViewportRect viewport = draw_ui(app, delta_time);
  ImGui::Render();

  int display_width = 0;
  int display_height = 0;
  glfwGetFramebufferSize(app.window, &display_width, &display_height);
  if (display_width <= 0 || display_height <= 0)
    return;
  resize_surface(app, display_width, display_height);

  wgpu::SurfaceTexture surface_texture{};
  app.surface.GetCurrentTexture(&surface_texture);
  const auto surface_status =
      static_cast<WGPUSurfaceGetCurrentTextureStatus>(surface_texture.status);
  if (ImGui_ImplWGPU_IsSurfaceStatusError(surface_status)) {
    std::fprintf(stderr, "WebGPU surface acquisition failed: %d\n",
                 static_cast<int>(surface_texture.status));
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
  if (!shared_ui)
    render_asset(app, pass, viewport);
  ImGui_ImplWGPU_RenderDrawData(ImGui::GetDrawData(), pass.Get());
  pass.End();

  wgpu::CommandBufferDescriptor command_buffer_descriptor{};
  wgpu::CommandBuffer command_buffer = encoder.Finish(&command_buffer_descriptor);
  app.queue.Submit(1, &command_buffer);
  ++app.rendered_frames;
}

} // namespace
#include "../../native/core/raytrace.hpp"
extern "C" {
EMSCRIPTEN_KEEPALIVE const char *studio_state() {
  if(!studio_ready)return "{\"ready\":false,\"error\":\"Initializing WebGPU\"}";
  static std::string result;
  auto state = shared_ui ? shared_editor->state() : engine.state();
  if (!shared_ui)
    state["screenAxes"] = projected_axes;
  state["ready"] = studio_ready;
  state["renderSerial"] = active_app->rendered_frames;
  state["exporting"] = bool(scene_export);
  state["error"] = studio_error;
  if (!shared_ui) {
    state["meshProbe"] = active_app->asset.mesh_probe();
    state["screen"] = studio::Json::array();
    for (size_t i = 0; i < document.joints.size(); i++)
      state["screen"].push_back(screen_points[i]);
  }
  result = state.dump();
  return result.c_str();
}
EMSCRIPTEN_KEEPALIVE const char *studio_import_glb(const unsigned char *bytes,int length,const char *name){
  try{
    if(!shared_editor||scene_export||length<1||length>8*1024*1024)throw std::runtime_error("Choose a static GLB up to 8 MB while the editor is idle");
    if(!shared_editor->import_glb(std::vector<unsigned char>(bytes,bytes+length),name))throw std::runtime_error(shared_editor->status);
    studio_error.clear();
  }catch(const std::exception&e){studio_error=e.what();}
  return studio_state();
}
EMSCRIPTEN_KEEPALIVE const char *studio_command(const char *input) {
  if(!studio_ready)return studio_state();
  if(scene_export){studio_error="Finish the current export before editing";return studio_state();}
  if (shared_ui) {
    try {
      auto cmd = studio::Json::parse(input);
      if (cmd.at("op") == "load")
        shared_editor->load_project(cmd.at("data"));
      else if (cmd.at("op") == "new")
        shared_editor->new_shot(cmd.at("model"));
      else
        if(!shared_editor->command(cmd))throw std::runtime_error(shared_editor->status);
      studio_error.clear();
    } catch (const std::exception &e) {
      studio_error = e.what();
    }
    return studio_state();
  }
  try {
    auto cmd = studio::Json::parse(input);
    if (cmd.at("op") == "select") {
      engine.command(cmd);
    } else {
      if (cmd.at("op") == "new" ||
          (cmd.at("op") == "load" && cmd.at("data").at("model") != document.model)) {
        std::string model = cmd.at("op") == "new"
                                ? cmd.value("model", std::string("industrial-robot-arm-rigged"))
                                : cmd.at("data").at("model").get<std::string>();
        if (model != "industrial-robot-arm-rigged" && model != "portfolio-human-rigged")
          throw std::runtime_error("Unsupported model");
        studio::Document candidate;
        candidate.model = model;
        // Validate against the target skeleton before replacing the active scene.
        MeshAsset temporary;
        temporary.initialize(active_app->device, active_app->queue);
        temporary.load(model == "portfolio-human-rigged" ? kAssetPaths[2] : kAssetPaths[0]);
        candidate.initialize(temporary.bind_joints());
        candidate.model = model;
        if (cmd.at("op") == "load")
          candidate.load(cmd.at("data"));
        load_asset(*active_app, model == "portfolio-human-rigged" ? 3 : 1);
        document = std::move(candidate);
        selected_joint = 0;
      } else
        engine.command(cmd);
      active_app->asset.apply_pose(document);
      active_app->camera_yaw = document.camera[0];
      active_app->camera_pitch = document.camera[1];
      active_app->camera_distance = document.camera[2];
    }
    studio_error.clear();
  } catch (const std::exception &e) {
    studio_error = e.what();
  }
  return studio_state();
}
EMSCRIPTEN_KEEPALIVE const char *studio_export_info(){
  static std::string result;result=export_info().dump();return result.c_str();
}
EMSCRIPTEN_KEEPALIVE const char *studio_export_begin(int width,int height){
  try{
    if(!shared_ui||scene_export||!shared_editor->edit_available())throw std::runtime_error("Finish the current edit before exporting");
    if(width<16||height<16||width>4096||height>4096)throw std::runtime_error("Invalid scene output size");
    auto next=std::make_unique<SceneExport>(width,height);
    wgpu::EmscriptenSurfaceSourceCanvasHTMLSelector source{};source.selector="#export-canvas";
    wgpu::SurfaceDescriptor descriptor{};descriptor.nextInChain=&source;next->surface=active_app->instance.CreateSurface(&descriptor);
    auto config=active_app->surface_configuration;config.width=width;config.height=height;config.usage=wgpu::TextureUsage::RenderAttachment|wgpu::TextureUsage::CopySrc;
    next->surface.Configure(&config);
    wgpu::TextureDescriptor depth{};depth.size={unsigned(width),unsigned(height),1};depth.format=cad::gpu::WebGpuRenderer::kDepthFormat;depth.usage=wgpu::TextureUsage::RenderAttachment;
    next->depth=active_app->device.CreateTexture(&depth);
    scene_export=std::move(next);engine.playing=false;shared_editor->input_locked=true;studio_error.clear();
  }catch(const std::exception &e){studio_error=e.what();static std::string failure;failure=studio::Json{{"error",studio_error}}.dump();return failure.c_str();}
  return studio_export_info();
}
EMSCRIPTEN_KEEPALIVE int studio_export_render(int frame){
  try{
    if(!scene_export||frame!=scene_export->sequence.frame())throw std::runtime_error("Out-of-order scene render");
    auto &s=*scene_export;s.gpu_complete=false;
    if(!shared_editor->command({{"op","seek"},{"frame",frame}}))throw std::runtime_error(shared_editor->status);
    wgpu::SurfaceTexture target{};s.surface.GetCurrentTexture(&target);
    if(ImGui_ImplWGPU_IsSurfaceStatusError(static_cast<WGPUSurfaceGetCurrentTextureStatus>(target.status))||ImGui_ImplWGPU_IsSurfaceStatusSubOptimal(static_cast<WGPUSurfaceGetCurrentTextureStatus>(target.status)))throw std::runtime_error("Cannot acquire scene render target");
    ImDrawList list(ImGui::GetDrawListSharedData());ImDrawData data;
    shared_editor->render_scene(list,data,s.width,s.height);
    auto view=target.texture.CreateView();auto depth_view=s.depth.CreateView();
    wgpu::RenderPassColorAttachment color{};color.view=view;color.loadOp=wgpu::LoadOp::Clear;color.storeOp=wgpu::StoreOp::Store;color.clearValue={24./255,30./255,38./255,1};
    wgpu::RenderPassDepthStencilAttachment depth{};depth.view=depth_view;depth.depthLoadOp=wgpu::LoadOp::Clear;depth.depthStoreOp=wgpu::StoreOp::Store;depth.depthClearValue=1;depth.stencilLoadOp=wgpu::LoadOp::Undefined;depth.stencilStoreOp=wgpu::StoreOp::Undefined;
    wgpu::RenderPassDescriptor descriptor{};descriptor.colorAttachmentCount=1;descriptor.colorAttachments=&color;descriptor.depthStencilAttachment=&depth;
    auto encoder=active_app->device.CreateCommandEncoder();auto pass=encoder.BeginRenderPass(&descriptor);
    ImGui_ImplWGPU_RenderDrawData(&data,pass.Get());pass.End();auto commands=encoder.Finish();active_app->queue.Submit(1,&commands);s.rendered=frame;
    active_app->queue.OnSubmittedWorkDone(wgpu::CallbackMode::AllowSpontaneous,[](wgpu::QueueWorkDoneStatus status,wgpu::StringView){
      if(!scene_export)return;
      scene_export->gpu_complete=status==wgpu::QueueWorkDoneStatus::Success;
      if(scene_export->gpu_complete)EM_ASM({window.studioExportFrameResolve?.();});
      else EM_ASM({window.studioExportFrameReject?.(new Error('WebGPU scene submission failed'));});
    });
    return 1;
  }catch(const std::exception &e){studio_error=e.what();return 0;}
}
EMSCRIPTEN_KEEPALIVE const char *studio_export_accept(int frame){
  try{
    if(!scene_export||!scene_export->gpu_complete||scene_export->rendered!=frame)throw std::runtime_error("Scene frame has not completed on the GPU");
    scene_export->sequence.accept(frame);studio_error.clear();shared_editor->status="Exporting scene "+std::to_string(scene_export->sequence.accepted())+" / "+std::to_string(scene_export->sequence.count());
  }catch(const std::exception &e){studio_error=e.what();}
  return studio_export_info();
}
EMSCRIPTEN_KEEPALIVE const char *studio_export_end(){
  if(scene_export){
    const bool complete=scene_export->sequence.complete();engine.document=std::move(scene_export->original);engine.playing=scene_export->playing;shared_editor->asset.pose(engine.document);shared_editor->input_locked=false;
    scene_export->surface.Unconfigure();scene_export.reset();shared_editor->status=complete?"Exported scene video":"Scene export interrupted";
  }
  return studio_state();
}
}

EM_ASYNC_JS(double, compute_ray, (const float* f,int fs,const float* n,int ns,const float* p,int ps,const float* l,int ls,const unsigned* t,int ts,unsigned char* out,int bytes), {
 try{
  const packet=()=>[HEAPF32.subarray(f/4,f/4+fs),HEAPF32.subarray(n/4,n/4+ns),HEAPF32.subarray(p/4,p/4+ps),HEAPF32.subarray(l/4,l/4+ls),HEAPU32.subarray(t/4,t/4+ts)];
  const result=new Uint8Array(bytes);const ms=await window.studioComputeRay(packet,result);HEAPU8.set(result,out);return ms;
 }catch(e){window.studioRayFailure=e.message;console.error(e);return -1;}
});
int main() {
  if (glfwInit() == GLFW_FALSE)
    return 1;
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
  GLFWwindow *window = glfwCreateWindow(1440, 900, "Vertex Studio Native WASM", nullptr, nullptr);
  if (window == nullptr)
    return 2;

  static AppState app;
  active_app = &app;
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
  ImGuiIO &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  apply_technical_style();
  studio::ui::apply_theme("/assets/fonts/InterVariable.ttf");
  ImGui_ImplGlfw_InitForOther(window, true);
  ImGui_ImplGlfw_InstallEmscriptenCallbacks(window, "#canvas");
  ImGui_ImplWGPU_InitInfo init_info{};
  init_info.Device = app.device.Get();
  init_info.NumFramesInFlight = 3;
  init_info.RenderTargetFormat = static_cast<WGPUTextureFormat>(app.surface_configuration.format);
  init_info.DepthStencilFormat =
      static_cast<WGPUTextureFormat>(cad::gpu::WebGpuRenderer::kDepthFormat);
  if (!ImGui_ImplWGPU_Init(&init_info))
    return 4;

  app.last_time = glfwGetTime();
  load_asset(app, 1);
  document.initialize(app.asset.bind_joints());
  app.asset.apply_pose(document);
  document.camera = {app.camera_yaw, app.camera_pitch, app.camera_distance};
  shared_ui = EM_ASM_INT({ return !new URLSearchParams(location.search).has('legacy'); });
  if (shared_ui) {
    shared_editor = std::make_unique<studio::Editor>(engine, "/assets/meshes");
    shared_editor->gpu_backend="WebGPU compute WGSL (explicit failure, no CPU fallback)";
    shared_editor->gpu_raytrace=[](const studio::RayPacket &p,const studio::RayOptions &o){
      studio::RayImage image{o.width,o.height,std::vector<unsigned char>(size_t(o.width)*o.height*4),0};
      image.milliseconds=compute_ray(p.faces.data(),p.faces.size(),p.nodes.data(),p.nodes.size(),p.parameters.data(),p.parameters.size(),p.lights.data(),p.lights.size(),p.texture.data(),p.texture.size(),image.rgba.data(),image.rgba.size());
      if(image.milliseconds<0)throw std::runtime_error("WebGPU compute failed; see export error and browser diagnostics; choose CPU explicitly");return image;
    };

    shared_editor->new_shot("industrial-robot-arm-rigged");
    shared_editor->platform_dark=[](){return bool(EM_ASM_INT({return matchMedia('(prefers-color-scheme: dark)').matches;}));};
    shared_editor->save_preferences=[](const std::string &text){
      int ok=EM_ASM_INT({try{localStorage.setItem('studio-workspace-preferences-v1',UTF8ToString($0));return 1;}catch(e){return 0;}},text.c_str());
      if(!ok)throw std::runtime_error("Browser storage is unavailable");
    };
    try{const char *stored=emscripten_run_script_string("(()=>{try{return localStorage.getItem('studio-workspace-preferences-v1')||'{}';}catch(e){return '{}';}})()");shared_editor->load_preferences(studio::Json::parse(stored));}catch(const std::exception&e){shared_editor->status=std::string("Preferences reset: ")+e.what();}
    shared_editor->save_file = [](const std::string &text) {
      EM_ASM({ window.studioSave(UTF8ToString($0)); }, text.c_str());
    };
    shared_editor->save_recovery = [](const std::string &text) {
      EM_ASM({ localStorage.setItem('studio-imgui-recovery', UTF8ToString($0)); }, text.c_str());
    };
    shared_editor->open_file = []() { EM_ASM({ window.studioOpen(); }); };
    shared_editor->restore_recovery = []() { EM_ASM({ window.studioRestore(); }); };
    shared_editor->import_texture = []() { EM_ASM({ window.studioImportTexture(); }); };
    shared_editor->import_model_file = []() { EM_ASM({ window.studioImportModel(); }); };
    shared_editor->export_video = []() { EM_ASM({ window.studioExport(); }); };
    shared_editor->export_scene_glb = []() {
      try {
        auto &a=shared_editor->asset;a.pose(engine.document);
        auto bytes=studio::export_glb(engine.document,{a.rest,a.normals,a.indices,a.owners,a.weights,a.colors});
        int ok=EM_ASM_INT({return window.studioDownloadGlb($0,$1);},bytes.data(),bytes.size());
        shared_editor->status=ok?"Exported scene GLB":"GLB download failed";
      }catch(const std::exception &e){shared_editor->status=std::string("GLB export failed: ")+e.what();}
    };
  }
  studio_ready = true;
  EM_ASM({
    window.studioReady = true;
    parent.postMessage({type : "studio-ready"}, location.origin);
    const loading = document.getElementById("loading");
    if (loading)
      loading.remove();
    document.getElementById("runtime-status").textContent = "C++ Dear ImGui is ready with WebGPU.";
  });
  emscripten_set_main_loop_arg(frame, &app, 0, true);
  return 0;
}
