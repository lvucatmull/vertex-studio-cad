#include "editor.hpp"
#include "editor_palette.hpp"
#include "theme.hpp"
#include <algorithm>
#include <cstdio>
#include <tuple>
namespace studio {
static void panel(const char *name, float x, float y, float w, float h) {
  ImGui::SetNextWindowPos({x, y});
  ImGui::SetNextWindowSize({w, h});
  ImGui::Begin(name, nullptr,
               ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                   ImGuiWindowFlags_NoTitleBar);
}
void Editor::draw(float dt) {
  auto &io = ImGui::GetIO();
  widgets = Json::object();
  panel_surface=-1;apply_preferences();
  if(!controls_open)joint_create_mode=false;
  for(int i=0;i<feature_count;i++){if(feature_open(i)&&!previous_open[i])active_feature=i;previous_open[i]=feature_open(i);}
  if(active_feature<0||!feature_open(active_feature)||placements[active_feature].detached){active_feature=-1;for(int i=0;i<feature_count;i++)if(feature_open(i)&&!placements[i].detached){active_feature=i;break;}}
  if (playing && !dragging) command({{"op", "tick"}, {"delta", dt}});
  if (!native_chrome && !io.WantTextInput && !input_locked) {
    if (edit_available() && (io.KeyCtrl || io.KeySuper) && ImGui::IsKeyPressed(ImGuiKey_Z))
      command({{"op", io.KeyShift ? "redo" : "undo"}});
    if (ImGui::IsKeyPressed(ImGuiKey_Space)) playing = !playing;
    if (ImGui::IsKeyPressed(ImGuiKey_Q)) set_tool(-1);
    if (ImGui::IsKeyPressed(ImGuiKey_W)) set_tool(0);
    if (ImGui::IsKeyPressed(ImGuiKey_E)) set_tool(1);
    if (ImGui::IsKeyPressed(ImGuiKey_R)) set_tool(2);
  }
  float w = io.DisplaySize.x, h = io.DisplaySize.y, bottom = std::clamp(h*.27f,230.f,290.f), top = (native_chrome?46:108)*std::max(1.f,ui_scale*font_scale);
  bool compact=w<1100||h<800;
  float toolbox = w<1100?84:96, left = w<1100?180:208, right = w<1100?250:276;
  float feature_width=active_feature>=0&&!placements[active_feature].detached?std::min(dock_width,w*.48f):0;
  if(!panel_visible[0])toolbox=0;if(!panel_visible[1])left=0;if(!panel_visible[2]&&!panel_visible[3])right=0;
  float height=std::max(160.f,h-top-bottom);
  if(!panel_visible[4]){bottom=0;height=h-top;}
  ImGui::BeginDisabled(input_locked);
  menu_bar();
  toolbar_panel(w,top);
  if(panel_visible[0])toolbox_panel(top,height);
  if(panel_visible[1])outliner_panel(toolbox,top,left,height);
  if(feature_width)right=feature_width;
  if(!feature_width&&compact&&right){
    panel("Inspector",w-right,top,right,height);
    if(ImGui::BeginTabBar("Inspector tabs")){
      if(panel_visible[2]&&ImGui::BeginTabItem("Channels")){channels_panel(0,0,right,height-45,true);ImGui::EndTabItem();}remember("Inspector Channels");
      if(panel_visible[3]&&ImGui::BeginTabItem("Tool Settings")){settings_panel(0,0,right,height-45,true);ImGui::EndTabItem();}remember("Inspector Tools");
      ImGui::EndTabBar();
    }ImGui::End();
  }else if(!feature_width){
    if(panel_visible[2])channels_panel(w-right,top,right,panel_visible[3]?height-190:height);
    if(panel_visible[3])settings_panel(w-right,top+(panel_visible[2]?height-190:0),right,panel_visible[2]?190:height);
  }
  if(panel_visible[4])timeline_panel(w-feature_width,h-bottom,bottom);
  view_panel(toolbox+left,top,w-toolbox-left-right,height);
  draw_features();
  if(!import_clips.empty()){
    ImGui::OpenPopup("Choose source clip");
    ImGui::SetNextWindowSize({460,0},ImGuiCond_Appearing);
    if(ImGui::BeginPopupModal("Choose source clip",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
      ImGui::TextWrapped("Select one animation. Only its channels are added to the current shot, sampled at shot FPS from frame 1.");
      ImGui::BeginChild("Source clips",{440,std::min(8.f,float(import_clips.size()))*(ImGui::GetTextLineHeight()+ImGui::GetStyle().ItemSpacing.y)+8},ImGuiChildFlags_Borders);
      for(const auto &clip:import_clips){int index=clip.at("index");auto name=clip.at("name").get<std::string>();char duration[64];std::snprintf(duration,sizeof(duration),"  (%.3f s)",clip.at("duration").get<float>());
        ImGui::PushID(index);auto label=std::to_string(index+1)+". "+(name.empty()?"(unnamed)":name)+duration;
        if(ImGui::Selectable("##clip",import_clip_index==index,0,{430,ImGui::GetTextLineHeight()}))import_clip_index=index;remember(("Import clip "+std::to_string(index)).c_str());ImGui::SameLine(8);ImGui::TextUnformatted(label.c_str());ImGui::PopID();
      }
      ImGui::EndChild();
      if(!import_notice.empty())ImGui::TextWrapped("%s",import_notice.c_str());
      if(ImGui::Button("Import selected clip")){if(commit_import_clip(import_clip_index))ImGui::CloseCurrentPopup();}remember("Import selected clip");ImGui::SameLine();
      if(ImGui::Button("Cancel")||ImGui::IsKeyPressed(ImGuiKey_Escape)){cancel_import_clip();ImGui::CloseCurrentPopup();}remember("Cancel clip import");
      ImGui::EndPopup();
    }
  }
  if(!import_notice.empty()&&import_clips.empty()){
    ImGui::SetNextWindowSize({std::min(440.f,w-40),0});ImGui::SetNextWindowPos({w*.5f,h*.45f},ImGuiCond_Appearing,{.5f,.5f});bool open=true;
    ImGui::Begin("Model import",&open,ImGuiWindowFlags_AlwaysAutoResize);ImGui::TextWrapped("%s",import_notice.c_str());ImGui::TextDisabled("Import failures preserve the current shot.");
    if(ImGui::Button("Dismiss")||ImGui::IsKeyPressed(ImGuiKey_Escape))open=false;
    ImGui::End();if(!open)import_notice.clear();
  }
  ImGui::EndDisabled();
  persist_preferences();
}
void Editor::draw_features(){
  if(review_open&&feature_here(Review)){
    auto &d=engine.document;ImGui::SetNextWindowSize({360,330},ImGuiCond_FirstUseEver);if(begin_feature(Review)){
    ImGui::InputText("Marker name",marker_name,sizeof(marker_name));remember("Review marker name");
    if(ImGui::Button("Mark current frame"))command({{"op","reviewMarker"},{"name",std::string(marker_name)}});remember("Mark current frame");
    ImGui::Checkbox("Skeleton pose ghosts",&pose_ghosts);remember("Pose ghosts");ImGui::SliderInt("Frame spacing",&ghost_spacing,1,24);
    ImGui::TextWrapped("Past / future authored skeleton poses. Editor only; excluded from renders and GLB. Unrecorded draft is excluded.");
    auto markers=d.review_markers;for(auto &m:markers){int f=m.at("frame");ImGui::PushID(f);std::string label=std::to_string(f)+"  "+m.at("name").get<std::string>();if(ImGui::Button(label.c_str())){playing=false;command({{"op","seek"},{"frame",f}});}remember(("Review "+std::to_string(f)).c_str());ImGui::SameLine();if(ImGui::SmallButton("Remove"))command({{"op","reviewMarker"},{"frame",f},{"remove",true}});ImGui::PopID();}
    }ImGui::End();
  }
  if(import_options_open&&feature_here(Import)){
    ImGui::SetNextWindowSize({430,0},ImGuiCond_FirstUseEver);
    if(begin_feature(Import)){
    ImGui::TextUnformatted("Add GLB to the current shot");
    ImGui::InputText("Name prefix",import_namespace,sizeof(import_namespace));
    ImGui::Checkbox("Select imported model",&select_imported);
    ImGui::Checkbox("Convert PBR factors to matte",&matte_conversion);
    ImGui::TextWrapped("Embedded triangles, skin joints/weights/inverse binds and a selected source TRS clip. Clips are sampled at shot FPS from frame 1; extend the shot first if needed. Existing keys, range and cameras stay intact.");
    ImGui::TextWrapped("Matte base colors only. Cameras/lights, morphs, vertex colors, textures, retargeting are not supported. Maximum 256 nodes and four influences per vertex.");
    if(ImGui::Button("Choose GLB...")&&import_model_file)import_model_file();remember("Choose GLB");}ImGui::End();
  }
  if(controls_open)character_panel();
  camera_panel();
  if(modeling_open)modeling_panel();
  rendering_panels();
  preferences_panel();
}
void Editor::set_tool(int mode) {
  if (dragging || key_dragging) command({{"op", "endDrag"}});
  dragging = key_dragging = false;
  select_only = mode < 0;
  if (mode >= 0) tool = mode;
}
void Editor::toolbox_panel(float top, float height) {
  panel("Tool Box",0,top,ImGui::GetIO().DisplaySize.x<1100?84:96,height);
  bool small=ImGui::GetContentRegionAvail().x<ImGui::CalcTextSize("Rig / Layers").x+16;
  ui::panel_header(small?"TOOLS":"TOOL BOX","");
  if (ImGui::Selectable(small?"Q":"Select  Q",select_only)) set_tool(-1);
  remember("Select");
  if(ImGui::IsItemHovered())ImGui::SetTooltip("Select (Q)");
  for (int t=0;t<3;t++) {
    if (ui::tool_button(tools[t],t,!select_only && tool==t)) set_tool(t);
    remember(tools[t]);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s local axes (%s)",tools[t], t==0 ? "W" : t==1 ? "E" : "R");
  }
  ImGui::Separator();
  if(ImGui::Button(small?"Rig":"Rig / Layers"))controls_open=!controls_open;
  remember("Rig / Layers");
  if(ImGui::Button(small?"Model":"Modeling\nToolkit"))modeling_open=!modeling_open;remember("Modeling Toolkit");
  if(ImGui::GetIO().DisplaySize.x>=1100){ImGui::TextDisabled("Q W E R");ImGui::TextWrapped("Select a joint, then transform.");}
  ImGui::End();
}
void Editor::toolbar_panel(float w,float top) {
  auto &d = engine.document;
  float menu_height=native_chrome?0:std::max(26.f,ImGui::GetFrameHeight());
  panel("Toolbar", 0, menu_height, w, top-menu_height);
  ImGui::BeginDisabled(!edit_available());
  if(!native_chrome){
  ImGui::TextUnformatted("ANIMATION STUDIO");
  ImGui::SameLine();
  ImGui::SetNextItemWidth(145);
  ImGui::Combo("##Character", &model_choice, "Robot arm\0Portfolio Human\0Lamp stage\0");
  remember("Character");
  ImGui::SameLine();
  if (ImGui::Button("Open") && open_file)
    open_file();
  remember("Open");
  ImGui::SameLine();
  if (ImGui::Button("Save project") && save_file)
    save_file(d.save().dump(2));
  remember("Save project");
  ImGui::SameLine();
  if(w>=1050){if (ImGui::Button("Restore recovery") && restore_recovery)restore_recovery();remember("Restore recovery");ImGui::SameLine();}
  if (ImGui::Button("Export video") && export_video)
    export_video();
  remember("Export video");
  }
  ImGui::SetNextItemWidth(std::min(420.f,w*.4f));
  char name[201];
  std::snprintf(name, sizeof(name), "%s", d.name.c_str());
  if (ImGui::InputText("Shot", name, sizeof(name), ImGuiInputTextFlags_EnterReturnsTrue))
    command({{"op", "shot"}, {"name", name}});
  remember("Shot name");
  ImGui::SameLine();
  ImGui::SetNextItemWidth(110*std::max(1.f,ui_scale*font_scale));
  int end = d.end;
  if (ImGui::InputInt("End", &end, 1, 24, ImGuiInputTextFlags_EnterReturnsTrue))
    command({{"op", "shot"}, {"end", end}});
  remember("End frame");
  ImGui::SameLine();
  ImGui::SetNextItemWidth(105*std::max(1.f,ui_scale*font_scale));
  int fps = d.fps;
  if (ImGui::InputInt("FPS", &fps, 1, 6, ImGuiInputTextFlags_EnterReturnsTrue))
    command({{"op", "shot"}, {"fps", fps}});
  remember("FPS");
  ImGui::EndDisabled();
  ImGui::End();
}
void Editor::outliner_panel(float x,float top,float width,float height) {
  auto &d = engine.document;
  panel("Outliner",x,top,width,height);
  ImGui::SetNextItemWidth(-1);
  ImGui::InputTextWithHint("##Filter","Find joint...",outliner_filter,sizeof(outliner_filter));
  remember("Find joint");
  ui::panel_header("OUTLINER", "SCENE 01");
  for(int i=0;i<int(d.cameras.size());i++){
    if(ImGui::Selectable((std::string("Camera: ")+d.cameras[i].name).c_str(),selected_camera==i)){selected_camera=i;camera_open=true;}remember((std::string("Camera: ")+d.cameras[i].name).c_str());
  }
  for (size_t i = 0; i < d.joints.size(); i++) {
    if (outliner_filter[0] && d.joints[i].name.find(outliner_filter) == std::string::npos) continue;
    ImGui::PushID(int(i));
    int depth = 0, parent = d.joints[i].parent;
    while (parent >= 0) {
      depth++;
      parent = d.joints[parent].parent;
    }
    ImGui::SetCursorPosX(12 + depth * 9);
    std::string label = "   " + d.joints[i].name;
    if (ImGui::Selectable(label.c_str(), engine.selected == int(i), 0, {0, ImGui::GetTextLineHeight()+10*ui_scale}))
      {selected_camera=-1;command({{"op", "select"}, {"joint", i}});}
    remember(d.joints[i].name.c_str());
    if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",d.joints[i].name.c_str());
    auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    auto *draw = ImGui::GetWindowDrawList();
    float y = (a.y + b.y) * .5f;
    ImU32 gold = ImGui::GetColorU32(ImGuiCol_CheckMark);
    draw->AddQuad({a.x + 5, y - 3}, {a.x + 8, y}, {a.x + 5, y + 3}, {a.x + 2, y}, gold);
    if (engine.selected == int(i))
      draw->AddRectFilled({a.x, a.y}, {a.x + 2, b.y}, gold);
    ImGui::PopID();
  }
  ImGui::Separator();
  ImGui::TextWrapped("Rig points and bone links follow the evaluated pose. Click a point, then "
                     "drag a local RGB axis.");
  ImGui::End();
}
void Editor::channels_panel(float x,float top,float width,float height,bool embedded) {
  auto &d = engine.document;
  if(!embedded)panel("Channel Box",x,top,width,height);
  ui::panel_header("CHANNEL BOX", "LOCAL");
  int joint = std::clamp(engine.selected, 0, int(d.joints.size()) - 1);
  engine.selected = joint;
  ImGui::TextColored(ImGui::GetStyleColorVec4(ImGuiCol_CheckMark),"%s",d.joints[joint].name.c_str());
  bool compact_channels=height<460;
  if(compact_channels){ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2(ImGui::GetStyle().FramePadding.x,2));ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,ImVec2(ImGui::GetStyle().ItemSpacing.x,3));}
  ImGui::PushItemFlag(ImGuiItemFlags_LiveEditOnInputScalar,true);
  for (int c = 0; c < 9; c++) {
    ImGui::PushID(c);
    float v = d.active_layer<0?d.posed(joint,c):evaluate(d.curve(joint,c),d.frame);
    ImGui::AlignTextToFramePadding();
    if(ImGui::Selectable(channels[c],selected_channels[c],0,ImVec2(110,0))){
      bool toggle=ImGui::GetIO().KeyCtrl || ImGui::GetIO().KeySuper || ImGui::GetIO().KeyShift;
      bool was=selected_channels[c];if(!toggle)selected_channels.fill(false);
      selected_channels[c]=toggle?!was:true;channel=c;
    }
    remember((std::string("Select ")+channels[c]).c_str());
    ImGui::SameLine(width*.49f);
    ImGui::SetNextItemWidth(width*.39f);
    bool locked=c<6&&d.joints[joint].localRules[c].locked;
    ImGui::BeginDisabled(locked);
    if (ImGui::InputFloat("##Value", &v, 0, 0, "%.3f")) {
      command({{"op", "poseValue"}, {"joint", joint}, {"channel", c}, {"value", v}});
      channel = c;
    }
    remember(channels[c]);
    ImGui::EndDisabled();
    if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)&&locked)ImGui::SetTooltip("Local channel locked; change it in Rig / Layers");
    ImGui::PopID();
  }

  ImGui::PopItemFlag();
  if (ui::primary_button("Record pose key"))
    command({{"op", "poseKey"}});
  remember("Record pose key");
  Json selected=Json::array();
  for(int c=0;c<9;c++)if(selected_channels[c])selected.push_back({{"joint",joint},{"channel",c}});
  ImGui::BeginDisabled(selected.empty());
  if(ImGui::Button("Key selected channels"))command({{"op","selectedKeys"},{"channels",selected}});
  remember("Key selected channels");
  ImGui::EndDisabled();
  ImGui::Text("%d unrecorded channels", int(d.draft.size()));
  ImGui::BeginDisabled(d.draft.empty());if(ImGui::Button("Revert unrecorded pose"))command({{"op","seek"},{"frame",d.frame}});remember("Revert unrecorded pose");ImGui::EndDisabled();
  Json tween_selection=Json::array({{{"joint",joint},{"channel",channel}}});
  bool tween_available=engine.can_tween(tween_selection);
  ImGui::BeginDisabled(!tween_available && !tween_dragging);
  ImGui::SetNextItemWidth(std::max(90.f,width-110));
  bool tween_changed=ImGui::SliderFloat("Tweener",&tween_weight,0,100,"%.0f%%",ImGuiSliderFlags_AlwaysClamp);
  remember("Tweener");
  if(ImGui::IsItemActivated()) { command({{"op","beginTween"},{"channels",tween_selection}});tween_dragging=engine.tween.has_value(); }
  if(tween_dragging && tween_changed) command({{"op","previewTween"},{"weight",tween_weight/100.f}});
  if(tween_dragging && (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::GetIO().AppFocusLost)) {
    command({{"op","cancelTween"}});tween_dragging=false;
  } else if(tween_dragging && ImGui::IsItemDeactivated()) {
    command({{"op","endTween"}});tween_dragging=false;if(save_recovery)save_recovery(d.save().dump());
  }
  ImGui::EndDisabled();
  ImGui::TextDisabled(!tween_available && !tween_dragging ? "Tweener: needs keys on both sides" : "Blend neighboring poses on active channel");

  ImGui::BeginDisabled(d.past.empty() || !edit_available());
  if (ImGui::Button("Undo"))
    command({{"op", "undo"}});
  remember("Undo");
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::BeginDisabled(d.future.empty() || !edit_available());
  if (ImGui::Button("Redo"))
    command({{"op", "redo"}});
  remember("Redo");
  ImGui::EndDisabled();
  if(compact_channels)ImGui::PopStyleVar(2);
  if(!embedded)ImGui::End();
}
void Editor::timeline_panel(float w,float top,float height) {
  auto &d = engine.document;
  auto &io = ImGui::GetIO();
  int joint = engine.selected;
  panel("Timeline / Range / Graph Editor",0,top,w,height);
  ui::panel_header("TIMELINE",graph ? "GRAPH EDITOR" : "DOPE SHEET");
  bool was_playing=playing;
  if(was_playing)ImGui::PushStyleColor(ImGuiCol_Button,ImGui::GetStyleColorVec4(ImGuiCol_Header));
  if (ImGui::Button(playing ? "Pause" : "Play"))
    playing = !playing;
  remember("Play");
  if(was_playing)ImGui::PopStyleColor();
  ImGui::SameLine();
  int frame = std::round(d.frame);
  ImGui::SetNextItemWidth(94*ui_scale*font_scale);
  if (ImGui::InputInt("Current frame", &frame, 1, 24, ImGuiInputTextFlags_EnterReturnsTrue)) {
    playing = false;
    command({{"op", "seek"}, {"frame", frame}});
  }
  remember("Current frame");
  ImGui::SameLine();
  ImGui::SetNextItemWidth(std::clamp(w*.26f,145.f,360.f));
  int scrub = std::round(d.frame);
  if (ImGui::SliderInt("Scrub", &scrub, 1, d.end)) {
    playing = false;
    command({{"op", "seek"}, {"frame", scrub}});
  }
  remember("Scrub");
  if(w>=1100)ImGui::SameLine();
  ImGui::Checkbox("Graph editor", &graph);
  remember("Graph editor");
  ImGui::SameLine();
  ImGui::SetNextItemWidth(120);
  ImGui::Combo("Channel", &channel, "TX\0TY\0TZ\0RX\0RY\0RZ\0SX\0SY\0SZ\0");
  remember("Channel");
  if(graph) { ImGui::SameLine(); ImGui::Checkbox("Compare channels",&compare_curves); remember("Compare channels"); }
  if (!graph) dope_sheet(w - 32,std::max(44.f,height-(w>=1100?135:166)));
  else {
  auto start = ImGui::GetCursorScreenPos();
  float tw = w - 32, th = std::max(70.f,height-(w>=1100?130:160));
  auto draw = ImGui::GetWindowDrawList();
  draw->AddRectFilled(start, {start.x + tw, start.y + th}, ImGui::GetColorU32(ImGuiCol_ChildBg));
  auto x = [&](float f) { return start.x + 12 + (f - 1) / (d.end - 1) * (tw - 24); };
  if (key_dragging && (!ImGui::IsMousePosValid() || ImGui::GetIO().AppFocusLost)) {
    command({{"op","endDrag"}});
    key_dragging = false;
  }
  if (key_dragging && ImGui::IsKeyPressed(ImGuiKey_Escape)) {
    command({{"op","cancelDrag"}});
    key_dragging = false;
  }
  if (key_dragging) {
    float distance = io.MousePos.x - key_start.x;
    int target =
        std::clamp(key_origin + int(std::round(distance / (tw - 24) * (d.end - 1))), 1, d.end);
    float value =
        key_value - (key_graph ? (io.MousePos.y - key_start.y) / (th - 24) * key_range : 0);
    if (std::abs(distance) > 2 || std::abs(io.MousePos.y - key_start.y) > 2) {
      try {
        engine.command({{"op", "previewEdit"}, {"command", {{"op", "keyEdit"},
                      {"joint", joint},
                      {"channel", channel},
                      {"from", key_origin},
                      {"to", target},
                      {"value", value}}}});
        asset.pose(d);
        key_frame = target;
      } catch (const std::exception &e) {
        status = e.what();
      }
    }
    if (!ImGui::IsMouseDown(0)) {
      command({{"op", "endDrag"}});
      key_dragging = false;
      if (save_recovery)
        save_recovery(d.save().dump());
    }
  }
  auto keys = d.curve(joint,channel).keys;
  float low = -20, high = 20;
  for (auto k : keys) {
    low = std::min(low, k.value - 10);
    high = std::max(high, k.value + 10);
  }
  if(compare_curves) for(int c=0;c<9;c++) for(auto k:d.curve(joint,c).keys){low=std::min(low,k.value-10);high=std::max(high,k.value+10);}
  for(int j:graph_joints) if(j<int(d.joints.size()))for(auto k:d.curve(j,channel).keys){low=std::min(low,k.value-10);high=std::max(high,k.value+10);}
  auto y = [&](float v) { return start.y + th - 12 - (v - low) / (high - low) * (th - 24); };
  if(tangent_dragging) {
    if(ImGui::IsKeyPressed(ImGuiKey_Escape) || io.AppFocusLost) {
      command({{"op","cancelDrag"}}); tangent_dragging=false;
    } else {
      float value=low+(start.y+th-12-io.MousePos.y)/(th-24)*(high-low);
      float slope=(value-key_value)/(tangent_side*8.f);
      command({{"op","previewEdit"},{"command",{{"op","keyEdit"},{"joint",joint},{"channel",channel},{"from",key_frame},{"mode","cubic"},{tangent_side<0?"inSlope":"outSlope",slope}}}});
      if(!ImGui::IsMouseDown(0)) { command({{"op","endDrag"}}); tangent_dragging=false; if(save_recovery) save_recovery(d.save().dump()); }
    }
  }
  for (int i = 0; i < 9; i++) {
    float px = start.x + 12 + i * (tw - 24) / 8;
    draw->AddLine({px, start.y}, {px, start.y + th}, ImGui::GetColorU32(ImGuiCol_Border));
  }
  if (graph) {
    if(compare_curves) for(int c=0;c<9;++c) if(c!=channel)
      for(int f=2;f<=d.end;++f)
        draw->AddLine({x(f-1),y(evaluate(d.curve(joint,c),f-1))},
                      {x(f),y(evaluate(d.curve(joint,c),f))},(rgb[c%3]&0x00ffffff)|0x65000000,1);
    for (int f = 2; f <= d.end; f++)
      draw->AddLine({x(f - 1), y(evaluate(d.curve(joint,channel), f - 1))},
                    {x(f), y(evaluate(d.curve(joint,channel), f))}, rgb[channel % 3], 2);
  }
  for(int j:graph_joints) if(j!=joint && j<int(d.joints.size())) {
    auto &ch=d.curve(j,channel);ImU32 color=rgb[j%3];
    for(int f=2;f<=d.end;f++)draw->AddLine({x(f-1),y(evaluate(ch,f-1))},{x(f),y(evaluate(ch,f))},color,1.5f);
    for(auto k:ch.keys){ImVec2 p{x(k.frame),y(k.value)};draw->AddCircleFilled(p,4,color);widgets["Graph "+std::to_string(j)+" "+std::to_string(channel)+" "+std::to_string(k.frame)]={p.x-6,p.y-6,12,12};
      if(!key_dragging && !tangent_dragging && ImGui::IsMouseClicked(0) && std::hypot(io.MousePos.x-p.x,io.MousePos.y-p.y)<7){
        engine.selected=j;key_frame=k.frame;playing=false;command({{"op","seek"},{"frame",k.frame}});command({{"op","beginEdit"}});key_dragging=true;key_origin=k.frame;key_value=k.value;key_start=io.MousePos;key_range=high-low;key_graph=true;
      }
    }
  }
  for (auto k : keys) {
    ImVec2 p{x(k.frame), graph ? y(k.value) : start.y + 60};
    if(k.frame==key_frame) for(int side:{-1,1}) {
      float slope=side<0?k.inSlope:k.outSlope;
      ImVec2 handle{x(k.frame+side*8),y(k.value+side*8*slope)};
      draw->AddLine(p,handle,ImGui::GetColorU32(ImGuiCol_CheckMark));
      draw->AddCircleFilled(handle,4,ImGui::GetColorU32(ImGuiCol_CheckMark));
      widgets[side<0?"In tangent":"Out tangent"]={handle.x-6,handle.y-6,12,12};
      if(!tangent_dragging && ImGui::IsMouseClicked(0) && std::hypot(io.MousePos.x-handle.x,io.MousePos.y-handle.y)<8) {
        command({{"op","beginEdit"}}); tangent_dragging=true; tangent_side=side;key_value=k.value;playing=false;
      }
    }
    draw->AddCircleFilled(p, 5, k.frame == key_frame ? IM_COL32_WHITE : rgb[channel % 3]);
    if (engine.selected==joint && !tangent_dragging && ImGui::IsMouseClicked(0) && std::hypot(io.MousePos.x - p.x, io.MousePos.y - p.y) < 10) {
      key_frame = k.frame;
      playing = false;
      command({{"op", "seek"}, {"frame", k.frame}});
      command({{"op", "beginEdit"}});
      key_dragging = true;
      key_origin = k.frame;
      key_value = k.value;
      key_start = io.MousePos;
      key_range = high - low;
      key_graph = graph;
    }
    widgets["Key " + std::to_string(k.frame)] = {p.x - 7, p.y - 7, 14, 14};
  }
  draw->AddLine({x(d.frame), start.y}, {x(d.frame), start.y + th}, ImGui::GetColorU32(ImGuiCol_CheckMark), 2);
  ImGui::Dummy({tw, th});
  auto selected =
      std::find_if(keys.begin(), keys.end(), [&](auto k) { return k.frame == key_frame; });
  if (selected != keys.end()) {
    Key key = *selected;
    int f = key.frame;
    ImGui::SetNextItemWidth(90);
    if (ImGui::InputInt("Key frame", &f, 1, 6, ImGuiInputTextFlags_EnterReturnsTrue)) {
      command(
          {{"op", "move"}, {"joint", joint}, {"channel", channel}, {"from", key.frame}, {"to", f}});
      key_frame = f;
    }
    remember("Key frame");
    ImGui::SameLine();
    float v = key.value;
    ImGui::SetNextItemWidth(90);
    if (ImGui::InputFloat("Key value", &v, 0, 0, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue))
      command({{"op", "keyEdit"},
               {"joint", joint},
               {"channel", channel},
               {"from", key.frame},
               {"value", v}});
    remember("Key value");
    ImGui::SameLine();
    int mode = key.mode == "cubic" ? 3 : key.mode == "step" ? 2 : key.mode == "smooth" ? 1 : 0;
    ImGui::SetNextItemWidth(100);
    if (ImGui::Combo("Interpolation", &mode, "Linear\0Smooth\0Step\0Cubic\0"))
      command({{"op", "keyEdit"},
               {"joint", joint},
               {"channel", channel},
               {"from", key.frame},
               {"mode", mode == 3 ? "cubic" : mode == 2   ? "step"
                        : mode == 1 ? "smooth"
                                    : "linear"}});
    remember("Interpolation");
    ImGui::SameLine();
    if (ImGui::Button("Delete key"))
      command({{"op", "delete"}, {"joint", joint}, {"channel", channel}, {"from", key.frame}});
    remember("Delete key");
  }
  ImGui::Separator();
  }
  int range[2]{engine.playback_range[0],std::min(engine.playback_range[1],d.end)};
  ImGui::SetNextItemWidth(140);
  if (ImGui::InputInt2("Playback range",range,ImGuiInputTextFlags_EnterReturnsTrue))
    command({{"op", "playbackRange"}, {"first",range[0]}, {"last",range[1]}});
  remember("Playback range");
  ImGui::SameLine();
  if (ImGui::Button("Full shot")) command({{"op","playbackRange"},{"first",1},{"last",d.end}});
  remember("Full shot");
  ImGui::SameLine();
  ImGui::TextDisabled("Shot: 1-%d | %d fps",d.end,d.fps);
  ImGui::End();
}
void Editor::view_panel(float x,float y,float width,float height) {
  panel("Viewport",x,y,width,height);
  ImGui::Checkbox("Live rig", &show_rig);
  if(width>460*ui_scale*font_scale){ImGui::SameLine();ImGui::TextDisabled("%s / %s", select_only ? "Select" : tools[tool],axis_space==1 && tool!=2?"WORLD":"LOCAL");}
  ImGui::SameLine();ImGui::TextColored(ImGui::GetStyleColorVec4(ImGuiCol_CheckMark),"%s  %03d / %d",playing?"PLAYING":"FRAME",int(std::round(engine.document.frame)),engine.document.end);
  viewport(ImGui::GetContentRegionAvail());
  ImGui::End();}
