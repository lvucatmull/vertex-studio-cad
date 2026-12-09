#include "editor.hpp"
#include "editor_palette.hpp"
#include <algorithm>
#include <cstdio>
#include <tuple>
namespace studio {
void Editor::remember(const char *name) {
  auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
  widgets[name] = {a.x, a.y, b.x - a.x, b.y - a.y};
}
bool Editor::command(const Json &c) {
  try {
    if(preferences_command(c))return true;
    if(c.at("op")=="importError"){auto message=c.at("message").get<std::string>();if(message!="Import canceled")import_notice=message;throw std::runtime_error(message);}
    if(c.at("op")=="textureError")throw std::runtime_error(c.at("message").get<std::string>());
    engine.command(c);
    engine.selected=std::clamp(engine.selected,0,int(engine.document.joints.size())-1);
    asset.pose(engine.document);
    status = "Pose evaluated";
    if (c.at("op") != "seek" && c.at("op") != "select" && c.at("op") != "drag" &&
        c.at("op") != "tick" && save_recovery)
      save_recovery(engine.document.save().dump());
    return true;
  } catch (const std::exception &e) {
    status = e.what();return false;
  }
}
bool Editor::import_glb(const std::vector<unsigned char>&bytes,const std::string &name){
 try{
  if(!edit_available())throw std::runtime_error("Finish the current edit or export before importing");
  if(!engine.document.draft.empty())throw std::runtime_error("Record or revert unrecorded channels before importing");
  auto clips=inspect_glb_clips(bytes);
  if(clips.size()>1){import_notice.clear();pending_import=bytes;pending_import_name=name;import_clips=clips;import_clip_index=0;status="Choose source clip";return true;}
  pending_import=bytes;pending_import_name=name;return commit_import_clip(-1);
 }catch(const std::exception&e){status=e.what();import_notice=status;return false;}
}
void Editor::cancel_import_clip(){import_notice.clear();pending_import.clear();pending_import_name.clear();import_clips=Json::array();status="Import canceled";}
bool Editor::commit_import_clip(int index){
 try{
  if(!edit_available())throw std::runtime_error("Finish the current edit or export before importing");
  if(!engine.document.draft.empty())throw std::runtime_error("Record or revert unrecorded channels before importing");
  auto mesh=parse_static_glb(pending_import,pending_import_name,engine.document.fps,matte_conversion,index);
  if(import_namespace[0])mesh["name"]=std::string(import_namespace)+":"+mesh.at("name").get<std::string>();
  int imported_root=int(engine.document.joints.size());
  if(!command({{"op","importModel"},{"mesh",mesh}})){import_notice=status;return false;}
  if(select_imported){engine.selected=imported_root;selected_camera=-1;outliner_filter[0]=0;}
  pending_import.clear();pending_import_name.clear();import_clips=Json::array();
  import_notice=mesh.value("materialConversion",std::string());status="Imported "+engine.document.joints[imported_root].name+(mesh.contains("rig")?" (embedded rig/clip GLB)":" (embedded static GLB)");return true;
 }catch(const std::exception&e){status=e.what();import_notice=status;return false;}
}
void Editor::new_shot(const std::string &model) {
  joint_create_mode=false;
  cancel_import_clip();import_notice.clear();
  selected_camera=view_camera=-1;camera_open=false;
  AssetData next;
  next.load(assets + "/" + model + ".glb");
  Document document;
  document.initialize(next.joints);
  document.vertex_count=int(next.rest.size()/3);
  document.model = model;
  document.camera = {.72f, .28f, std::max(2.5f, next.radius * 3.1f)};
  engine.document = std::move(document);
  vertex_selected=0;
  engine.selected = 0;
  engine.drag_base.reset();
  asset = std::move(next);
  engine.playback_range = {1, engine.document.end};
  engine.playback_cursor.reset();
  playing = false;
  dope_dragging=tangent_dragging=false;
  dope_selection=Json::array();
  dragging = key_dragging = false;
  key_frame = 0; graph_joints.clear();engine.tween.reset();tween_dragging=false;
  model_choice = model == "lamp-stage-rigged" ? 2 : model == "portfolio-human-rigged" ? 1 : 0;
  status = "Ready";
  asset.pose(engine.document);
}
void Editor::load_project(const Json &data) {
  joint_create_mode=false;
  std::string model = data.at("model");
  if (model != "portfolio-human-rigged" && model != "industrial-robot-arm-rigged" && model != "lamp-stage-rigged")
    throw std::runtime_error("Unsupported model");
  selected_camera=view_camera=-1;camera_open=false;
  AssetData next;
  next.load(assets + "/" + model + ".glb");
  Document doc;
  doc.model = model;
  doc.initialize(next.joints);
  doc.vertex_count=int(next.rest.size()/3);
  doc.load(data);
  next.pose(doc);
  engine.document = std::move(doc);
  cancel_import_clip();import_notice.clear();
  vertex_selected=0;
  engine.selected = 0;
  engine.drag_base.reset();
  asset = std::move(next);
  engine.playback_range = {1, engine.document.end};
  engine.playback_cursor.reset();
  playing = dragging = key_dragging = false;
  dope_dragging=tangent_dragging=false;
  dope_selection=Json::array();graph_joints.clear();engine.tween.reset();tween_dragging=false;
  model_choice = model == "lamp-stage-rigged" ? 2 : model == "portfolio-human-rigged" ? 1 : 0;
  status = "Opened project";
}
void Editor::wave() {
  new_shot("portfolio-human-rigged");
  command({{"op", "shot"}, {"name", "Human wave"}, {"end", 48}});
  command({{"op", "poseKey"}});
  command({{"op", "seek"}, {"frame", 24}});
  for (auto entry : std::vector<std::tuple<std::string, int, float>>{{"Spine_JNT", 4, 35},
                                                                     {"RightShoulder_JNT", 5, -125},
                                                                     {"RightElbow_JNT", 5, -40},
                                                                     {"LeftHip_JNT", 3, 15},
                                                                     {"LeftKnee_JNT", 3, -25},
                                                                     {"Head_JNT", 5, 8}}) {
    auto [name, c, v] = entry;
    for (size_t j = 0; j < engine.document.joints.size(); j++)
      if (engine.document.joints[j].name == name)
        command({{"op", "poseValue"}, {"joint", j}, {"channel", c}, {"value", v}});
  }
  command({{"op", "poseKey"}});
  command({{"op", "seek"}, {"frame", 48}});
  for (size_t j = 0; j < engine.document.joints.size(); j++)
    if (engine.document.joints[j].name == "RightElbow_JNT")
      command({{"op", "poseValue"}, {"joint", j}, {"channel", 5}, {"value", -85}});
  command({{"op", "poseKey"}});
  command({{"op", "seek"}, {"frame", 24}});
  engine.selected = 6;
}
Json Editor::state() const {
  auto s = engine.state();
  s["viewportProjection"]=viewport_projection;
  s["framing"]=framing();s["rendering"]=engine.document.rendering;
  s["selectedCamera"]=selected_camera;s["viewCamera"]=view_camera;s["resolutionGate"]=resolution_gate;
  s["widgets"] = widgets;s["importClips"]=import_clips;s["importClipIndex"]=import_clip_index;
  s["axisSpace"]=axis_space; s["moveSnap"]=move_snap;s["rotateSnap"]=rotate_snap;s["selectedChannels"]=selected_channels;
  s["keySelection"] = dope_selection;
  s["compareCurves"] = compare_curves;
  s["screen"] = Json::array();
  s["screenAxes"] = Json::array();
  for (auto &p : points)
    s["screen"].push_back({p.x, p.y});
  for (auto &axis_set : axes) {
    Json a = Json::array();
    for (auto p : axis_set)
      a.push_back({p.x, p.y});
    s["screenAxes"].push_back(a);
  }
  s["meshProbe"] = asset.probes();
  s["shadowMask"]=shadow_mask;s["renderMs"]=render_ms;s["rayMs"]=ray_ms;s["gpuBackend"]=gpu_backend;
  s["modelingOpen"]=modeling_open;s["vertexCount"]=engine.document.vertex_count;s["vertexSelected"]=vertex_selected;
  if(vertex_selected>=0 && vertex_selected<engine.document.vertex_count){int i=vertex_selected*3;s["vertexPosition"]={asset.positions[i],asset.positions[i+1],asset.positions[i+2]};}
  s["panelVisibility"]=panel_visible;
  s["preferences"]=workspace_preferences();
  s["jointCreation"]={{"active",joint_create_mode},{"parent",joint_parent},{"position",joint_position},{"world",joint_world},{"chain",joint_chain}};
  s["poseGhosts"]=pose_ghosts;
  s["dragging"] = dragging;
  s["tool"] = select_only ? "Select" : tools[tool];
  s["panels"] = {"Tool Box","Outliner","Viewport","Channel Box","Tool Settings","Timeline / Range / Graph Editor"};
  s["hoverAxis"] = hover_axis;
  s["dragAxis"] = dragging ? drag_axis : -1;
  s["handleScale"] = handle_scale;
  s["ringRadiusPixels"] = ring_radius_pixels;
  s["ringHitWidth"] = 16;
  s["framebufferScale"] = {ImGui::GetIO().DisplayFramebufferScale.x, ImGui::GetIO().DisplayFramebufferScale.y};
  s["ringDepths"] = ring_depths;
  s["screenRings"] = Json::array();
  for (const auto &ring : rings) {
    Json r = Json::array();
    for (auto p : ring) r.push_back({p.x, p.y});
    s["screenRings"].push_back(r);
  }
  s["status"] = status;
  s["playing"] = playing;
  return s;
}

} // namespace studio
