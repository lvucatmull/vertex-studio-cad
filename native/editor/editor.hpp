#pragma once
#include "../assets/asset_data.hpp"
#include "imgui.h"
#include <functional>

#include <memory>
namespace studio {
struct ViewCamera;
struct RayPacket;struct RayOptions;struct RayImage;
struct SceneDrawing;
class Editor {
public:
  Engine &engine;
  AssetData asset;
  std::string assets, status = "Ready", recovery;
  std::function<void(const std::string &)> save_file, save_recovery;
  std::function<void()> open_file, restore_recovery, export_video, export_scene_glb;
  std::function<void()> import_model_file;
  bool import_options_open=false,select_imported=true,matte_conversion=false;
  char import_namespace[48]{};
  std::string import_notice;
  std::vector<unsigned char> pending_import;
  std::string pending_import_name;
  Json import_clips=Json::array();
  int import_clip_index=0;
  bool commit_import_clip(int index);
  void cancel_import_clip();
  bool import_glb(const std::vector<unsigned char>&bytes,const std::string &name);
  bool &playing;
  float tween_weight=50;
  bool tween_dragging=false;
  bool input_locked=false;
  bool controls_open=false;
  bool review_open=false,pose_ghosts=false;
  int ghost_spacing=4;
  char marker_name[121]="Review";
  bool modeling_open=false,vertex_editing=false;
  bool render_open=false,textures_open=false,lights_open=false;
  int light_selected=0;
  std::function<void()> import_texture;
  Json texture_source,shadow_mask;
  float render_ms=0;
  std::vector<std::unique_ptr<ImTextureData>> material_textures;
  ImTextureData *material_texture=nullptr;
  std::unique_ptr<ImTextureData> ray_texture;
  double ray_ms=0;
  std::function<RayImage(const RayPacket&,const RayOptions&)> gpu_raytrace;
  std::string gpu_backend="Unavailable";
  bool texture_registered=false;
  void rendering_panels();
  ImTextureRef texture_ref();
  int vertex_selected=0;
  std::array<bool,5> panel_visible{true,true,true,false,true};
  struct MenuCommand { std::string menu, label, key; bool enabled=true, selected=false; std::function<void()> run; };
  std::vector<MenuCommand> menu_commands();
  bool native_chrome=false;
  void menu_bar();
  void modeling_panel();
  bool edit_available() const { return !input_locked && !engine.drag_base && !engine.tween && !dragging && !key_dragging; }
  void character_panel();
  int constraint_source=0;
  bool constraint_offset=true;
  int constraint_type=0;
  std::vector<int> graph_joints;
  int key_joint=-1;
  bool show_rig = true, graph = false, select_only = false;
  char outliner_filter[80]{};
  float handle_scale = 1;
  int axis_space=0;
  bool move_snap=false,rotate_snap=false,drag_world=false;
  float move_step=.1f,rotate_step=15,drag_snap=0;
  std::array<bool,9> selected_channels{};
  float ring_radius_pixels = 48;
  std::array<std::vector<float>, 3> ring_depths;
  int tool = 1, channel = 5, key_frame = 0, model_choice = 0;
  bool dragging = false;
  int drag_axis = 0;
  ImVec2 drag_start{}, drag_direction{};
  int drag_tool = 0, drag_joint = 0, hover_axis = -1;
  float drag_length = 1, drag_angle = 0, drag_amount = 0;
  std::array<std::array<float, 3>, 3> drag_plane{};
  std::array<std::vector<ImVec2>, 3> rings;
  Json widgets,viewport_projection;
  Json dope_selection = Json::array(), dope_origin = Json::array();
  bool dope_dragging = false;
  ImVec2 dope_start{};
  int dope_delta = 0;
  void dope_sheet(float width,float height=108);
  bool key_dragging = false;
  int key_origin = 0;
  float key_value = 0, key_range = 1;
  ImVec2 key_start{};
  bool key_graph = false;
  bool compare_curves = true, tangent_dragging = false;
  int tangent_side = 1;
  std::vector<ImVec2> points;
  std::vector<std::array<ImVec2, 3>> axes;
  explicit Editor(Engine &e, std::string directory) : engine(e), assets(std::move(directory)), playing(e.playing) {}
  void new_shot(const std::string &model);
  void load_project(const Json &project);
  void wave();
  void lamp();
  void camera_panel();
  int selected_camera=-1,view_camera=-1;
  bool resolution_gate=true,camera_open=false,camera_editing=false;
  int lamp_approach=100,lamp_apex=142,lamp_landing=166;
  bool command(const Json &c);
  void draw(float delta);
  void render_scene(ImDrawList&,ImDrawData&,int width,int height);
  Json state() const;
  Json framing() const;

private:
  void set_tool(int mode);
  void toolbar_panel(float w, float top);
  void toolbox_panel(float top, float height);
  void outliner_panel(float x, float top, float width, float height);
  void channels_panel(float x, float top, float width, float height, bool embedded=false);
  void settings_panel(float x, float y, float width, float height, bool embedded=false);
  void timeline_panel(float w, float y, float height);
  void view_panel(float x, float y, float width, float height);
  void viewport(ImVec2 size);
  SceneDrawing paint_scene(ImDrawList*,const ViewCamera&,bool telemetry);
  void remember(const char *name);
};
} // namespace studio