void Editor::settings_panel(float x,float y,float width,float height,bool embedded) {
  if(!embedded)panel("Tool Settings",x,y,width,height);
  ui::panel_header("TOOL SETTINGS",select_only ? "SELECT" : tools[tool]);

  ImGui::SetNextItemWidth(100);
  ImGui::BeginDisabled(dragging);
  if(ImGui::BeginCombo("Axis orientation",axis_space?"World":"Local")){
    for(int i=0;i<2;i++){const char *name=i?"World":"Local";if(ImGui::Selectable(name,axis_space==i))axis_space=i;remember(name);}
    ImGui::EndCombo();
  }remember("Axis orientation");
  if(tool==2)ImGui::TextDisabled("Scale uses local axes");
  ImGui::Checkbox("Move snap",&move_snap);remember("Move snap");
  ImGui::SameLine(120);ImGui::SetNextItemWidth(65);ImGui::InputFloat("Move step",&move_step,0,0,"%.3f");remember("Move step");
  ImGui::Checkbox("Rotate snap",&rotate_snap);remember("Rotate snap");
  ImGui::SameLine(120);ImGui::SetNextItemWidth(65);ImGui::InputFloat("Angle step",&rotate_step,0,0,"%.1f");remember("Angle step");
  move_step=std::clamp(std::isfinite(move_step)?move_step:.1f,.001f,1000.f);
  rotate_step=std::clamp(std::isfinite(rotate_step)?rotate_step:15.f,.1f,180.f);
  ImGui::SetNextItemWidth(100);
  ImGui::SliderFloat("Handle size",&handle_scale,.5f,2.f,"%.1fx");
  remember("Handle size");
  ImGui::EndDisabled();
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("Viewport: - / + resize handles (0.5x - 2.0x)");
  ImGui::Checkbox("Show rig",&show_rig);
  remember("Show rig");
  ImGui::TextDisabled("Esc: cancel | one drag = one Undo");
  ImGui::TextWrapped("%s",status.c_str());
  if(!embedded)ImGui::End();
}
} // namespace studio
